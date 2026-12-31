#!/usr/bin/env python3
"""Fills this game's data folder with Minecraft's own pictures, sounds and music.

Needs Minecraft: Java Edition installed on this computer, any version. The files come
straight from Mojang's servers (the ones the official launcher downloads from), about
105 MB, are checked, and are converted here. No account or password is asked for.

Double-click it (Windows: needs Python from python.org; Linux: python3 get_minecraft_files.pyw).
Sounds need ffmpeg: in the PATH, next to this file, or from  pip install imageio-ffmpeg

Without a window:  python3 get_minecraft_files.pyw MINECRAFT_FOLDER [data folder] [--console wii|gc|xbox]
The Wii, the GameCube and the Xbox have sound formats of their own: a data folder is for one console.
GameCube: with the game's disc folder beside data (it is in the download) this also makes the .iso.
"""
import array, functools, glob, hashlib, io, json, math, os, shutil, socket, struct, subprocess, sys, tempfile
import threading, urllib.request, zipfile, zlib
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(sys.executable if getattr(sys, 'frozen', False) else __file__))

CONSOLES = {
    '': ('PSP, PlayStation 2, 3DS, PC, Android', '<', 8, 22050, 11025, 44100, b'MCSG', b'MMU4', 'sounds.bin'),
    'wii': ('Wii', '>', 16, 24000, 24000, 48000, b'MCWS', b'MCWM', 'sounds_wii.bin'),
    'gc': ('GameCube', '>', 4, 24000, 24000, 48000, b'MCGA', b'MCWM', 'sounds_wii.bin'),
    'xbox': ('Original Xbox', '>', 4, 24000, 24000, 48000, b'MCGA', b'MCWM', 'sounds_wii.bin'),
}

