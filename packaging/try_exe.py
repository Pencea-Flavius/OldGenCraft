# CI, on Windows: get_minecraft_files.exe without Python or ffmpeg in reach, in folders with awkward names.
import json, os, shutil, struct, subprocess, sys, time, urllib.request
exe = os.path.abspath(sys.argv[1])
top = os.path.join(os.environ["RUNNER_TEMP"], "Jocurile lui \u0218tefan (1)")
roaming = os.path.join(top, "AppData", "Roaming")
jar = os.path.join(roaming, ".minecraft", "versions", "1.5.2", "1.5.2.jar")
os.makedirs(os.path.dirname(jar))
client = json.load(open("data/java/recipe.json"))["client"]
urllib.request.urlretrieve(client["url"], jar)       # stands in for an installed Minecraft
windows = os.environ["SystemRoot"]
env = dict(os.environ, APPDATA=roaming, USERPROFILE=top, PATH=windows + "\\System32;" + windows)
for k in [k for k in env if k.upper().startswith(("PYTHON", "PIP", "TCL", "TK"))]: del env[k]

def game(name):
    d = os.path.join(top, name)
    shutil.copytree("data", os.path.join(d, "data"))
    shutil.copy(exe, d)
    return d, os.path.join(d, os.path.basename(exe))

def check(d, magic):
    recipe = json.load(open(os.path.join(d, "data", "java", "recipe.json")))
    for f in [*recipe["files"], *recipe["atlas"]]:
        with open(os.path.join(d, "data", "images", f), "rb") as p: assert p.read(8) == b"\x89PNG\r\n\x1a\n", f
    for f, least in (("sounds.bin", 4e6), ("caves.bin", 5e5), ("music.bin", 8e7), ("music_nether.bin", 1.6e7), ("music_end.bin", 5e6), ("cds.bin", 3e7)):
        p = os.path.join(d, "data", "sound", f)
        assert os.path.getsize(p) > least, (f, os.path.getsize(p))
    assert open(os.path.join(d, "data", "sound", "sounds.bin"), "rb").read(4) == magic
    return sum(len(x) for _, _, x in os.walk(os.path.join(d, "data")))

def picture(name):
    subprocess.run(["powershell", "-NoProfile", "-Command", "Add-Type -A System.Windows.Forms,System.Drawing;"
        "$b=[Windows.Forms.SystemInformation]::VirtualScreen;$i=New-Object Drawing.Bitmap $b.Width,$b.Height;"
        "[Drawing.Graphics]::FromImage($i).CopyFromScreen(0,0,0,0,$i.Size);$i.Save('%s')" % os.path.abspath(name)], check=True)

# 1. the window: it finds Minecraft and the data folder by itself, and the button works
d, e = game("PSP")
t = time.time()
p = subprocess.Popen([e, "--press"], cwd=top, env=env)
time.sleep(15); picture("try-working.png")
last = os.path.join(d, "data", "images", "terrain.png")      # written last
while not os.path.exists(last):
    assert p.poll() is None, "the window closed"
    if time.time() - t > 420: picture("try-stuck.png"); p.kill(); sys.exit("nothing after 7 minutes")
    time.sleep(1)
time.sleep(5); picture("try-done.png")
assert p.poll() is None
subprocess.run(["taskkill", "/F", "/T", "/PID", str(p.pid)], check=True)
print("window: ok, %d files, %d s" % (check(d, b"MCSG"), time.time() - t), flush=True)
# 2. the GameCube: the .iso too
d, e = game("GameCube")
os.makedirs(os.path.join(d, "disc"))
for n in ("mcgc.dol", "apploader.bin"): open(os.path.join(d, "disc", n), "wb").write(b"x" * 4096)
t = time.time()
r = subprocess.run([e, os.path.join(roaming, ".minecraft"), "--console", "gc"], cwd=top, env=env, timeout=420)
assert r.returncode == 0, r.returncode
check(d, b"MCGA")
iso = open(os.path.join(d, "Minecraft-Old-Gen-Edition.iso"), "rb").read()
assert iso[:4] == b"GMCE" and struct.unpack_from(">I", iso, 0x1C)[0] == 0xC2339F3D and len(iso) > 1.4e8
print("GameCube: ok, %.0f MB disc, %d s" % (len(iso) / 2**20, time.time() - t), flush=True)
# 3. no Minecraft: it must refuse
r = subprocess.run([e, os.path.join(top, "PSP")], cwd=top, env=env, timeout=60)
assert r.returncode == 1, r.returncode
print("without Minecraft: refused")
