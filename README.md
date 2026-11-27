# DM32-Errant

Stock-based feature patches for the Baofeng DM-32UV. The patch-development tools and documentation from
[awkaplan/dm32uv-re](https://github.com/awkaplan/dm32uv-re) are our base;
[DM32Mayhem](https://github.com/ErrantActions/DM32Mayhem) is a reference for feature ideas, not the firmware base.

## Layout

- `upstream/tools/`: the original patch builders, safety checks, API headers, templates, and example source.
- `upstream/docs/`: stock-behaviour and patch-development documentation.
- `upstream/tests/`: the original tooling tests.
- `upstream/data/`: allocation and occupied-region safety registries, without firmware.
- Future feature patches belong outside `upstream/`, in this project's `patches/` directory.

In our local multi-repository workspace, the preserved Mayhem checkout is in `../mayhem-reference/`, and the
original stock update files remain in `../Stock-Firmware/`. Neither is part of this repository.

## Upstream provenance and licensing

This is a **source-only derivative, not a full GitHub fork**. The imported snapshot is from
commit [`024a0a9ad269f725d24534d355b0f5c975ddb292`](https://github.com/awkaplan/dm32uv-re/commit/024a0a9ad269f725d24534d355b0f5c975ddb292).
Imported files retain their upstream content and notices.

Required Notice: Copyright 2026 Alex Kaplan (https://github.com/awkaplan/dm32uv-re)

The project uses the [PolyForm Noncommercial License 1.0.0](LICENSE.md). See
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) for separately licensed material. Mayhem retains its own license
in its separate repository.

Excluded from this snapshot:

- Vendor firmware, patched firmware sectors, extracted assets, and live radio captures.
- The reconstructed vendor corpus (`src/`, `include/`, `meta/`, `site/`, `build/` at the upstream root).
- Recorded emulator runs, machine-local dependency locks, and third-party submodules.

The preserved upstream documentation describes the complete upstream checkout. Its references to omitted files,
Docker environments, generated metadata, and firmware are not promises that those inputs are available here.

## Checks that run without a radio or firmware

From `upstream/tests/`, with Python 3.12 or newer:

```text
python -B -m unittest -v test_extra_allocations test_safety_gates.BuildPatchRefusesPerUnitSector test_lint_manifest.Pattern12Counters
```

These focused upstream tests exercise allocation collision checks, protected-sector refusal, and branch-count
validation using synthetic inputs. The complete upstream suite also needs excluded corpus data, firmware,
specifications, and/or a C-SKY toolchain and custom QEMU.

## Before building a feature

Read `upstream/docs/menu-system.md`, `upstream/docs/keypad-input.md`,
`upstream/docs/rtos-and-memory.md`, `upstream/docs/patch-patterns.md`, and `upstream/CLAUDE.md`.
Use the existing out-of-tree patch workflow described in `upstream/tools/README.md`; do not modify the imported
snapshot just to add a feature.

Stock emulation is currently blocked on an authorized full program-flash backup and exact firmware-build
compatibility. The supplied BFUV32-V2 update files are not complete emulator images. The upstream's verified
build is DM32.00.01.048; L01.048 compatibility has not been established.

Nothing in this project should automatically flash a radio. Verify expected bytes and memory claims before
every patch write. Never overwrite the per-unit sector at `0x0300b000`, and never stage emulator-only boot
patches for real hardware. Keep firmware, captures, calibration, identifiers, and generated images out of git.
