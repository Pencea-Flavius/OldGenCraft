#!/usr/bin/env python3
import os, struct, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PRE = os.path.join(os.environ.get("DEVKITPPC", "/opt/devkitpro/devkitPPC"), "bin", "powerpc-eabi-")
DOL = os.path.join(HERE, "build", "gc", "mcgc.dol")

def files():
    out = {}
    d = os.path.join(HERE, "data", "sound")
    if os.path.exists(d + "/sounds.bin"):
        with open(d + "/sounds.bin", "rb") as f:
            if f.read(4) == b"MCGA": out = folder(os.path.join(HERE, "data"), lambda p: p.startswith("sound/"))
    out.update(folder(os.path.join(HERE, "data"), lambda p: not p.startswith("sound/")))
    out.update(folder(os.path.join(HERE, "data-wii"), lambda p: p.startswith("sound/") and p[6:] not in ("sounds.bin", "caves.bin")))
    out.update(folder(os.path.join(HERE, "data-gc"), lambda p: True))
    return out

def folder(base, keep=lambda p: True):
    out = {}
    for d, _s, names in os.walk(base):
        for n in names:
            rel = os.path.relpath(os.path.join(d, n), base).replace(os.sep, "/")
            if keep(rel) and not rel.startswith(("showcase/", "java/", "sound/extra/")) and not rel.endswith((".h", ".pvr", ".pvr4", ".pvrtc")):
                out["data/" + rel] = os.path.join(d, n)
    return out

def apploader():
    with tempfile.TemporaryDirectory() as t:
        elf, raw = os.path.join(t, "a.elf"), os.path.join(t, "a.bin")
        subprocess.check_call([PRE + "gcc", "-mogc", "-mcpu=750", "-meabi", "-O2", "-ffreestanding", "-nostdlib", "-fno-builtin", "-msdata=none",
            "-Wl,--build-id=none",
            "-T", os.path.join(HERE, "src", "platform", "gc", "apploader.ld"), "-o", elf, os.path.join(HERE, "src", "platform", "gc", "apploader.c")])
        subprocess.check_call([PRE + "objcopy", "-O", "binary", elf, raw])
        return open(raw, "rb").read()

def table(names):
    tree = {}
    for p in names:
        d = tree
        *dirs, leaf = p.split("/")
        for x in dirs: d = d.setdefault(x, {})
        d[leaf] = p
    rows = [["", 1, 0, 0]]
    def walk(d, me):
        for n in sorted(d, key=str.lower):
            i = len(rows)
            if isinstance(d[n], dict): rows.append([n, 1, me, 0]); walk(d[n], i); rows[i][3] = len(rows)
            else: rows.append([n, 0, d[n], 0])
    walk(tree, 0)
    rows[0][3] = len(rows)
    return rows

def make(out, src, app, dol):
    for need in ("data/sound/sounds.bin", "data/sound/music.bin", "data/images/terrain.png"):
        if need not in src: raise ValueError("no %s: run tools/get_minecraft_files.pyw and choose GameCube" % need)
    up = lambda n, a=2048: (n + a - 1) // a * a
    app += b"\0" * (-len(app) % 32)
    rows = table(src)
    names, blob = [], b""
    for r in rows: names.append(len(blob)); blob += r[0].encode() + b"\0" if r[0] else b""
    size = 12 * len(rows) + len(blob)
    fst_at = up(0x2460 + len(app)); dol_at = up(fst_at + size); at = up(dol_at + len(dol))
    where = {}
    for p in sorted(src, key=lambda p: (p.startswith("data/sound/"), p)):
        where[p] = (at, os.path.getsize(src[p])); at = up(at + where[p][1])
    fst = b""
    for r, n in zip(rows, names):
        a, b = (r[2], r[3]) if r[1] else where[r[2]]
        fst += struct.pack(">III", r[1] << 24 | n, a, b)
    fst += blob
    head = bytearray(0x2440)
    head[0:8] = b"GMCEHB\0\0"
    struct.pack_into(">I", head, 0x1C, 0xC2339F3D)
    head[0x20:0x20 + 9] = b"Minecraft"
    struct.pack_into(">6I", head, 0x420, dol_at, fst_at, size, size, fst_at, at - fst_at)
    struct.pack_into(">I", head, 0x440 + 0x18, 1)
    with open(out + ".part", "wb") as f:
        f.write(head)
        f.write(b"2026/12/23".ljust(16, b"\0") + struct.pack(">III", 0x81200000, len(app), 0) + b"\0" * 4 + app)
        for pos, data in ((fst_at, fst), (dol_at, dol)): f.seek(pos); f.write(data)
        for p, (pos, n) in where.items():
            f.seek(pos)
            data = open(src[p], "rb").read()
            assert len(data) == n, p
            f.write(data)
        f.truncate(up(at + 32768, 32768))
    os.replace(out + ".part", out)
    print("%s: %d files, %.0f MB, apploader %d bytes" % (os.path.basename(out), len(src), at / 2**20, len(app)))

if __name__ == "__main__":
    if sys.argv[1:2] == ["--apploader"]:
        with open(sys.argv[2], "wb") as f: f.write(apploader())
    else:
        try: make(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "build", "gc", "mcgc.iso"), files(), apploader(), open(DOL, "rb").read())
        except ValueError as e: sys.exit(str(e))
