# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Exercise the native image in its own QEMU process with an immutable synthetic fixture."""

import argparse
import hashlib
import importlib
import json
import os
from pathlib import Path
import socket
import struct
import subprocess
import tempfile
import time

from native_ui import IMAGE, ROOT, load_native_image
from stock_ui import connect_guest, KEYS
from upstream.tools.src.dm32_patch_tools.gdb_rsp import RspClient


def verify(workdir: Path, build: Path, firmware: Path, fixture: Path, *, digital_first: bool = False) -> None:
    load_native_image(firmware.read_bytes(), build)
    fixture_hash = hashlib.sha256(fixture.read_bytes()).hexdigest()
    if fixture_hash != "54a0d9e493513fb6dcade0c62847bf3dc8160821a5b9f62a1aa90b59549fe342":
        raise ValueError("Verification requires the immutable synthetic UI fixture v2.")
    import sys
    sys.path.insert(0, str(workdir / "dm32uv-qemu" / "scripts"))
    fb = importlib.import_module("dm32fb")
    out = build / "verification" / ("dmr" if digital_first else "fm")
    out.mkdir(parents=True, exist_ok=True)
    (out / "result.json").unlink(missing_ok=True)
    guest_fixture = fixture
    if digital_first:
        data = bytearray(fixture.read_bytes())
        # The hash-pinned fixture places channels/routing/zones in physical pages 3/4/6.
        data[0x3010:0x3040], data[0x3040:0x3070] = data[0x3040:0x3070], data[0x3010:0x3040]
        data[0x4000:0x4002], data[0x4002:0x4004] = data[0x4002:0x4004], data[0x4000:0x4002]
        data[0x60b2:0x60b4] = b"\x01\x00"
        guest_fixture = out / "fixture-dmr.bin"
        guest_fixture.write_bytes(data)
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        port = probe.getsockname()[1]
    with tempfile.TemporaryDirectory(prefix="dm32-native-check-") as directory, (out / "guest.log").open("wb") as log:
        qmp_path = Path(directory) / "qmp.sock"
        raw = out / "screen.raw"
        raw.unlink(missing_ok=True)
        env = dict(os.environ)
        env.pop("DM32_SPINOR_OUT", None)
        for variable in ("DM32_KEYSEQ", "DM32_KNOB", "DM32_PINSEQ", "DM32_PTT"):
            env.pop(variable, None)
        env.update(DM32_SPINOR=str(guest_fixture), DM32_GRAMDUMP=str(raw), DM32_GRAMQUIET="150", DM32_ADC_CH2="0x300")
        process = subprocess.Popen([
            str(workdir / "qemu" / "build" / "qemu-system-cskyv2"), "-M", "dm32", "-cpu", "ck803",
            "-display", "none", "-serial", "null", "-monitor", "none", "-qmp", f"unix:{qmp_path},server=on,wait=off",
            "-gdb", f"tcp:127.0.0.1:{port}", "-kernel", str(build / IMAGE),
            "-device", f"loader,file={build / 'input' / 'iram.bin'},addr=0x10000",
            "-device", f"loader,file={build / 'input' / 'sram.bin'},addr=0x18000000",
            "-device", "loader,addr=0x0300c000,cpu-num=0",
        ], env=env, stdout=log, stderr=log)
        qmp = None
        captures: list[dict[str, object]] = []
        try:
            control = connect_guest(process, qmp_path)
            qmp = control

            def debugger(command: str) -> str:
                control.execute("stop")
                client = RspClient("127.0.0.1", port, timeout=5)
                try:
                    return client.command(command)
                finally:
                    client.close()
                    control.execute("cont")

            def memory(address: int, size: int) -> bytes:
                reply = debugger(f"m{address:x},{size:x}")
                if reply.startswith("E"):
                    raise RuntimeError(f"GDB read failed at {address:#x}: {reply}")
                data = bytes.fromhex(reply)
                if len(data) != size:
                    raise RuntimeError("Incomplete GDB memory reply.")
                return data

            def state() -> bytes:
                return memory(0x18005000, 50)

            def settle() -> None:
                deadline = time.monotonic() + 25
                while time.monotonic() < deadline:
                    remaining = control.execute("qom-get", {"path": "/machine", "property": "keyseq-remaining"})
                    value = state()
                    if value[:5] == bytes.fromhex("3155524501") and not remaining and not value[10] and not value[48]:
                        time.sleep(.6)
                        return
                    if process.poll() is not None:
                        raise RuntimeError("Native guest exited; inspect verification/guest.log.")
                    time.sleep(.15)
                raise TimeoutError("Native UI input/bridge failed to settle.")

            def press(name: str) -> None:
                control.execute("qom-set", {"path": "/machine", "property": "keyseq", "value": f"{KEYS[name]}:40:20"})
                settle()

            def snapshot(label: str) -> list[list[int]]:
                deadline = time.monotonic() + 5
                while True:
                    data = raw.read_bytes()
                    if len(data) == 256 * 320 * 2:
                        break
                    if time.monotonic() >= deadline:
                        raise RuntimeError(f"LCD dump remained incomplete: {len(data)} bytes.")
                    time.sleep(.025)
                rows = fb.to_panel(fb.split_rows(struct.unpack("<81920H", data), 256))
                rgb = [[fb.rgb565_to_rgb888(pixel) for pixel in row] for row in rows]
                image = fb.encode_png(fb.to_rgb_rows(rgb, 3))
                (out / f"{label}.png").write_bytes(image)
                captures.append({"label": label, "sha256": hashlib.sha256(image).hexdigest()})
                return rows

            def clock_tick(label: str) -> None:
                if debugger("Z1,301aad4,4") != "OK":
                    raise RuntimeError("Could not watch the legacy clock drawing path.")
                try:
                    if debugger("M307a1,1:ff") != "OK":
                        raise RuntimeError("Could not invalidate the stock clock's last-painted minute.")
                    deadline = time.monotonic() + 5
                    while True:
                        status = control.execute("query-status")
                        assert isinstance(status,dict) and status["running"], "Stock clock entered its legacy drawing path on a native screen."
                        if memory(0x307a1, 1) != b"\xff":
                            break
                        if time.monotonic() >= deadline:
                            raise TimeoutError("Stock RTC cache stopped updating.")
                        time.sleep(.1)
                    time.sleep(.6)
                    status = control.execute("query-status")
                    assert isinstance(status,dict) and status["running"], "Stock clock entered its legacy drawing path on a native screen."
                    rows = snapshot(label)
                    black = sum(pixel == 0 for row in rows[257:282] for pixel in row[18:226])
                    assert black == 0, f"Stock clock erased {black} native-body pixels."
                finally:
                    if debugger("z1,301aad4,4") != "OK":
                        raise RuntimeError("Could not remove the clock drawing watchpoint.")

            settle()
            home = snapshot("home")
            colored = sum(pixel != 0 for row in home[27:] for pixel in row)
            assert colored > 68000, f"Native LCD not rendered: only {colored} colored pixels."
            assert all(pixel != 0x07ff for row in home[27:] for pixel in row), "Legacy cyan mode badge overpainted native Home."
            def brightness(pixel: int) -> int:
                r,g,b = fb.rgb565_to_rgb888(pixel)
                return (r*3+g*6+b)//10
            assert brightness(home[69][175])-brightness(home[153][175]) >= 12, "Hero card lost its light-to-dark depth."
            assert brightness(home[160][3])-brightness(home[160][20]) >= 8, "Raised card shadow is missing."
            clock_tick("home-after-clock-tick")
            channels = memory(0x3e354, 48), memory(0x3e218, 48)
            expected = b"TEST DMR A" if digital_first else b"TEST FM"
            assert all(record[32:32+len(expected)] == expected for record in channels), "Native boot lost the synthetic channels."
            press("Down")
            assert state()[6] == 1, "Home Down did not focus standby."
            selected = snapshot("standby-focus")
            assert selected[169][20] == 0x6759 and selected[64][20] != 0x6759
            assert channels == (memory(0x3e354, 48), memory(0x3e218, 48)), "Home Down tuned a channel."
            press("Up")
            assert state()[6] == 0, "Home Up did not focus active channel."
            assert snapshot("active-focus")[64][20] == 0x6759
            assert channels == (memory(0x3e354, 48), memory(0x3e218, 48)), "Home Up tuned a channel."
            print("PASS: native LCD, visible focus and Home arrows without tuning", flush=True)

            for key, receiver in (("P1", 0), ("P1", 0), ("P2", 1), ("P2", 1)):
                press(key)
                displayed = state()[47]
                actual = memory(0x3e9dd, 1)[0] >> 7
                assert displayed == receiver and actual == receiver, f"{key}: wanted receiver {receiver}, displayed {displayed}, stock {actual}."
            snapshot("receiver-b")
            print("PASS: P1/P2 select real A/B idempotently", flush=True)

            press("4")
            press("Ok")
            assert state()[5:7] == bytes((1, 0)), "Apps did not open at its first item."
            apps = snapshot("apps")
            badge_colors = {apps[77+(i//2)*73][23+(i%2)*114] for i in range(6)}
            assert len(badge_colors) == 6, "App badges lost their distinct color identities."
            press("Down")
            assert state()[6] == 2, "App Down did not move a grid row."
            press("Ok")
            if digital_first:
                assert memory(0x320af, 1) != b"\0", "DMR Messages did not open its stock application."
                snapshot("stock-messages")
                for _ in range(5):
                    if memory(0x320af, 1) == b"\0":
                        break
                    press("Back")
                assert memory(0x320af, 1) == b"\0" and state()[5:7] == bytes((1,2)), "Messages did not return to its native tile."
            else:
                assert memory(0x320af, 1) == b"\0" and state()[5:7] == bytes((1,2)), "FM Messages opened an unsupported stock app."
                snapshot("fm-messages-unavailable")
            press("P2")
            assert state()[6] == 3, "App P2 did not move right."
            press("Back")
            assert state()[5:7] == bytes((0, 3)), "App Back did not preserve Home focus."
            print("PASS: native app grid and hardware navigation", flush=True)

            press("1")
            press("Ok")
            assert state()[5:7] == bytes((2, 0)), "Home Menu did not open this channel's settings."
            snapshot("channel-settings")
            clock_tick("settings-after-clock-tick")
            assert state()[5:7] == bytes((2,0)), "Clock tick changed the native selection."
            press("Ok")
            assert memory(0x320af, 1) != b"\0", "Stock frequency editor bridge did not leave Home."
            snapshot("stock-frequency-editor")
            for _ in range(20):
                if memory(0x320af, 1) == b"\0":
                    break
                press("Back")
            assert memory(0x320af, 1) == b"\0", "Stock editor did not return."
            assert state()[5] == 2, "Stock editor return lost the native channel selector."
            assert memory(0x3e354, 8) == channels[0][:8] and memory(0x3e218, 8) == channels[1][:8], "Editor cancel changed the channel frequencies."
            snapshot("returned-settings")
            press("Back")
            assert state()[5] == 0, "Channel Back did not restore native Home."
            print("PASS: direct channel settings, real stock editor and native return", flush=True)

            receiver = memory(0x3e9dd,1)[0] >> 7
            addresses = (0x3e354,0x3e218)
            power_opens = 0

            def reset_guest() -> None:
                nonlocal process,control,qmp
                command = process.args
                control.close()
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
                qmp_path.unlink(missing_ok=True)
                raw.unlink(missing_ok=True)
                process = subprocess.Popen(command,env=env,stdout=log,stderr=log)
                control = connect_guest(process,qmp_path)
                qmp = control
                settle()

            def wait_power_page(page: int) -> None:
                deadline = time.monotonic() + 25
                while state()[5] != page:
                    if time.monotonic() >= deadline:
                        current = state()
                        value = (memory(addresses[receiver]+8,1)[0] >> 1) & 3
                        raise TimeoutError(f"Power open {power_opens} did not reach page {page}; stock mode {memory(0x320af,1).hex()}, page {current[5]}, focus {current[6]}, stored power {value}.")
                    time.sleep(.1)
                settle()

            def open_power() -> None:
                nonlocal power_opens
                for attempt in range(3):
                    power_opens += 1
                    if state()[5] == 0:
                        press("Ok")
                    press("3")
                    press("Ok")
                    try:
                        wait_power_page(4)
                        break
                    except TimeoutError:
                        if attempt==2 or memory(0x320af,1)!=b"\0" or state()[5]!=2:
                            raise
                        print("Known baseline editor-entry failure; cold-resetting the isolated fixture before retry.",flush=True)
                        reset_guest()
                opened = state()
                assert opened[5] == 4, f"Power open {power_opens}: mode {memory(0x320af,1).hex()}, page {opened[5]}, focus {opened[6]}, notice {opened[45]}."
                rows = snapshot("native-power")
                assert sum(pixel != 0 for row in rows for pixel in row) > 75000, "Native power skin did not replace the whole stock screen."

            def focus_power(index: int) -> None:
                for _ in range(3):
                    if state()[6] == index:
                        break
                    press("P2")
                assert state()[5:7] == bytes((4,index)), "Power P2 did not navigate the real stock choice."

            def power_done() -> None:
                deadline = time.monotonic() + 25
                while memory(0x320af,1)[0] in (28,29,30):
                    if time.monotonic() >= deadline:
                        raise TimeoutError("Stock power controller did not complete Apply/Cancel.")
                    time.sleep(.1)
                settle()

            def leave_stock_menu() -> None:
                for _ in range(20):
                    if memory(0x320af,1) == b"\0":
                        break
                    press("Back")
                assert memory(0x320af,1) == b"\0", "Stock power menus did not return."
                wait_power_page(2)

            if not digital_first:
                reset_guest()
                before_power = (memory(0x3e1d8+8,1)[0] >> 1) & 3
                open_power()
                first_focus = state()[6]
                press("P1")
                assert state()[6] == (first_focus+2)%3, "Power P1 did not move to the previous choice."
                press("P2")
                assert state()[6] == first_focus, "Power P2 did not restore the next choice."
                focus_power(0)
                press("Back")
                power_done()
                assert ((memory(0x3e1d8+8,1)[0] >> 1) & 3) == before_power, "Power Cancel changed the real setting."
                leave_stock_menu()
                for index, value in ((0,2),(1,0),(2,1)):
                    reset_guest()
                    open_power()
                    focus_power(index)
                    press("Ok")
                    power_done()
                    actual = (memory(0x3e1d8+8,1)[0] >> 1) & 3
                    assert actual == value, f"Power choice {index} applied {actual}, expected {value}."
                    snapshot(f"power-saved-{value}")
                    leave_stock_menu()
                print("PASS: native FM TX Power, real High/Low/Mid apply, Cancel and unchanged stock navigation", flush=True)
            else:
                print("DMR TX Power retains the stock renderer; native replacement is explicitly FM-only.",flush=True)
        finally:
            if qmp is not None:
                qmp.close()
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
    text = (out / "guest.log").read_text(encoding="utf-8", errors="replace")
    assert "Execution cannot" not in text and "Invalid read" not in text and "Invalid write" not in text
    assert "lcd_mux=0" in text, "Native LCD writes violated keypad bus ownership."
    assert hashlib.sha256(fixture.read_bytes()).hexdigest() == fixture_hash
    (out / "result.json").write_text(json.dumps({
        "passed": True, "image_sha256": hashlib.sha256((build / IMAGE).read_bytes()).hexdigest(),
        "fixture_sha256": fixture_hash, "captures": captures,
    }, indent=2) + "\n", encoding="utf-8")
    print("PASS: no guest crash/LCD mux violation; fixture unchanged. Captures in", out, flush=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--workdir", type=Path, required=True)
    parser.add_argument("--firmware", type=Path, required=True)
    parser.add_argument("--build", type=Path, default=ROOT / "local" / "native-ui")
    parser.add_argument("--fixture", type=Path, default=ROOT / "local" / "fixtures" / "synthetic-datachip-v2.bin")
    args = parser.parse_args()
    try:
        root_result = args.build.resolve() / "verification" / "result.json"
        root_result.unlink(missing_ok=True)
        for digital_first in (False, True):
            verify(args.workdir.resolve(), args.build.resolve(), args.firmware.resolve(), args.fixture.resolve(),
                   digital_first=digital_first)
        root_result.write_text(json.dumps({
            "passed": True, "modes": ["fm", "dmr"],
            "native_power_modes": ["fm"],
            "image_sha256": hashlib.sha256((args.build / IMAGE).read_bytes()).hexdigest(),
        }, indent=2) + "\n", encoding="utf-8")
    except (OSError, ValueError, RuntimeError, AssertionError) as error:
        parser.exit(1, f"Native UI verification failed: {error}\n")


if __name__ == "__main__":
    main()
