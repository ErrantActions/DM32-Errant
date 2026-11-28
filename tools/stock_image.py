# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Prepare a user-supplied L01.048 updater for application-only emulation."""

import argparse
import hashlib
import json
from pathlib import Path
import struct

FLASH_BASE = 0x03000000
APP_BASE = 0x0300C000
FLASH_SIZE = 0x100000
HEADER_SIZE = 0x100
BOOT_LITERALS = {
    0xC4: 0x18000800,
    0xC8: 0x18004BFC,
    0xCC: 0x0306FDC0,
    0xD0: 0x00010000,
    0xD4: 0x0002F098,
    0xD8: 0x030BD768,
    0xDC: 0x0002F098,
    0xE0: 0x0004A7B0,
}


def prepare(data: bytes, *, emulator_boot: bool = False) -> tuple[bytes, bytes, bytes]:
    if not data.startswith(b"BFUV32-V2") or data[0xFD:HEADER_SIZE] != b"END":
        raise ValueError("Expected a BFUV32-V2 update with END at header offset 0xFD.")
    app = data[HEADER_SIZE:]
    if len(app) < 0xE4 or app[:6] != bytes.fromhex("2c1101c02064"):
        raise ValueError("Missing or unsupported application boot stub.")
    if len(app) > FLASH_SIZE - (APP_BASE - FLASH_BASE):
        raise ValueError("Application exceeds the emulated program flash.")
    for offset, expected in BOOT_LITERALS.items():
        actual = struct.unpack_from("<I", app, offset)[0]
        if actual != expected:
            raise ValueError(
                f"Unsupported boot layout at application offset 0x{offset:X}: "
                f"got 0x{actual:08X}, expected 0x{expected:08X}."
            )
    for source, size in ((0x0306FDC0, 0x43FC), (0x030BD768, 0x1F098)):
        if source - APP_BASE < 0 or source - APP_BASE + size > len(app):
            raise ValueError(f"Update omits initialized RAM bytes at 0x{source:08X}.")
    flash = bytearray(b"\xFF" * FLASH_SIZE)
    offset = APP_BASE - FLASH_BASE
    flash[offset:offset + len(app)] = app
    if emulator_boot:
        # The debugger confirms this branch takes the missing-ALPU failure path.
        alpu_offset = 0xBD768 + (0x16C46 - 0x10000)
        if flash[alpu_offset:alpu_offset + 4] != bytes.fromhex("20e90400"):
            raise ValueError("Authentication branch bytes differ; refusing an emulator-only patch.")
        flash[alpu_offset:alpu_offset + 4] = bytes.fromhex("00330033")
        # Match the upstream emulator's synthetic hardware-binding record.
        flash[0xB10C:0xB110] = bytes.fromhex("ff18ffff")
    iram = bytearray(0x48000)
    iram[:0x1F098] = flash[0xBD768:0xDC800]
    sram = bytearray(0x8000)
    sram[0x800:0x4BFC] = flash[0x6FDC0:0x741BC]
    return bytes(flash), bytes(iram), bytes(sram)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("firmware", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--emulator-boot", action="store_true", help="Apply emulator-only ALPU and binding adapters.")
    args = parser.parse_args()
    try:
        data = args.firmware.read_bytes()
        flash, iram, sram = prepare(data, emulator_boot=args.emulator_boot)
    except (OSError, ValueError) as error:
        parser.exit(1, f"Stock image preparation failed: {error}\n")
    args.out.mkdir(parents=True, exist_ok=True)
    for name, content in (("flash.bin", flash), ("iram.bin", iram), ("sram.bin", sram)):
        (args.out / name).write_bytes(content)
    (args.out / "image.json").write_text(
        json.dumps({
            "input_sha256": hashlib.sha256(data).hexdigest(),
            "application_entry": APP_BASE,
            "application_bytes": len(data) - HEADER_SIZE,
            "emulator_only": True,
            "bootloader_included": False,
            "firmware_patches_applied": args.emulator_boot,
        }, indent=2) + "\n", encoding="utf-8"
    )
    print(f"Prepared application at 0x{APP_BASE:08X}; initialized RAM is present.")
    print("EMULATOR ONLY: generated flash.bin is not a radio backup or flashable release.")


if __name__ == "__main__":
    main()
