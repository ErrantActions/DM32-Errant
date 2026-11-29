# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Run the stock application with a loopback-only browser keypad and LCD viewer."""

import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import importlib
import json
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
from urllib.parse import unquote

from stock_image import prepare
from native_ui import load_native_image

UPSTREAM_TOOLS = Path(__file__).resolve().parents[1] / "upstream" / "tools" / "src" / "dm32_patch_tools"
sys.path.insert(0, str(UPSTREAM_TOOLS.parents[3]))
from upstream.tools.src.dm32_patch_tools.qemu_run import KEYS


class Qmp:
    def __init__(self, path: Path, *, timeout: float = 5.0) -> None:
        self.lock = threading.Lock()
        self.socket = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.socket.settimeout(timeout)
        self.socket.connect(str(path))
        self.stream = self.socket.makefile("rwb")
        greeting = json.loads(self.stream.readline())
        if "QMP" not in greeting:
            raise RuntimeError("QEMU did not send a QMP greeting.")
        self.execute("qmp_capabilities")

    def execute(self, command: str, arguments: dict[str, object] | None = None) -> object:
        request: dict[str, object] = {"execute": command}
        if arguments is not None:
            request["arguments"] = arguments
        with self.lock:
            self.stream.write(json.dumps(request).encode() + b"\n")
            self.stream.flush()
            while True:
                line = self.stream.readline()
                if not line:
                    raise RuntimeError("QEMU closed the control connection.")
                response = json.loads(line)
                if "error" in response:
                    raise RuntimeError(f"QEMU control error: {response['error']}")
                if "return" in response:
                    return response["return"]

    def close(self) -> None:
        self.stream.close()
        self.socket.close()


