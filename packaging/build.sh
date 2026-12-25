#!/bin/sh
set -e
cd "$(dirname "$0")/.."
[ $# -gt 0 ] || { echo "usage: packaging/build.sh psp|ps2|wii|gc|3ds|pc|android..." >&2; exit 1; }
export PSPDEV="${PSPDEV:-/usr/local/pspdev}"
export PATH="$PSPDEV/bin:$PATH"
for p; do
    case $p in
    psp) make -j"$(nproc)" ;;
    ps2|wii|gc|3ds|pc|android) make -f "Makefile.$p" -j"$(nproc)" ;;
    *) echo "unknown platform: $p" >&2; exit 1 ;;
    esac
done
