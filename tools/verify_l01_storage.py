# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Verify L01 codeplug services directly in isolated QEMU guests; never flashes.

Exercises channel addressing, existing-block reads and copy-on-write persistence
without invoking a stock menu or editor. Only the hash-pinned synthetic fixture
may be modified, and only an output copy is persisted.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time
from types import TracebackType

from native_ui import source_images
from stock_ui import KEYS, Qmp, connect_guest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "upstream" / "tools" / "src" / "dm32_patch_tools"))
from gdb_rsp import RspClient, RspError, read_pc  # noqa: E402

FIXTURE_SHA256 = "54a0d9e493513fb6dcade0c62847bf3dc8160821a5b9f62a1aa90b59549fe342"
CHANNEL_ADDRESS = 0x030542E8
BLOCK_READ = 0x0300F68C
BLOCK_WRITE = 0x0300F778
HOME_SNAPSHOT = 0x030305E8
POLL_ENTRY = 0x03012D3C
RETURN_PC = 0x030E9000
CHANNEL_PROBE = 0x030EA000
RF_TUNE = 0x0300DEB8
BUFFER = 0x18006000
STACK = 0x18007C00


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def pages(data: bytes) -> dict[int, bytes]:
    if len(data) != 0x1000000:
        raise ValueError("Codeplug output must be exactly 16 MiB.")
    result: dict[int, bytes] = {}
    for offset in range(0x1000, 0xC9000, 0x1000):
        block = data[offset + 0xFFF]
        if block in (0, 0xFF):
            continue
        if block in result:
            raise ValueError(f"Duplicate logical block {block:#x} in persisted codeplug.")
        result[block] = data[offset:offset + 0xFFF]
    return result


