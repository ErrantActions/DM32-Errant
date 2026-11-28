# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Build and validate the exact L01.048 native UI emulator image. Never flashes."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

from stock_image import prepare

ROOT = Path(__file__).resolve().parents[1]
SOURCE_SHA256 = "fda860febfcf1a234eed7fa73272112891074aac83746e4f8dfe224a2a700f8f"
IMAGE = "progmem_ERRANT_NATIVE_UI_patched.bin"


def source_images(data: bytes) -> tuple[bytes, bytes, bytes]:
    digest = hashlib.sha256(data).hexdigest()
    if digest != SOURCE_SHA256:
        raise ValueError(f"Native UI requires the exact stock L01.048 input {SOURCE_SHA256}; got {digest}.")
    return prepare(data, emulator_boot=True)


def load_native_image(data: bytes, directory: Path) -> tuple[bytes, bytes, bytes]:
    _, expected_iram, expected_sram = source_images(data)
    metadata = json.loads((directory / "native.json").read_text(encoding="utf-8"))
    if not isinstance(metadata, dict) or metadata.get("emulator_only") is not True:
        raise ValueError("Missing explicit emulator-only native build metadata.")
    if metadata.get("source_sha256") != SOURCE_SHA256:
        raise ValueError("Native build source hash does not match the supported integration profile.")
    flash = (directory / IMAGE).read_bytes()
    if len(flash) != 0x100000 or hashlib.sha256(flash).hexdigest() != metadata.get("image_sha256"):
        raise ValueError("Native firmware size or SHA256 differs from its build metadata.")
    iram = (directory / "input" / "iram.bin").read_bytes()
    sram = (directory / "input" / "sram.bin").read_bytes()
    if iram != expected_iram or sram != expected_sram:
        raise ValueError("Native initialized RAM differs from the verified stock emulator input.")
    return flash, iram, sram


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--firmware", type=Path, required=True)
    parser.add_argument("--out", type=Path, default=ROOT / "local" / "native-ui")
    args = parser.parse_args()
    args.out = args.out.resolve()
    if ROOT.is_relative_to(args.out) or args.firmware.resolve().is_relative_to(args.out):
        parser.error("Output must not contain the repository root or the original firmware.")
    marker = args.out / "native.json"
    try:
        flash, iram, sram = source_images(args.firmware.read_bytes())
        args.out.mkdir(parents=True, exist_ok=True)
        marker.unlink(missing_ok=True)
        (args.out / "verification" / "result.json").unlink(missing_ok=True)
        inputs = args.out / "input"
        inputs.mkdir(exist_ok=True)
        for name, content in (("flash.bin", flash), ("iram.bin", iram), ("sram.bin", sram)):
            (inputs / name).write_bytes(content)
        (inputs / "flash.bin.sha256").write_text(hashlib.sha256(flash).hexdigest() + "\n", encoding="ascii")
        subprocess.run([
            sys.executable, str(ROOT / "upstream" / "tools" / "src" / "dm32_patch_tools" / "build_manifest_patch.py"),
            str(ROOT / "firmware" / "ui" / "native-ui.patch.json"), "--base", str(inputs / "flash.bin"),
            "--out", str(args.out), "--extra-allocations", str(ROOT / "firmware" / "ui" / "allocations.json"),
            "--require-claims", "--cskybuild", str(ROOT / "tools" / "csky-build.sh"),
        ], check=True, cwd=ROOT)
        marker.write_text(json.dumps({
            "emulator_only": True, "source_sha256": SOURCE_SHA256,
            "image_sha256": hashlib.sha256((args.out / IMAGE).read_bytes()).hexdigest(),
            "native_state_address": 0x18005000, "profile": "L01.048",
        }, indent=2) + "\n", encoding="utf-8")
        load_native_image(args.firmware.read_bytes(), args.out)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        marker.unlink(missing_ok=True)
        parser.exit(1, f"Native UI build failed: {error}\n")
    print("Native C UI built. EMULATOR ONLY: do not flash any generated image or sector.")


if __name__ == "__main__":
    main()