def png_read(b):
    if b[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError('not a PNG')
    p, idat, pal, trns = 8, b'', b'', b''
    while p < len(b):
        n, kind = struct.unpack('>I4s', b[p:p + 8])
        d = b[p + 8:p + 8 + n]
        p += n + 12
        if kind == b'IHDR':
            w, h, depth, colour, _, _, lace = struct.unpack('>IIBBBBB', d)
        elif kind == b'PLTE': pal = d
        elif kind == b'tRNS': trns = d
        elif kind == b'IDAT': idat += d
    if lace or depth == 16:
        raise ValueError('unsupported PNG')
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[colour]
    raw, stride, bpp = zlib.decompress(idat), (w * ch * depth + 7) // 8, max(1, ch * depth // 8)
    prev, out = bytearray(stride), bytearray()
    key = struct.unpack('>%dH' % (len(trns) // 2), trns) if trns and colour in (0, 2) else None
    for y in range(h):
        f, row = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride if f else 0):
            a, u = row[i - bpp] if i >= bpp else 0, prev[i]
            if f == 1: row[i] = (row[i] + a) & 255
            elif f == 2: row[i] = (row[i] + u) & 255
            elif f == 3: row[i] = (row[i] + (a + u) // 2) & 255
            elif f == 4:
                c = prev[i - bpp] if i >= bpp else 0
                pa, pb, pc = abs(u - c), abs(a - c), abs(a + u - 2 * c)
                row[i] = (row[i] + (a if pa <= pb and pa <= pc else u if pb <= pc else c)) & 255
        prev = row
        if depth < 8:
            m = (1 << depth) - 1
            row = [(row[x * depth // 8] >> (8 - depth - x * depth % 8)) & m for x in range(w)]
        for x in range(w):
            v = tuple(row[x * ch:x * ch + ch])
            if colour == 3:
                out += pal[v[0] * 3:v[0] * 3 + 3] + bytes([trns[v[0]] if v[0] < len(trns) else 255])
            else:
                alpha = v[-1] if colour in (4, 6) else 0 if v == key else 255
                g = v[0] * 255 // ((1 << depth) - 1)
                out += bytes((g, g, g) if colour in (0, 4) else v[:3]) + bytes([alpha])
    return w, h, out

def png_write(path, w, h, px):
    raw = b''.join(b'\0' + bytes(px[y * w * 4:(y + 1) * w * 4]) for y in range(h))
    chunk = lambda k, d: struct.pack('>I', len(d)) + k + d + struct.pack('>I', zlib.crc32(k + d))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + '.tmp', 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))
    os.replace(path + '.tmp', path)

def minecraft_dirs():
    h = os.path.expanduser('~')
    w = os.environ.get('APPDATA', h)
    return [w + '/.minecraft', h + '/.minecraft', h + '/Library/Application Support/minecraft',
            h + '/.var/app/com.mojang.Minecraft/.minecraft', w + '/PrismLauncher', h + '/.local/share/PrismLauncher',
            h + '/.var/app/org.prismlauncher.PrismLauncher/data/PrismLauncher']

def has_minecraft(where):
    """A launcher's folder (official or Prism) with any Java Edition version in it."""
    for p in ('versions/*/*.jar', '.minecraft/versions/*/*.jar', 'libraries/com/mojang/minecraft/*/minecraft-*-client.jar'):
        for jar in glob.glob(os.path.join(glob.escape(where), p)):
            if zipfile.is_zipfile(jar):
                with zipfile.ZipFile(jar) as z:
                    if any(n.startswith('net/minecraft/client/') for n in z.namelist()):
                        return True
    return False

def find_ffmpeg():
    exe = 'ffmpeg.exe' if os.name == 'nt' else 'ffmpeg'
    for d in (HERE, getattr(sys, '_MEIPASS', HERE)):
        if os.path.isfile(os.path.join(d, exe)):
            return os.path.join(d, exe)
    if shutil.which('ffmpeg'):
        return shutil.which('ffmpeg')
    try:
        import imageio_ffmpeg
        return imageio_ffmpeg.get_ffmpeg_exe()
    except (ImportError, RuntimeError):
        return None

def find_data():
    """The game's data folder: next to this file, up to four folders below it, or beside its folder (the source code)."""
    if os.path.isfile(os.path.join(HERE, '..', 'data', 'java', 'recipe.json')):
        return os.path.normpath(os.path.join(HERE, '..', 'data'))
    for depth in range(5):
        for p in sorted(glob.glob(os.path.join(glob.escape(HERE), *['*'] * depth, 'data', 'java', 'recipe.json'))):
            return os.path.dirname(os.path.dirname(p))

CACHE = os.path.join(tempfile.gettempdir(), 'minecraft-files-cache')

socket.getaddrinfo = functools.lru_cache(None)(socket.getaddrinfo)

def fetch(url, sha1):
    path = os.path.join(CACHE, sha1)
    if os.path.exists(path):
        with open(path, 'rb') as f:
            b = f.read()
        if hashlib.sha1(b).hexdigest() == sha1:
            return b
    for attempt in range(3):
        try:
            with urllib.request.urlopen(url, timeout=60) as r:
                b = r.read()
            if hashlib.sha1(b).hexdigest() == sha1:
                break
        except OSError as e:
            if attempt == 2:
                raise ValueError("Could not download from Mojang's servers. Try again later.\n\n%s" % e)
    else:
        raise ValueError("A file from Mojang's servers arrived damaged. Try again.")
    os.makedirs(CACHE, exist_ok=True)
    tmp = '%s.%d' % (path, threading.get_ident())
    with open(tmp, 'wb') as f:
        f.write(b)
    os.replace(tmp, path)
    return b

def fetch_sound(sha1):
    return fetch('https://resources.download.minecraft.net/%s/%s' % (sha1[:2], sha1), sha1)

def ffmpeg(exe, data, *args):
    r = subprocess.run([exe, '-v', 'error', '-i', '-', '-vn', '-ac', '1', *args, '-'], input=data, capture_output=True,
                       creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    if r.returncode or not r.stdout:
        raise ValueError('ffmpeg could not convert a sound:\n' + r.stderr.decode('utf-8', 'replace')[-300:])
    return r.stdout

def louder(pcm, trim):
    """The game's own mastering (tools/mksounds.py): gain 2 into a soft limit."""
    a = array.array('h', pcm)
    if sys.byteorder == 'big':
        a.byteswap()
    return array.array('h', (int(32767.0 * math.tanh(2.0 * trim * s / 32767.0)) for s in a))

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
        118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
        1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
        6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]

def adpcm(pcm):
    """The GameCube's (tools/mksounds_gc.py): IMA ADPCM, low nibble first, starting from nothing."""
    pred = index = 0
    out = bytearray((len(pcm) + 1) // 2)
    for i, s in enumerate(pcm):
        step, d = STEP[index], s - pred
        n, v = 0, step >> 3
        if d < 0: n, d = 8, -d
        if d >= step: n |= 4; d -= step; v += step
        if d >= step >> 1: n |= 2; d -= step >> 1; v += step >> 1
        if d >= step >> 2: n |= 1; v += step >> 2
        pred = max(-32768, pred - v) if n & 8 else min(32767, pred + v)
        index = max(0, index - 1) if n & 7 < 4 else min(88, index + 2 * (n & 7) - 6)
        out[i >> 1] |= n << 4 if i & 1 else n
    return bytes(out)

def packed(pcm, bits, order):
    """-> bytes, as the console's pack holds them, and how many samples."""
    if bits == 4:
        d = adpcm(pcm)
        return d + bytes(-len(d) % 32), len(pcm)
    if bits == 8:
        return bytes(max(-128, min(127, (s + 128) >> 8)) & 255 for s in pcm), len(pcm)
    if (order == '>') == (sys.byteorder == 'little'):
        pcm = pcm[:]
        pcm.byteswap()
    return pcm.tobytes(), len(pcm)

def write_pack(path, order, magic, rate, unit, entries, tail=b''):
    """entries: (name, bytes, length for the index); offsets count `unit` bytes."""
    index, off = b'', 0
    for name, d, n in entries:
        index += name.encode().ljust(24, b'\0') + struct.pack(order + 'II', off, n)
        off += len(d) // unit
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + '.tmp', 'wb') as f:
        f.write(magic + struct.pack(order + 'III', len(entries), off * unit + len(tail), rate) + index)
        for _, d, _ in entries:
            f.write(d)
        f.write(tail)
    os.replace(path + '.tmp', path)

def read_pack(path, order, unit):
    with open(path, 'rb') as f:
        b = f.read()
    count = struct.unpack_from(order + 'I', b, 4)[0]
    for i in range(count):
        name, off, n = struct.unpack_from(order + '24sII', b, 16 + 32 * i)
        at = 16 + 32 * count + off * unit
        yield name.split(b'\0')[0].decode(), b[at:at + n * unit]

def sounds(recipe, data, exe, pool, step, console):
    _, order, bits, rate, cave_rate, music_rate, magic, music_magic, extra = CONSOLES[console]
    folder, trim = os.path.join(data, 'sound'), recipe['trim']

    def effect(job):
        name, sha1, rate = job
        pcm = louder(ffmpeg(exe, fetch_sound(sha1), '-ar', str(rate), '-f', 's16le'), trim.get(name, 1.0))
        step()
        return (name, *packed(pcm, bits, order))

    def track(job):
        name, sha1, gain = job
        mp3 = ffmpeg(exe, fetch_sound(sha1), '-af', 'volume=%sdB' % gain, '-ar', str(music_rate), '-c:a', 'libmp3lame',
                     '-b:a', '128k', '-write_xing', '0', '-id3v2_version', '0', '-f', 'mp3')
        step()
        return name, mp3, len(mp3)
    unit, tail = (1, bytes(128)) if bits == 4 else (bits // 8, b'')
    fx = list(pool.map(effect, [(n, h, rate) for n, hs in recipe['sounds'].items() for h in hs]))
    for name, d in read_pack(os.path.join(data, 'java', extra), order, 1 if bits == 8 else 2):
        if bits == 4:
            pcm = array.array('h', d)
            if sys.byteorder == 'little':
                pcm.byteswap()
            fx.append((name, *packed(pcm, bits, order)))
        else:
            fx.append((name, d, len(d) // unit))
    fx.sort(key=lambda e: e[0])
    write_pack(os.path.join(folder, 'sounds.bin'), order, magic, rate, unit, fx, tail)
    write_pack(os.path.join(folder, 'caves.bin'), order, magic, cave_rate, unit,
               list(pool.map(effect, [('ambient.cave', h, cave_rate) for h in recipe['caves']])), tail)
    for pack, tracks in recipe['music'].items():
        write_pack(os.path.join(folder, pack), order, music_magic, music_rate, 1, list(pool.map(track, tracks)))

def pictures(recipe, data, jar, step=lambda: None):
    with zipfile.ZipFile(jar) as z:
        cache = {}

        def read(name):
            if name not in cache:
                cache[name] = png_read(z.read(name))
            return cache[name]
        for ours, java in recipe['files'].items():
            png_write(os.path.join(data, 'images', ours), *read(java))
            step()
        for ours in sorted(recipe['atlas'], key=lambda n: n == 'terrain.png'):
            with open(os.path.join(data, 'java', os.path.basename(ours)), 'rb') as f:
                w, h, px = png_read(f.read())
            for c, r, java, sx, sy in recipe['atlas'][ours]:
                sw, _, spx = read(java)
                for y in range(16):
                    s, d = ((sy + y) * sw + sx) * 4, ((r * 16 + y) * w + c * 16) * 4
                    px[d:d + 64] = spx[s:s + 64]
            png_write(os.path.join(data, 'images', ours), w, h, px)
            step()

def install(where, data, console='', progress=lambda done, total: None):
    if not has_minecraft(where):
        raise ValueError('There is no Minecraft: Java Edition in that folder.\n\nInstall it from the Minecraft launcher, '
                         'start it once, and choose its folder (.minecraft).')
    if not os.path.isfile(os.path.join(data, 'java', 'recipe.json')):
        raise ValueError("That is not this game's data folder.")
    exe = find_ffmpeg()
    if not exe:
        raise ValueError('ffmpeg is needed to convert the sounds.\n\nLinux: install the ffmpeg package.\n'
                         'Windows: put ffmpeg.exe next to this program.')
    with open(os.path.join(data, 'java', 'recipe.json')) as f:
        recipe = json.load(f)
    total = 1 + len(recipe['files']) + len(recipe['atlas']) + len(recipe['caves']) + sum(
        map(len, [*recipe['sounds'].values(), *recipe['music'].values()]))
    lock, done = threading.Lock(), [0]

    def step():
        with lock:
            done[0] += 1
        progress(done[0], total)
    jar = io.BytesIO(fetch(recipe['client']['url'], recipe['client']['sha1']))
    step()
    pool = ThreadPoolExecutor(min(6, os.cpu_count() or 2))
    try:
        sounds(recipe, data, exe, pool, step, console)
    finally:
        pool.shutdown(cancel_futures=True)
    pictures(recipe, data, jar, step)
    shutil.rmtree(CACHE, ignore_errors=True)

def disc(data):
    """The GameCube starts from a disc: made here if the game itself is beside the data folder. -> its path"""
    parts = [os.path.join(data, '..', 'disc', n) for n in ('mcgc.dol', 'apploader.bin')]
    if not all(map(os.path.isfile, parts)):
        return None
    import mkdisc_gc
    dol, app = (open(p, 'rb').read() for p in parts)
    out = os.path.normpath(os.path.join(data, '..', 'Minecraft-Old-Gen-Edition.iso'))
    mkdisc_gc.make(out, mkdisc_gc.folder(data), app, dol)
    return out

def window():
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk
    root = tk.Tk()
    root.title('Get the Minecraft files')
    root.resizable(False, False)
    box = ttk.Frame(root, padding=20)
    box.grid()
    mc = tk.StringVar(value=next((d for d in minecraft_dirs() if has_minecraft(d)), ''))
    data = tk.StringVar(value=find_data() or '')
    say = tk.StringVar(value='Found Minecraft on this computer.' if mc.get() else
                       'Install Minecraft: Java Edition from its launcher, then choose its folder.')

    def row(y, label, var):
        def browse():
            p = filedialog.askdirectory(title=label, mustexist=True, initialdir=var.get() or os.path.expanduser('~'))
            if p:
                var.set(p)
        ttk.Label(box, text=label).grid(row=y, column=0, columnspan=2, sticky='w')
        ttk.Entry(box, textvariable=var, width=60).grid(row=y + 1, column=0, pady=(2, 12))
        ttk.Button(box, text='Browse...', command=browse).grid(row=y + 1, column=1, padx=(8, 0), pady=(2, 12))
    row(0, 'Your Minecraft folder (Java Edition, any version)', mc)
    row(2, "This game's data folder", data)
    ttk.Label(box, text='You play on').grid(row=4, column=0, sticky='w')
    names = [c[0] for c in CONSOLES.values()]
    console = ttk.Combobox(box, values=names, state='readonly', width=57)
    console.current(0)
    console.grid(row=5, column=0, sticky='w', pady=(2, 12))
    bar = ttk.Progressbar(box)
    bar.grid(row=6, column=0, columnspan=2, sticky='ew')
    ttk.Label(box, textvariable=say).grid(row=7, column=0, columnspan=2, pady=12)
    state = {'at': (0, 1), 'end': None, 'iso': None}

    def work(where, out, which):
        try:
            install(where, out, which, lambda done, total: state.update(at=(done, total)))
            state['iso'] = disc(out) if which == 'gc' else None
            state['end'] = ''
        except Exception as e:
            state['end'] = str(e) or type(e).__name__

    def poll():
        bar.configure(value=state['at'][0], maximum=state['at'][1])
        if state['end'] is None:
            root.after(100, poll)
            return
        button.state(['!disabled'])
        say.set('That did not work.' if state['end'] else 'Done. Your disc is ready: ' + os.path.basename(state['iso']) if state['iso'] else
                'Done. The game is ready to play, or to copy to your console.')
        if state['end']:
            messagebox.showerror('Get the Minecraft files', state['end'])

    def go():
        if not mc.get() or not data.get():
            messagebox.showerror('Get the Minecraft files', 'Choose both folders first.')
            return
        button.state(['disabled'])
        say.set("Downloading from Mojang and converting. This takes a few minutes.")
        state.update(at=(0, 1), end=None)
        threading.Thread(target=work, args=(mc.get(), data.get(), list(CONSOLES)[console.current()]), daemon=True).start()
        poll()
    button = ttk.Button(box, text='Get textures, sounds and music', command=go)
    button.grid(row=8, column=0, columnspan=2)
    if '--press' in sys.argv:
        root.after(500, button.invoke)
    root.mainloop()

if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if a != '--press']
    which = ''
    if '--console' in args:
        i = args.index('--console')
        which = args[i + 1] if i + 1 < len(args) else '?'
        del args[i:i + 2]
        if which not in CONSOLES:
            sys.exit('--console takes wii, gc or xbox')
    if args:
        out = args[1] if len(args) > 1 else find_data()
        if not out:
            sys.exit('The data folder was not found; give it after the Minecraft folder.')
        try:
            install(args[0], out, which)
            out = which == 'gc' and disc(out) or out
        except (ValueError, OSError) as e:
            sys.exit(str(e))
        print('Done: ' + out)
    else:
        window()
