#!/usr/bin/env bash
# Build the LuminaOS Wayland client shim (libwayland.a).
#
# The generated protocol headers from ports/sdl3/build_sdl.sh are needed for
# wayland-client.h, so run this after protocol generation.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
SRC="$ROOT/ports/wayland/src"
INC="$ROOT/ports/wayland/include"
PROTO="${PROTO_DIR:-$ROOT/build64/sdl3/wayland-generated-protocols}"
BUILD="$ROOT/build64/wayland"
OUT="$ROOT/ports/wayland/lib"

mkdir -p "$BUILD" "$OUT"

CFLAGS=(-ffreestanding -nostdlib -fno-pic -fno-pie -m64
        -mno-red-zone -mno-mmx -mno-80387 -fno-stack-protector
        -fno-asynchronous-unwind-tables -fno-unwind-tables
        -ffunction-sections -fdata-sections -O2 -Wall -std=gnu11
        -I"$INC" -I"$PROTO")

OBJS=()
for name in wayland-client wayland-util wayland-cursor xkbcommon; do
    echo "=== Compiling $name.c ==="
    x86_64-elf-gcc "${CFLAGS[@]}" -c "$SRC/$name.c" -o "$BUILD/$name.o"
    OBJS+=("$BUILD/$name.o")
done

echo "=== Archiving libwayland.a ==="
rm -f "$OUT/libwayland.a"
x86_64-elf-ar rcs "$OUT/libwayland.a" "${OBJS[@]}"
echo "Wrote $OUT/libwayland.a"
