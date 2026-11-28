#!/usr/bin/env bash
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
set -eu
: "${CSKY_GCC_DIR:?Set CSKY_GCC_DIR to the isolated csky-elf toolchain bin directory.}"
case "${1-}" in
    csky-abiv2-elf-*) tool="${1#csky-abiv2-elf-}" ;;
    *) printf 'Expected a csky-abiv2-elf tool name.\n' >&2; exit 2 ;;
esac
shift
case "$tool" in
    gcc|as|ld|objcopy|objdump|readelf|nm|size) ;;
    *) printf 'Unsupported C-SKY build tool: %s\n' "$tool" >&2; exit 2 ;;
esac
exec "$CSKY_GCC_DIR/csky-elf-$tool" "$@"