class ServiceGuest:
    def __init__(self, qemu: Path, inputs: Path, fixture: Path, output: Path, *,
                 program: Path | None = None, task_boundary: bool = True) -> None:
        self.qemu, self.inputs, self.fixture, self.output = qemu, inputs, fixture, output
        self.program = program if program is not None else inputs / "flash.bin"
        self.task_boundary = task_boundary
        self.process: subprocess.Popen[bytes] | None = None
        self.control: Qmp | None = None
        self.client: RspClient | None = None
        self.directory: tempfile.TemporaryDirectory[str] | None = None
        self.log = None
        self.calls = 0
        self.phase = "launch"
        self.last_watch: bytes | None = None
        self.last_watch_argument: int | None = None

    def __enter__(self) -> ServiceGuest:
        self.output.mkdir(parents=True, exist_ok=True)
        (self.output / "datachip.bin").unlink(missing_ok=True)
        self.directory = tempfile.TemporaryDirectory(prefix="dm32-l01-services-")
        socket_path = Path(self.directory.name) / "qmp.sock"
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        env = dict(os.environ)
        for name in ("DM32_KEYSEQ", "DM32_KNOB", "DM32_PINSEQ", "DM32_PTT", "DM32_SPINOR_OUT"):
            env.pop(name, None)
        env.pop("DM32_SPINOR_SYNC", None)
        env.update(
            DM32_SPINOR=str(self.fixture), DM32_ADC_CH2="0x300",
            DM32_SPINOR_OUT=str(self.output / "datachip.bin"),
        )
        self.log = (self.output / "guest.log").open("wb")
        try:
            self.process = subprocess.Popen([
                str(self.qemu), "-M", "dm32", "-cpu", "ck803", "-display", "none",
                "-serial", "null", "-monitor", "none", "-S", "-qmp", f"unix:{socket_path},server=on,wait=off",
                "-gdb", f"tcp:127.0.0.1:{port}", "-kernel", str(self.program),
                "-device", f"loader,file={self.inputs / 'iram.bin'},addr=0x10000",
                "-device", f"loader,file={self.inputs / 'sram.bin'},addr=0x18000000",
                "-device", "loader,addr=0x0300c000,cpu-num=0",
            ], env=env, stdout=self.log, stderr=self.log)
            self.phase = "QMP startup"
            self.control = connect_guest(self.process, socket_path, qmp_timeout=30)
            self.phase = "stock boot"
            self.control.execute("cont")
            time.sleep(4)
            self.phase = "boot pause"
            self.control.execute("stop")
            self.phase = "debugger connection"
            self.client = RspClient("127.0.0.1", port, timeout=30)
            print(f"Boot PC before service boundary: {int.from_bytes(self.memory_register(0x48), 'little'):#x}", flush=True)
            if not self.task_boundary:
                return self
            self.expect(f"Z1,{POLL_ENTRY:x},4")
            self.control.execute("qom-set", {"path": "/machine", "property": "keyseq", "value": f"{KEYS['Up']}:40:20"})
            self.phase = "pre-scan task boundary"
            self.command("c")
            pc, _ = read_pc(self.client)
            if pc != POLL_ENTRY:
                raise RuntimeError(f"Guest did not stop at the lock-free UI task boundary: {pc!r}.")
            self.expect(f"z1,{POLL_ENTRY:x},4")
            self.expect(f"Z1,{RETURN_PC:x},4")
            print("Stopped at verified UI task boundary; LCD/keypad lock is not held.", flush=True)
            return self
        except (OSError, RuntimeError, RspError) as error:
            self.close()
            raise RuntimeError(f"Service guest failed during {self.phase}: {error}") from error

    def __exit__(self, exc_type: type[BaseException] | None, exc: BaseException | None,
                 traceback: TracebackType | None) -> None:
        self.close()

    def close(self) -> None:
        if self.client is not None:
            self.client.close()
            self.client = None
        if self.control is not None:
            self.control.close()
            self.control = None
        if self.process is not None:
            if self.process.poll() is None:
                self.process.terminate()
                try:
                    self.process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    self.process.kill()
                    self.process.wait()
            self.process = None
        if self.log is not None:
            self.log.close()
            self.log = None
        if self.directory is not None:
            self.directory.cleanup()
            self.directory = None

    def command(self, request: str) -> str:
        if self.client is None:
            raise RuntimeError("Service guest is not connected.")
        try:
            self.client.send_packet(request)
            while True:
                reply = self.client.read_packet()
                if request not in ("c", "s") and re.match(r"^[TS][0-9a-fA-F]{2}", reply):
                    continue
                return reply
        except TimeoutError as error:
            if self.control is not None:
                self.control.execute("stop")
                self.client.send_packet("g")
                registers = self.client.read_packet()
                while re.match(r"^[TS][0-9a-fA-F]{2}", registers):
                    registers = self.client.read_packet()
                (self.output / "timeout-registers.txt").write_text(registers, encoding="ascii")
            raise TimeoutError(f"GDB request {request[:40]} timed out; see timeout-registers.txt") from error

    def expect(self, request: str) -> None:
        reply = self.command(request)
        if reply != "OK":
            raise RuntimeError(f"GDB rejected {request.split('=')[0]}: {reply}")

    def memory(self, address: int, length: int) -> bytes:
        result = bytearray()
        for offset in range(0, length, 0x1000):
            size = min(0x1000, length - offset)
            reply = self.command(f"m{address + offset:x},{size:x}")
            if len(reply) != size * 2 or re.fullmatch("[0-9a-fA-F]+", reply) is None:
                raise RuntimeError(f"Incomplete GDB memory reply at {address + offset:#x}: {reply[:80]}")
            result.extend(bytes.fromhex(reply))
        return bytes(result)

    def write(self, address: int, data: bytes) -> None:
        self.expect(f"M{address:x},{len(data):x}:{data.hex()}")

    def call(self, address: int, *arguments: int, watch_pc: int | None = None) -> int:
        if len(arguments) > 4:
            raise ValueError("Service calls must fit the four verified ABI argument registers.")
        self.calls += 1
        if self.calls <= 12 or address == BLOCK_WRITE:
            print(f"Calling L01 service {address:#x}, arguments {[hex(arg) for arg in arguments]}", flush=True)
        saved = self.command("g")
        if len(saved) < 131 * 8 or len(saved) % 8 or re.fullmatch("[0-9a-fA-F]+", saved) is None:
            raise RuntimeError("Unsupported C-SKY register packet; refusing to inject a call.")
        if watch_pc is not None:
            self.expect(f"Z1,{watch_pc:x},4")
        for register, value in [*enumerate(arguments), (14, STACK), (15, RETURN_PC), (0x48, address)]:
            self.expect(f"P{register:x}={value.to_bytes(4, 'little').hex()}")
        self.command("c")
        if self.client is None:
            raise RuntimeError("Service guest lost its debugger connection.")
        pc, _ = read_pc(self.client)
        if watch_pc is not None:
            if pc != watch_pc:
                raise RuntimeError(f"Native apply did not enter the stock RF tune service: {pc!r}.")
            self.last_watch = self.memory(0x3E1D8, 51)
            self.last_watch_argument = int.from_bytes(self.memory_register(0), "little")
            self.expect(f"z1,{watch_pc:x},4")
            self.command("c")
            pc, _ = read_pc(self.client)
        if pc != RETURN_PC:
            raise RuntimeError(f"Service {address:#x} stopped at {pc!r}, not its guarded return.")
        result = int.from_bytes(self.memory_register(0), "little")
        self.expect(f"G{saved}")
        return result

    def memory_register(self, register: int) -> bytes:
        reply = self.command(f"p{register:x}")
        if len(reply) != 8 or re.fullmatch("[0-9a-fA-F]+", reply) is None:
            raise RuntimeError(f"Unsupported register read r{register}: {reply}")
        return bytes.fromhex(reply)

    def channel_address(self, channel: int) -> tuple[int, int]:
        self.write(BUFFER, b"\xcc" * 4)
        self.call(CHANNEL_ADDRESS, channel, BUFFER, BUFFER + 2)
        data = self.memory(BUFFER, 4)
        block, data_offset = data[0], int.from_bytes(data[2:], "little")
        # The stock mapper addresses RX/TX data, 16 bytes after the record name.
        offset = data_offset - 16
        if not 0x12 <= block <= 0x41 or offset < 0 or offset + 48 > 0xFFF:
            raise RuntimeError(f"Channel {channel} mapped outside a data record: {block:#x}:{offset:#x}.")
        return block, offset

    def read_block(self, block: int, offset: int, length: int) -> bytes:
        self.write(BUFFER, b"\xcc" * length)
        self.call(BLOCK_READ, block, offset, BUFFER, length)
        return self.memory(BUFFER, length)

    def logical_blocks(self) -> dict[int, bytes]:
        count = self.memory(0x030AB8CC, 1)[0]
        if not 1 <= count <= 200:
            raise RuntimeError(f"Unexpected L01 physical page count: {count}")
        tags = self.memory(0x2FEB4, count + 1)[1:]
        ids = [block for block in tags if block not in (0, 0xFF)]
        if len(ids) != len(set(ids)):
            raise RuntimeError("Runtime page map has duplicate logical blocks.")
        return {block: b"".join(self.read_block(block, offset, min(256, 0xFFF - offset))
                               for offset in range(0, 0xFFF, 256)) for block in ids}

    def native(self, operation: int, argument: int = 0, number: int = 0, text: int = 0) -> None:
        result = self.call(CHANNEL_PROBE, operation, argument, number, text)
        if result != 0:
            raise RuntimeError(f"Native channel operation {operation}/{argument} returned UiResult {result}.")


