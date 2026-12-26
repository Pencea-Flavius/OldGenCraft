#!/usr/bin/env python3
"""Fills this game's data folder with Minecraft's own pictures, sounds and music.

Needs Minecraft: Java Edition installed on this computer, any version. The files come
straight from Mojang's servers (the ones the official launcher downloads from), about
105 MB, are checked, and are converted here. No account or password is asked for.

Double-click it (Windows: needs Python from python.org; Linux: python3 get_minecraft_files.pyw).
Sounds need ffmpeg: in the PATH, next to this file, or from  pip install imageio-ffmpeg

Without a window:  python3 get_minecraft_files.pyw MINECRAFT_FOLDER [data folder]
"""
import array, glob, hashlib, io, json, math, os, shutil, struct, subprocess, sys, tempfile
import threading, urllib.request, zipfile, zlib
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(sys.executable if getattr(sys, 'frozen', False) else __file__))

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

def louder(pcm, trim, bits, order):
    """The game's own mastering (tools/mksounds.py): gain 2 into a soft limit, then 8 or 16 bits."""
    a = array.array('h', pcm)
    if sys.byteorder == 'big':
        a.byteswap()
    out = array.array('h', (int(32767.0 * math.tanh(2.0 * trim * s / 32767.0)) for s in a))
    if bits == 8:
        return bytes(max(-128, min(127, (s + 128) >> 8)) & 255 for s in out)
    if (order == '>') == (sys.byteorder == 'little'):
        out.byteswap()
    return out.tobytes()

def write_pack(path, order, magic, rate, unit, entries):
    """entries: (name, bytes); offsets and lengths count `unit` bytes."""
    index, off = b'', 0
    for name, d in entries:
        index += name.encode().ljust(24, b'\0') + struct.pack(order + 'II', off, len(d) // unit)
        off += len(d) // unit
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + '.tmp', 'wb') as f:
        f.write(struct.pack(order + 'IIII', magic, len(entries), off * unit, rate) + index)
        for _, d in entries:
            f.write(d)
    os.replace(path + '.tmp', path)

def read_pack(path, order, unit):
    with open(path, 'rb') as f:
        b = f.read()
    count = struct.unpack_from(order + 'I', b, 4)[0]
    for i in range(count):
        name, off, n = struct.unpack_from(order + '24sII', b, 16 + 32 * i)
        at = 16 + 32 * count + off * unit
        yield name.split(b'\0')[0].decode(), b[at:at + n * unit]

def sounds(recipe, data, exe, pool, step):
    order, folder = recipe['order'], os.path.join(data, 'sound')
    trim = recipe['trim']

    def effect(job):
        name, sha1, rate = job
        pcm = ffmpeg(exe, fetch_sound(sha1), '-ar', str(rate), '-f', 's16le')
        step()
        return name, louder(pcm, trim.get(name, 1.0), recipe['bits'], order)

    def track(job):
        name, sha1, gain = job
        mp3 = ffmpeg(exe, fetch_sound(sha1), '-af', 'volume=%sdB' % gain, '-ar', str(recipe['music_rate']), '-c:a', 'libmp3lame',
                     '-b:a', '128k', '-write_xing', '0', '-id3v2_version', '0', '-f', 'mp3')
        step()
        return name, mp3
    unit, magic = recipe['bits'] // 8, recipe['sound_magic']
    rate = recipe['sound_rate']
    fx = list(pool.map(effect, [(n, h, rate) for n, hs in recipe['sounds'].items() for h in hs]))
    fx += read_pack(os.path.join(data, 'java', 'sounds.bin'), order, unit)
    fx.sort(key=lambda e: e[0])
    write_pack(os.path.join(folder, 'sounds.bin'), order, magic, rate, unit, fx)
    rate = recipe['cave_rate']
    write_pack(os.path.join(folder, 'caves.bin'), order, magic, rate, unit,
               list(pool.map(effect, [('ambient.cave', h, rate) for h in recipe['caves']])))
    for pack, tracks in recipe['music'].items():
        write_pack(os.path.join(folder, pack), order, recipe['music_magic'], recipe['music_rate'], 1, list(pool.map(track, tracks)))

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

def install(where, data, progress=lambda done, total: None):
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
        sounds(recipe, data, exe, pool, step)
    finally:
        pool.shutdown(cancel_futures=True)
    pictures(recipe, data, jar, step)
    shutil.rmtree(CACHE, ignore_errors=True)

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
    bar = ttk.Progressbar(box)
    bar.grid(row=4, column=0, columnspan=2, sticky='ew')
    ttk.Label(box, textvariable=say).grid(row=5, column=0, columnspan=2, pady=12)
    state = {'at': (0, 1), 'end': None}

    def work(where, out):
        try:
            install(where, out, lambda done, total: state.update(at=(done, total)))
            state['end'] = ''
        except Exception as e:
            state['end'] = str(e) or type(e).__name__

    def poll():
        bar.configure(value=state['at'][0], maximum=state['at'][1])
        if state['end'] is None:
            root.after(100, poll)
            return
        button.state(['!disabled'])
        say.set('That did not work.' if state['end'] else 'Done. The game is ready to play, or to copy to your console.')
        if state['end']:
            messagebox.showerror('Get the Minecraft files', state['end'])

    def go():
        if not mc.get() or not data.get():
            messagebox.showerror('Get the Minecraft files', 'Choose both folders first.')
            return
        button.state(['disabled'])
        say.set("Downloading from Mojang and converting. This takes a few minutes.")
        state.update(at=(0, 1), end=None)
        threading.Thread(target=work, args=(mc.get(), data.get()), daemon=True).start()
        poll()
    button = ttk.Button(box, text='Get textures, sounds and music', command=go)
    button.grid(row=6, column=0, columnspan=2)
    if '--press' in sys.argv:
        root.after(500, button.invoke)
    root.mainloop()

if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if a != '--press']
    if args:
        out = args[1] if len(args) > 1 else find_data()
        if not out:
            sys.exit('The data folder was not found; give it after the Minecraft folder.')
        try:
            install(args[0], out)
        except (ValueError, OSError) as e:
            sys.exit(str(e))
        print('Done: ' + out)
    else:
        window()
