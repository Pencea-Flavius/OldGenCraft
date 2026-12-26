#!/bin/sh
set -e
cd "$(dirname "$0")/.."
[ $# -ge 1 ] || { echo "usage: packaging/package.sh VERSION [psp|ps2|wii|gc|3ds|pc|android]..." >&2; exit 1; }
VERSION=$1; shift
[ $# -gt 0 ] || set -- psp ps2 wii gc 3ds pc android
NAME=Minecraft-Old-Gen-Edition-$VERSION
mkdir -p dist
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

need() { [ -e "$1" ] || { echo "missing $1: $2" >&2; exit 1; }; }

for p; do
    if [ "$p" = android ]; then
        need build/android/mcoldgen.apk "run make -f Makefile.android"
        cp build/android/mcoldgen.apk "dist/$NAME-Android.apk"
        echo "dist/$NAME-Android.apk: $(du -h "dist/$NAME-Android.apk" | cut -f1)"
        continue
    fi
    top=$WORK/$p
    case $p in
    psp) need EBOOT.PBP "run make"
         game=$top/PSP/GAME/MCOLDGEN; mkdir -p "$game"
         cp EBOOT.PBP "$game/"; out=PSP ;;
    ps2) need build/ps2/mcps2.elf "run make -f Makefile.ps2"
         game=$top/MCOLDGEN; mkdir -p "$game"
         cp build/ps2/mcps2.elf "$game/"; out=PS2 ;;
    wii) need build/wii/mcwii.dol "run make -f Makefile.wii"
         need data/images/terrain.png "run tools/get_minecraft_files.pyw"
         need data-wii/sound/sounds.bin "unpack the Wii and GameCube sound packs"
         game=$top/apps/mcwii; mkdir -p "$game"
         cp build/wii/mcwii.dol "$game/boot.dol"
         cp packaging/wii/icon.png "$game/"
         sed "s/@VERSION@/$VERSION/" packaging/wii/meta.xml > "$game/meta.xml"; out=Wii-WIP ;;
    gc)  need build/gc/mcgc.dol "run make -f Makefile.gc"
         need data/images/terrain.png "run tools/get_minecraft_files.pyw"
         need data-gc/sound/sounds.bin "unpack the Wii and GameCube sound packs"
         mkdir -p "$top"; game=
         python3 tools/mkdisc_gc.py "$top/Minecraft-Old-Gen-Edition.iso"; out=GameCube-WIP ;;
    3ds) need build/3ds/mcoldgen.3dsx "run make -f Makefile.3ds"
         game=$top/3ds/mcoldgen; mkdir -p "$game"
         cp build/3ds/mcoldgen.3dsx "$game/"; out=3DS-WIP ;;
    pc)  need build/pc/mcpsp "run make -f Makefile.pc"
         game=$top/$NAME-PC; mkdir -p "$game"
         cp build/pc/mcpsp "$game/minecraft"; strip "$game/minecraft"
         printf '#!/bin/sh\ncd "$(dirname "$0")" && exec ./minecraft\n' > "$game/play.sh"
         chmod +x "$game/play.sh"; out=PC-Linux-x86_64 ;;
    *)   echo "unknown platform: $p" >&2; exit 1 ;;
    esac
    if [ -n "$game" ]; then
        cp -r data "$game/data"
        [ $p != wii ] || cp -r data-wii/. "$game/data/"
        rm -rf "$game/data/sound/extra"
        [ $p = wii ] || cp tools/get_minecraft_files.pyw "$top/"
    fi
    if [ "$p" = 3ds ]; then
        if command -v "${MAKEROM:-makerom}" >/dev/null; then
            mkdir "$WORK/romfs"; mv "$game/data" "$WORK/romfs/"
            make -f Makefile.3ds cia MAKEROM="${MAKEROM:-makerom}" ROMFS="$WORK/romfs"
            mv "$WORK/romfs/data" "$game/"
            mv build/3ds/mcoldgen.cia "dist/$NAME-$out.cia"
            echo "dist/$NAME-$out.cia: $(du -h "dist/$NAME-$out.cia" | cut -f1)"
        else echo "no makerom: only the zip, no .cia" >&2; fi
    fi
    {
        cat "packaging/readme/$p.txt"
        [ -z "$game" ] || cat packaging/readme/folder.txt
        [ -e data/images/terrain.png ] || cat packaging/readme/files.txt
        cat packaging/readme/common.txt
        printf '\nVersion %s, built %s' "$VERSION" "$(date -u +%Y-%m-%d)"
        if git diff --quiet HEAD 2>/dev/null; then printf ', commit %s' "$(git rev-parse --short HEAD)"; fi
        echo
    } > "$top/README.txt"
    zip=$PWD/dist/$NAME-$out.zip
    rm -f "$zip"
    if command -v zip >/dev/null; then (cd "$top" && zip -qr -X "$zip" .)
    else (cd "$top" && python3 -m zipfile -c "$zip" *); fi
    echo "dist/${zip##*/}: $(du -h "$zip" | cut -f1)"
done