def verify(qemu: Path, firmware: Path, fixture: Path, out: Path, *, native_backend: bool = False) -> None:
    out.mkdir(parents=True, exist_ok=True)
    marker = out / "result.json"
    marker.unlink(missing_ok=True)
    original = fixture.read_bytes()
    if digest(original) != FIXTURE_SHA256:
        raise ValueError("Only the immutable, hash-pinned synthetic codeplug fixture is supported.")
    flash, iram, sram = source_images(firmware.read_bytes())
    inputs = out / "input"
    inputs.mkdir(exist_ok=True)
    for name, content in (("flash.bin", flash), ("iram.bin", iram), ("sram.bin", sram)):
        (inputs / name).write_bytes(content)
    (inputs / "flash.bin.sha256").write_text(digest(flash) + "\n", encoding="ascii")
    program = inputs / "flash.bin"
    if native_backend:
        build = out / "probe-build"
        subprocess.run([
            sys.executable, str(ROOT / "upstream" / "tools" / "src" / "dm32_patch_tools" / "build_manifest_patch.py"),
            str(ROOT / "firmware" / "ui" / "rewrite" / "l01-channel-probe.patch.json"),
            "--base", str(program), "--out", str(build),
            "--extra-allocations", str(ROOT / "firmware" / "ui" / "allocations.json"),
            "--require-claims", "--cskybuild", str(ROOT / "tools" / "csky-build.sh"),
        ], check=True, cwd=ROOT)
        summary = json.loads((build / "summary.json").read_text(encoding="utf-8"))
        program = build / "progmem_ERRANT_L01_CHANNEL_PROBE_patched.bin"
        image = program.read_bytes()
        if len(image) != 0x100000 or summary["base"]["sha256"] != digest(flash) or summary["image"]["sha256"] != digest(image):
            raise RuntimeError("Native channel probe image differs from its guarded build metadata.")
    expected = pages(original)[0x12][0x10:0x40]
    replacement = bytearray(expected)
    replacement[:16] = b"ERRANT TEST FM".ljust(16, b"\0")
    replacement[0x10:0x14] = bytes.fromhex("00255514")  # 145.52500 MHz in stock BCD.
    replacement[0x18] = (replacement[0x18] & ~6) | 4
    replacement[0x19] &= 0x7F
    with ServiceGuest(qemu, inputs, fixture, out / "write", program=program) as guest:
        mappings = {channel: guest.channel_address(channel) for channel in (1, 2, 3, 84, 85, 86, 4000)}
        if mappings[1] != (0x12, 0x10) or mappings[2] != (0x12, 0x40) or mappings[3] != (0x12, 0x70):
            raise RuntimeError(f"Channel addressing did not match the independently defined fixture: {mappings}")
        if guest.read_block(0x12, 0x10, 48) != expected:
            raise RuntimeError("Existing-block service read did not match the immutable fixture.")
        before_pages = guest.logical_blocks()
        if native_backend:
            guest.native(0)
            guest.native(1, 1)
            guest.native(2, 0, 14553500)
            guest.write(BUFFER, b"UNSAVED\0")
            guest.native(2, 3, text=BUFFER)
            if guest.read_block(0x12, 0x10, 48) != expected:
                raise RuntimeError("Native field staging wrote persistent data before Save.")
            guest.native(4)
            guest.native(1, 1)
            guest.native(2, 0, 14552500)
            guest.native(2, 2, 2)
            guest.native(2, 4, 0)
            guest.write(BUFFER, b"ERRANT TEST FM\0")
            guest.native(2, 3, text=BUFFER)
            guest.native(3)
        else:
            guest.write(BUFFER, replacement)
            guest.call(BLOCK_WRITE, 0x12, 0x10, BUFFER, len(replacement))
        if guest.read_block(0x12, 0x10, 48) != replacement:
            raise RuntimeError("Copy-on-write service failed immediate readback.")
        if native_backend:
            guest.native(7, number=BUFFER)
            current_channel = int.from_bytes(guest.memory(BUFFER, 4), "little")
            if current_channel != 1:
                raise RuntimeError(f"Native active-channel lookup returned {current_channel}, not fixture channel 1.")
            result = guest.call(CHANNEL_PROBE, 8, 1, 0, 0, watch_pc=RF_TUNE)
            if result != 0 or guest.last_watch is None:
                raise RuntimeError(f"Native live apply returned UiResult {result}.")
            applied = guest.last_watch
            if int.from_bytes(applied[:4], "little") != 14552500 or (applied[8] >> 1) & 3 != 2 or applied[9] & 0x80:
                raise RuntimeError("The stock RF tune service did not receive the newly saved RX/power/bandwidth.")
            selected = guest.memory(0x3E1D8, 51)
            if guest.call(CHANNEL_PROBE, 8, 2, 0, 0) != 10 or guest.memory(0x3E1D8, 51) != selected:
                raise RuntimeError("Native apply retuned an unrelated channel instead of reporting a conflict.")
            print("PASS: native live apply reaches stock RF tune with saved values; wrong-target apply is rejected", flush=True)
        dmr = bytearray(before_pages[0x12][0x40:0x70])
        dmr[0x18] = (dmr[0x18] & ~6) | 2
        dmr[0x1D] = (dmr[0x1D] & 0xE0) | 0x19
        if native_backend:
            guest.native(1, 2)
            guest.native(2, 2, 1)
            guest.native(2, 5, 1)
            guest.native(2, 6, 9)
            guest.native(3)
        else:
            guest.write(BUFFER, dmr)
            guest.call(BLOCK_WRITE, 0x12, 0x40, BUFFER, len(dmr))
        if guest.read_block(0x12, 0x40, 48) != dmr:
            raise RuntimeError("DMR power/slot/color commit failed immediate readback.")
        if native_backend:
            for field, value in ((0, 3), (1, 7), (2, 0), (3, 0), (4, 0), (5, 1), (6, 0), (7, 1)):
                if field == 0:
                    result = guest.call(CHANNEL_PROBE, 10, field, value, 0, watch_pc=0x2BB18)
                    if result != 0 or guest.last_watch_argument != 5712:
                        raise RuntimeError("Native brightness did not program the requested PWM duty.")
                else:
                    guest.native(10, field, value)
                guest.native(9, field, BUFFER)
                actual = int.from_bytes(guest.memory(BUFFER, 4), "little")
                if actual != value:
                    raise RuntimeError(f"Native setting {field} read {actual}, expected {value}.")
            if guest.call(CHANNEL_PROBE, 10, 0, 6, 0) != 5:
                raise RuntimeError("Native brightness accepted a value outside the six real UI choices.")
            guest.native(9, 0, BUFFER)
            if int.from_bytes(guest.memory(BUFFER, 4), "little") != 3:
                raise RuntimeError("Rejected brightness input changed the current setting.")
            print("PASS: native display/voice settings update stock runtime caches and preserve neighboring packed flags", flush=True)
        print("PASS: direct L01 channel mapper/read/write; no stock UI or editor invocation", flush=True)
    persisted = out / "write" / "datachip.bin"
    after = persisted.read_bytes()
    after_pages = pages(after)
    expected_bank = bytearray(before_pages[0x12])
    expected_bank[0x10:0x40] = replacement
    expected_bank[0x40:0x70] = dmr
    if after_pages[0x12] != expected_bank:
        raise RuntimeError("Channel commit changed unrelated bytes in its logical block.")
    expected_pages = dict(before_pages)
    expected_pages[0x12] = bytes(expected_bank)
    if native_backend:
        settings = bytearray(before_pages[4])
        settings[0x30] = 3
        settings[0x31] = 7
        settings[0x20] &= ~0x74
        expected_pages[4] = bytes(settings)
    if expected_pages.keys() != after_pages.keys() or any(
        expected_pages[block] != after_pages[block] for block in expected_pages
    ):
        differences = {
            f"{block:#x}": [{"offset": index, "expected": a, "actual": b}
                           for index, (a, b) in enumerate(zip(expected_pages[block], after_pages[block])) if a != b][:20]
            for block in expected_pages.keys() & after_pages.keys() if expected_pages[block] != after_pages[block]
        }
        (out / "differences.json").write_text(json.dumps(differences, indent=2) + "\n", encoding="utf-8")
        raise RuntimeError(f"Commit changed unexpected logical-block bytes: {differences}")
    if digest(fixture.read_bytes()) != FIXTURE_SHA256:
        raise RuntimeError("The immutable fixture was modified.")
    with ServiceGuest(qemu, inputs, persisted, out / "cold-boot", program=program) as guest:
        if native_backend:
            guest.native(0)
            guest.native(1, 1)
            guest.native(1, 2)
            for field, expected_value in ((0, 3), (1, 7), (2, 0), (3, 0), (4, 0), (5, 1), (6, 0), (7, 1)):
                guest.native(9, field, BUFFER)
                actual = int.from_bytes(guest.memory(BUFFER, 4), "little")
                if actual != expected_value:
                    raise RuntimeError(f"Cold-boot setting {field} read {actual}, expected {expected_value}.")
            for field, expected_value in ((2, 1), (5, 1), (6, 9)):
                guest.native(6, field, BUFFER)
                actual = int.from_bytes(guest.memory(BUFFER, 4), "little")
                if actual != expected_value:
                    raise RuntimeError(f"Cold-boot native DMR field {field} read {actual}, expected {expected_value}.")
        if guest.read_block(0x12, 0x10, 48) != replacement:
            raise RuntimeError("Channel record did not survive a cold boot.")
        if guest.read_block(0x12, 0x40, 48) != dmr:
            raise RuntimeError("DMR channel record did not survive a cold boot.")
        guest.write(BUFFER, b"\xcc" * 51)
        guest.call(HOME_SNAPSHOT, BUFFER, 0)
        snapshot = guest.memory(BUFFER, 51)
        if int.from_bytes(snapshot[:4], "little") != 14552500:
            raise RuntimeError("Cold-boot stock radio snapshot did not use the persisted RX frequency.")
        if (snapshot[8] >> 1) & 3 != 2 or snapshot[32:46] != b"ERRANT TEST FM":
            raise RuntimeError("Cold-boot stock snapshot did not use persisted power/name.")
        if snapshot[9] & 0x80:
            raise RuntimeError("Cold-boot snapshot did not use the persisted FM bandwidth.")
        guest.call(HOME_SNAPSHOT, BUFFER, 1)
        digital = guest.memory(BUFFER, 51)
        print(f"Cold-boot receiver B monitors {digital[32:48]!r}; edited DMR record is channel 2.", flush=True)
    marker.write_text(json.dumps({
        "passed": True, "emulator_only": True, "native_channel_backend": native_backend, "fixture_sha256": FIXTURE_SHA256,
        "program_sha256": digest(program.read_bytes()),
        "persisted_sha256": digest(after), "channel_addresses": mappings,
        "services": {"channel_address": CHANNEL_ADDRESS, "block_read": BLOCK_READ,
                     "block_write": BLOCK_WRITE, "home_snapshot": HOME_SNAPSHOT,
                     "radio_load_synchronized": 0x03056B00},
        "proof": ["direct service read/write", "unrelated logical blocks unchanged",
                  "immutable input unchanged", "cold-boot RX/name/power/bandwidth snapshot",
                  "cold-boot DMR power/slot/color record" + (" and native getters" if native_backend else ""),
                  *(["native live reload enters stock RF tune", "wrong-target apply rejected",
                     "display/voice setting runtime and cold-boot persistence with packed-flag preservation",
                     "six-level brightness bounds and exact PWM programming request"] if native_backend else [])],
    }, indent=2) + "\n", encoding="utf-8")
    print("PASS: name/RX/power survive cold boot; unrelated blocks and original fixture unchanged", flush=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--firmware", type=Path, required=True)
    parser.add_argument("--qemu", type=Path, required=True)
    parser.add_argument("--fixture", type=Path, default=ROOT / "local" / "fixtures" / "synthetic-datachip-v2.bin")
    parser.add_argument("--out", type=Path, default=ROOT / "local" / "ui-rewrite" / "services")
    parser.add_argument("--native-backend", action="store_true", help="Build and execute the native C channel transaction/backend, including staged Cancel.")
    args = parser.parse_args()
    args.out = args.out.resolve()
    if ROOT.is_relative_to(args.out) or args.firmware.resolve().is_relative_to(args.out) or args.fixture.resolve().is_relative_to(args.out):
        parser.error("Output must not contain the workspace or either immutable input.")
    try:
        verify(args.qemu.resolve(), args.firmware.resolve(), args.fixture.resolve(), args.out, native_backend=args.native_backend)
    except (OSError, ValueError, RuntimeError, RspError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"L01 storage verification failed: {error}\n")


if __name__ == "__main__":
    main()
