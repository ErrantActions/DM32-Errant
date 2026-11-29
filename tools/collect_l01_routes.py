# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Collect stock widget descriptors for the mapped routes in isolated QEMU.

Research data only: following a recorded route is not service certification.
This does not install a UI, use a physical radio, or modify the original fixture.
"""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import time

from verify_l01_storage import FIXTURE_SHA256, ROOT, ServiceGuest, source_images
from gdb_rsp import RspError
from stock_ui import KEYS


def settle(guest: ServiceGuest) -> None:
    if guest.control is None:
        raise RuntimeError("Route guest lost its control connection.")
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        remaining = guest.control.execute("qom-get", {"path": "/machine", "property": "keyseq-remaining"})
        if not remaining:
            time.sleep(0.6)
            return
        if guest.process is None or guest.process.poll() is not None:
            raise RuntimeError("Route guest exited while processing a key.")
        time.sleep(0.05)
    raise TimeoutError("Recorded route key did not finish.")

def wait_for_home(guest: ServiceGuest) -> None:
    if guest.control is None:
        raise RuntimeError("Route guest lost its control connection.")
    deadline = time.monotonic() + 45
    stable = 0
    while time.monotonic() < deadline:
        guest.control.execute("stop")
        record = guest.memory(0x3E1D8, 51)
        mode = guest.memory(0x320AF, 1)[0]
        guest.control.execute("cont")
        ready = (mode == 0 and record[32:48].split(b"\0")[0] == b"TEST FM"
                 and int.from_bytes(record[:4], "little") == 14550000)
        stable = stable + 1 if ready else 0
        if stable >= 2:
            return
        if guest.process is None or guest.process.poll() is not None:
            raise RuntimeError("Route guest exited before its Home state became ready.")
        time.sleep(0.2)
    raise TimeoutError(f"Home initialization did not complete: mode {mode}, record {record.hex()}")


def collect(firmware: Path, qemu: Path, out: Path, limit: int, selected: list[int] | None = None) -> None:
    fixture = ROOT / "local" / "fixtures" / "synthetic-datachip-v2.bin"
    if hashlib.sha256(fixture.read_bytes()).hexdigest() != FIXTURE_SHA256:
        raise ValueError("The synthetic fixture differs from the immutable reference.")
    catalog = json.loads((ROOT / "docs" / "ui-routes.json").read_text(encoding="utf-8"))["routes"]
    routes = [(index, route) for index, route in enumerate(catalog, 1)
              if (index in selected if selected is not None else index <= limit)]
    flash, iram, sram = source_images(firmware.read_bytes())
    out.mkdir(parents=True, exist_ok=True)
    inputs = out / "input"
    inputs.mkdir(exist_ok=True)
    for name, data in (("flash.bin", flash), ("iram.bin", iram), ("sram.bin", sram)):
        (inputs / name).write_bytes(data)
    results: list[dict[str, object]] = []
    failures = 0
    for index, (route_id, route) in enumerate(routes, 1):
        directory = out / f"{route_id:03d}"
        entry: dict[str, object] = {"route": route_id, "group": route["group"], "item": route["item"],
                                   "service_certified": False, "home_readiness_verified": False}
        try:
            with ServiceGuest(qemu, inputs, fixture, directory, task_boundary=False) as guest:
                if guest.control is None:
                    raise RuntimeError("Route guest is not connected.")
                guest.control.execute("qom-set", {"path": "/machine", "property": "keyseq", "value": ""})
                guest.control.execute("cont")
                wait_for_home(guest)
                entry["home_readiness_verified"] = True
                for key in route["cold_boot_route"]:
                    guest.control.execute("qom-set", {"path": "/machine", "property": "keyseq",
                                                     "value": f"{KEYS[key]}:20:10"})
                    settle(guest)
                guest.control.execute("stop")
                entry.update(
                    collected=True,
                    screen_mode=guest.memory(0x320AF, 1)[0],
                    choice_count=int.from_bytes(guest.memory(0x3E5F4, 2), "little"),
                    choice_cursor=guest.memory(0x3E5C8, 1)[0],
                    choice_table=f"0x{int.from_bytes(guest.memory(0x3E900, 4), 'little'):08x}",
                    menu_rows=guest.memory(0x3E8F8, 1)[0],
                    menu_cursor=list(guest.memory(0x3E4E8, 4)),
                    menu_context=list(guest.memory(0x3E4E4, 16)),
                )
        except (OSError, RuntimeError, ValueError, RspError, KeyError) as error:
            failures += 1
            entry.update(collected=False, error=str(error))
        finally:
            # The disposable guest may mutate its output copy; never retain it as a codeplug.
            (directory / "datachip.bin").unlink(missing_ok=True)
        results.append(entry)
        (out / "descriptors.json").write_text(json.dumps({
            "research_only": True, "capture_version": 3, "clean_boot": True,
            "home_readiness_verified": all(record["home_readiness_verified"] for record in results),
            "key_settle_seconds": 0.6, "fixture_sha256": FIXTURE_SHA256, "routes": results,
            "failures": failures, "requested_routes": len(routes),
            "collection_finished": index == len(routes),
            "full_catalog_collected": len(routes) == 168 and index == 168 and failures == 0,
        }, indent=2) + "\n", encoding="utf-8")
        print(f"{index}/{len(routes)} {route['group']}: {route['item']} "
              f"{'COLLECTED' if entry['collected'] else 'FAILED: ' + str(entry['error'])}", flush=True)
    if hashlib.sha256(fixture.read_bytes()).hexdigest() != FIXTURE_SHA256:
        raise RuntimeError("The immutable fixture was modified.")
    if failures:
        raise RuntimeError(f"{failures} route descriptors could not be collected; see descriptors.json.")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--firmware", type=Path, required=True)
    parser.add_argument("--qemu", type=Path, required=True)
    parser.add_argument("--out", type=Path, default=ROOT / "local" / "ui-rewrite" / "route-services")
    parser.add_argument("--limit", type=int, default=168)
    parser.add_argument("--routes", help="Comma-separated catalog route IDs for targeted collection.")
    args = parser.parse_args()
    args.out = args.out.resolve()
    if not 1 <= args.limit <= 168:
        parser.error("--limit must be between 1 and 168.")
    selected = None
    if args.routes:
        try:
            selected = list(dict.fromkeys(int(value) for value in args.routes.split(",")))
        except ValueError:
            parser.error("--routes must contain numeric catalog IDs.")
        if not selected or any(value<1 or value>168 for value in selected):
            parser.error("--routes IDs must be between 1 and 168.")
    fixture = ROOT / "local" / "fixtures" / "synthetic-datachip-v2.bin"
    if ROOT.is_relative_to(args.out) or args.firmware.resolve().is_relative_to(args.out) or fixture.is_relative_to(args.out):
        parser.error("Output must not contain the workspace or stock firmware.")
    try:
        collect(args.firmware.resolve(), args.qemu.resolve(), args.out, args.limit, selected)
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"L01 route collection failed: {error}\n")


if __name__ == "__main__":
    main()
