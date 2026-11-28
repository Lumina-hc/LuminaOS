#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
SDL="$ROOT/third_party/SDL"
SDK="$ROOT/third_party/LuminaOS-SDK"
COMPAT="$ROOT/ports/sdl3/compat"
UI="$ROOT/ports/sdl3/ui"
LIB="$ROOT/ports/sdl3/lib/libSDL3.a"
WLLIB="$ROOT/ports/wayland/lib/libwayland.a"
SRC="$ROOT/users/apps"
OUT="$(dirname "$0")"
UIOBJ="$ROOT/build64/sdl3/ui.o"

CFLAGS=(-ffreestanding -nostdlib -fno-pic -fno-pie -m64
        -mno-red-zone -mno-mmx -mno-80387 -fno-stack-protector
        -fno-asynchronous-unwind-tables -fno-unwind-tables
        -ffunction-sections -fdata-sections
        -O2 -Wall -std=gnu11
        -D__LUMINA__=1 -DSDL_MAIN_HANDLED -DLUMINA_SDL_HEAP_SIZE=4194304u
        -DSDL_SLOW_MEMCPY -DSDL_SLOW_MEMMOVE -DSDL_SLOW_MEMSET
        -I"$COMPAT/include" -I"$SDL/include" -I"$SDL/include/build_config"
        -I"$UI" -I"$ROOT/kernel/include" -I"$SDK/include")

mkdir -p "$(dirname "$UIOBJ")"
echo "=== Compiling ui.c ==="
x86_64-elf-gcc "${CFLAGS[@]}" -c "$UI/ui.c" -o "$UIOBJ"

LIBC="$ROOT/build64/sdl3/app_libc.o"
echo "=== Compiling compat libc ==="
x86_64-elf-gcc "${CFLAGS[@]}" -c "$COMPAT/libc.c" -o "$LIBC"

for src in "$SRC"/*.c; do
    name="$(basename "$src" .c)"
    [ "$name" = "wayland_demo" ] && continue
    work="$ROOT/build64/sdl3/$name.o"
    echo "=== Linking $name.elf ==="
    x86_64-elf-gcc "${CFLAGS[@]}" -c "$src" -o "$work"
    x86_64-elf-ld -T "$SDK/elf.ld" --gc-sections -e _start \
        -o "$OUT/$name.elf" "$work" "$UIOBJ" "$LIBC" "$LIB" "$WLLIB"
done

echo "=== Result ==="
ls -lh "$OUT"/*.elf