def connect_guest(process: subprocess.Popen, path: Path, *, qmp_timeout: float = 5.0) -> Qmp:
    deadline = time.monotonic() + 10
    while not path.exists():
        if process.poll() is not None:
            raise RuntimeError("QEMU exited during startup; inspect the guest log.")
        if time.monotonic() >= deadline:
            raise TimeoutError("QEMU control socket did not become ready.")
        time.sleep(0.05)
    return Qmp(path, timeout=qmp_timeout)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--firmware", type=Path, required=True)
    parser.add_argument("--workdir", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--data-flash", default="", help="Optional read-only 16 MiB emulator data-chip input.")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--native-build", type=Path, help="Use a hash-validated native UI emulator build instead of stock.")
    args = parser.parse_args()
    args.out = args.out.resolve()
    qemu = args.workdir / "qemu" / "build" / "qemu-system-cskyv2"
    scripts = args.workdir / "dm32uv-qemu" / "scripts"
    if not qemu.is_file() or not (scripts / "dm32fb.py").is_file():
        parser.error("Build the pinned QEMU overlays first; --workdir does not contain the expected build.")
    data_flash = Path(args.data_flash).resolve() if args.data_flash else None
    if data_flash is not None and (not data_flash.is_file() or data_flash.stat().st_size != 0x1000000):
        parser.error("--data-flash must name an existing 16 MiB data-chip image.")
    try:
        data = args.firmware.read_bytes()
        flash, iram, sram = (
            load_native_image(data, args.native_build.resolve()) if args.native_build
            else prepare(data, emulator_boot=True)
        )
    except (OSError, ValueError) as error:
        parser.exit(1, f"Emulator image preparation failed: {error}\n")
    args.out.mkdir(parents=True, exist_ok=True)
    for name, content in (("flash.bin", flash), ("iram.bin", iram), ("sram.bin", sram)):
        (args.out / name).write_bytes(content)
    sys.path.insert(0, str(scripts))
    framebuffer = importlib.import_module("dm32fb")
    page = Path(__file__).with_name("native_ui.html" if args.native_build else "stock_ui.html").read_bytes()
    viewer_script = Path(__file__).with_name("lcd_viewer.js").read_bytes()

    with tempfile.TemporaryDirectory(prefix="dm32-stock-ui-") as control_dir:
        socket_path = Path(control_dir) / "control.sock"
        with (args.out / "qemu.log").open("wb") as log:
            env = dict(os.environ)
            env.pop("DM32_SPINOR", None)
            env.pop("DM32_SPINOR_OUT", None)
            env.update({
                "DM32_GRAMDUMP": str(args.out / "screen.raw"),
                "DM32_GRAMQUIET": "150",
                "DM32_ADC_CH2": "0x300",
                "DM32_KEYLOG": "0" if args.native_build else "1",
            })
            if data_flash is not None:
                env["DM32_SPINOR"] = str(data_flash)
            process = subprocess.Popen([
                str(qemu), "-M", "dm32", "-cpu", "ck803", "-display", "none",
                "-serial", "null", "-monitor", "none",
                "-qmp", f"unix:{socket_path},server=on,wait=off",
                "-kernel", str(args.out / "flash.bin"),
                "-device", f"loader,file={args.out / 'iram.bin'},addr=0x00010000",
                "-device", f"loader,file={args.out / 'sram.bin'},addr=0x18000000",
                "-device", "loader,addr=0x0300c000,cpu-num=0",
            ], env=env, stdout=log, stderr=log)
            qmp = None
            server = None
            try:
                control = connect_guest(process, socket_path)
                qmp = control
                key_lock = threading.Lock()

                def native_status() -> dict[str, object]:
                    dump = Path(control_dir) / "native-state.bin"
                    control.execute("pmemsave", {"val": 0x18005000, "size": 50, "filename": str(dump)})
                    state = dump.read_bytes()
                    if len(state) != 50:
                        raise RuntimeError("Incomplete native UI state read.")
                    ready = state[:4] == bytes.fromhex("31555245") and state[4] == 1
                    return {"native_ready": ready, "native_page": state[5] if ready else None,
                            "native_focus": state[6] if ready else None,
                            "native_active": ("A" if state[47] == 0 else "B") if ready else None,
                            "native_busy": not ready or state[10] != 0 or state[48] != 0}

                class Handler(BaseHTTPRequestHandler):
                    def reply(self, status: int, body: bytes, content_type: str) -> None:
                        self.send_response(status)
                        self.send_header("Content-Type", content_type)
                        self.send_header("Content-Length", str(len(body)))
                        self.send_header("Cache-Control", "no-store")
                        self.end_headers()
                        self.wfile.write(body)

                    def do_GET(self) -> None:
                        path = self.path.split("?", 1)[0]
                        if path == "/":
                            self.reply(200, page, "text/html; charset=utf-8")
                        elif path == "/lcd_viewer.js":
                            self.reply(200, viewer_script, "text/javascript; charset=utf-8")
                        elif path == "/references" or path.startswith("/references/"):
                            root = Path(__file__).resolve().parents[1] / "local" / "ui-references"
                            relative = unquote(path[len("/references/"):]) if path.startswith("/references/") else "index.html"
                            reference = (root / (relative or "index.html")).resolve()
                            if not reference.is_relative_to(root.resolve()) or reference.suffix not in (".png", ".html"):
                                self.send_error(404)
                                return
                            try:
                                content = reference.read_bytes()
                            except FileNotFoundError:
                                self.send_error(404, "Reference atlas has not been exported yet.")
                                return
                            except OSError as error:
                                self.send_error(500, f"Reference could not be read: {error}")
                                return
                            content_type = "image/png" if reference.suffix == ".png" else "text/html; charset=utf-8"
                            self.reply(200, content, content_type)
                        elif path == "/status":
                            try:
                                with key_lock:
                                    status = control.execute("query-status")
                                    if not isinstance(status, dict):
                                        raise RuntimeError("Unexpected guest status reply.")
                                    status["pending_key_reads"] = control.execute("qom-get", {
                                        "path": "/machine", "property": "keyseq-remaining",
                                    })
                                    if args.native_build:
                                        status.update(native_status())
                                self.reply(200, json.dumps(status).encode(), "application/json")
                            except (OSError, RuntimeError) as error:
                                self.send_error(500, str(error))
                        elif path == "/screen.png":
                            raw = args.out / "screen.raw"
                            if not raw.exists() or raw.stat().st_size != 256 * 320 * 2:
                                self.send_error(503, "Waiting for a complete LCD frame.")
                                return
                            try:
                                data = raw.read_bytes()
                                if len(data) != 256 * 320 * 2:
                                    self.send_error(503, "LCD repaint in progress; retry the capture.")
                                    return
                                values = struct.unpack("<81920H", data)
                                rows = framebuffer.to_panel(framebuffer.split_rows(values, 256))
                                rgb = [[framebuffer.rgb565_to_rgb888(pixel) for pixel in row] for row in rows]
                                png = framebuffer.encode_png(framebuffer.to_rgb_rows(rgb, 3))
                                self.reply(200, png, "image/png")
                            except (OSError, ValueError) as error:
                                self.send_error(500, f"Framebuffer rendering failed: {error}")
                        else:
                            self.send_error(404)

                    def do_POST(self) -> None:
                        nonlocal process, control, qmp
                        if self.path not in ("/key", "/shutdown", "/reset"):
                            self.send_error(404)
                            return
                        if self.headers.get("Origin") not in (None, f"http://localhost:{args.port}",
                                                               f"http://127.0.0.1:{args.port}"):
                            self.send_error(403, "Only the local control panel may send keys.")
                            return
                        if self.path == "/shutdown":
                            self.reply(200, b'{"stopping":true}', "application/json")
                            threading.Thread(target=self.server.shutdown, daemon=True).start()
                            return
                        if self.path == "/reset":
                            try:
                                with key_lock:
                                    command = process.args
                                    control.close()
                                    process.terminate()
                                    try:
                                        process.wait(timeout=5)
                                    except subprocess.TimeoutExpired:
                                        process.kill()
                                        process.wait()
                                    socket_path.unlink(missing_ok=True)
                                    (args.out / "screen.raw").unlink(missing_ok=True)
                                    process = subprocess.Popen(command, env=env, stdout=log, stderr=log)
                                    control = connect_guest(process, socket_path)
                                    qmp = control
                                self.reply(200, b'{"reset":true}', "application/json")
                            except (OSError, RuntimeError) as error:
                                self.send_error(500, str(error))
                            return
                        try:
                            length = int(self.headers.get("Content-Length", "0"))
                            if not 0 < length <= 128:
                                raise ValueError("Expected a small JSON key request.")
                            payload = json.loads(self.rfile.read(length))
                            if not isinstance(payload, dict) or payload.get("key") not in KEYS:
                                raise ValueError("Unknown radio key.")
                            key = payload["key"]
                        except (ValueError, TypeError) as error:
                            self.send_error(400, str(error))
                            return
                        try:
                            with key_lock:
                                remaining = control.execute("qom-get", {
                                    "path": "/machine", "property": "keyseq-remaining",
                                })
                                if remaining:
                                    self.send_error(409, "Previous radio key is still being processed.")
                                    return
                                if args.native_build and native_status()["native_busy"]:
                                    self.send_error(409, "Native UI is booting or opening a stock editor; wait.")
                                    return
                                hold, gap = (40, 20) if args.native_build else (20, 10)
                                control.execute("qom-set", {
                                    "path": "/machine", "property": "keyseq",
                                    "value": f"{KEYS[key]}:{hold}:{gap}",
                                })
                            self.reply(200, b'{"accepted":true}', "application/json")
                        except (OSError, RuntimeError) as error:
                            self.send_error(500, str(error))

                server = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
                print(f"{'Native firmware UI' if args.native_build else 'Stock UI'}: http://127.0.0.1:{args.port}", flush=True)
                print(f"EMULATOR ONLY. Guest log: {args.out / 'qemu.log'}", flush=True)
                server.serve_forever()
            except KeyboardInterrupt:
                print("\nStopping stock UI.", flush=True)
            finally:
                if server is not None:
                    server.server_close()
                if qmp is not None:
                    qmp.close()
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


if __name__ == "__main__":
    main()
