"""Separate copies of the game, so that several people or agents can build and test at the same time.
See PARALLEL_TESTING.md. NAME is any short name, e.g. one per person or task.

  python tools/parallel-test.py sync  NAME [--only PATH ...] [--skip PATH ...]
  python tools/parallel-test.py sync  NAME --all      also undoes changes that were made inside of the copy
  python tools/parallel-test.py build NAME
  python tools/parallel-test.py run   NAME LABEL SECONDS [K=V ...] -- game arguments
  python tools/parallel-test.py exec  NAME -- any command that starts the game
  python tools/parallel-test.py info  NAME

Edit in the repository, never in a copy. The copies are in MKT_ROOT, by default the folder mk-test
next to the repository. run and exec wait for one of MKT_GAMES (3) places, build for one of
MKT_BUILDS (2). Windows frees a place when its command ends, also after a crash.
"""
import concurrent.futures, filecmp, glob, json, msvcrt, os, re, shutil, subprocess, sys, time
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace("\\", "/")
def main_checkout():
    """In a git worktree, the build tools, libraries and test copies of the main checkout are used."""
    r = subprocess.run(["git", "-C", REPO, "rev-parse", "--path-format=absolute", "--git-common-dir"], capture_output=True, text=True)
    d = r.stdout.strip().replace("\\", "/")
    return d[:-5] if r.returncode == 0 and d.endswith("/.git") else REPO
MAIN = main_checkout()
src = lambda p: (MAIN if p.startswith("dependencies-") else REPO) + "/" + p
ROOT = os.environ.get("MKT_ROOT", os.path.dirname(MAIN) + "/mk-test").replace("\\", "/")
DIRS = ["src", "lib", "data", "stk-assets", "cmake", "tools", "windows", "dependencies-win-x86_64"]
FILES = ["CMakeLists.txt", "sources.cmake", "refresh-dev-build-names.py", "COPYING", "README.md", "CHANGELOG.md"]
GAMES, BUILDS = int(os.environ.get("MKT_GAMES", 3)), int(os.environ.get("MKT_BUILDS", 2))

def tool(pattern, name):
    """A tool that setup_cmake.ps1 has put into .build-tools, else the one in PATH."""
    found = sorted(glob.glob(f"{MAIN}/.build-tools/{pattern}")) or [shutil.which(name)]
    return found[-1].replace("\\", "/") if found[-1] else sys.exit(f"{name} not found, build the game in the repository first")

def tie_children():
    """Everything started from here ends with this script, however it is stopped."""
    import ctypes; from ctypes import wintypes as w
    class B(ctypes.Structure): _fields_ = [("a", ctypes.c_int64), ("b", ctypes.c_int64), ("flags", w.DWORD), ("c", ctypes.c_size_t), ("d", ctypes.c_size_t), ("e", w.DWORD), ("f", ctypes.c_size_t), ("g", w.DWORD), ("h", w.DWORD)]
    class X(ctypes.Structure): _fields_ = [("basic", B), ("io", ctypes.c_uint64 * 6), ("m", ctypes.c_size_t * 4)]
    k = ctypes.WinDLL("kernel32", use_last_error=True); k.CreateJobObjectW.restype = k.GetCurrentProcess.restype = w.HANDLE
    k.SetInformationJobObject.argtypes = [w.HANDLE, ctypes.c_int, ctypes.c_void_p, w.DWORD]; k.AssignProcessToJobObject.argtypes = [w.HANDLE, w.HANDLE]
    j = k.CreateJobObjectW(None, None); x = X(); x.basic.flags = 0x2000   # end all when the last handle closes
    if not (k.SetInformationJobObject(j, 9, ctypes.byref(x), ctypes.sizeof(x)) and k.AssignProcessToJobObject(j, k.GetCurrentProcess())):
        print("note: children are not tied to this script, error", ctypes.get_last_error())

def place(kind, n, limit=1500):
    os.makedirs(ROOT + "/places", exist_ok=True); t = time.time()
    while time.time() - t < limit:
        for i in range(n):
            f = open(f"{ROOT}/places/{kind}{i}", "a+"); f.seek(0)
            try: msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1); return f
            except OSError: f.close()
        time.sleep(0.5)
    sys.exit(f"no free {kind} place after {limit} s")

def alone():
    """All places, for measuring frame rates. Collects them for at most 2 minutes, then lets the others go on for a minute."""
    first = place("alone", 1); t = time.time()
    while time.time() - t < 3000:
        hold, t1 = [], time.time()
        todo = [("build", i) for i in range(BUILDS)] + [("game", i) for i in range(GAMES)]
        while todo and time.time() - t1 < 120:
            for p in list(todo):
                f = open(f"{ROOT}/places/{p[0]}{p[1]}", "a+"); f.seek(0)
                try: msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1); hold.append(f); todo.remove(p)
                except OSError: f.close()
            time.sleep(0.05)
        if not todo: return [first] + hold
        for f in hold: f.close()
        time.sleep(60)
    sys.exit("the other games never paused")

def sync(top, args):
    everything = "--all" in args; args = [a for a in args if a != "--all"]
    only, skip, cur = [], [], None
    for a in args:
        if a == "--only": cur = only
        elif a == "--skip": cur = skip
        else: cur.append(a.replace("\\", "/").strip("/"))
    under = lambda p, l: any(p == q or p.startswith(q + "/") for q in l)
    mf = top + "/.sync.json"; old = json.load(open(mf)) if os.path.exists(mf) else {}
    if only and not old: sys.exit("run a full sync first")
    now, bad = {}, []
    def walk(rel):
        for e in os.scandir(src(rel)):
            p = f"{rel}/{e.name}"
            try:
                if e.is_dir():
                    if e.name not in (".git", "__pycache__"): walk(p)
                else: s = e.stat(); now[p] = [s.st_size, s.st_mtime_ns]
            except OSError: bad.append(p)   # Unix links in lib that Windows cannot follow
    for d in DIRS: walk(d)
    for f in FILES:
        if os.path.exists(f"{REPO}/{f}"): s = os.stat(f"{REPO}/{f}"); now[f] = [s.st_size, s.st_mtime_ns]
    if everything:
        for d in ("src", "lib", "data"):   # files which exist only in the copy
            for at, _, files in os.walk(f"{top}/{d}"):
                for f in files:
                    p = os.path.relpath(f"{at}/{f}", top).replace("\\", "/")
                    if p not in now and not any(p.startswith(b) for b in bad): old.setdefault(p, None)
        def same(p):
            try: return filecmp.cmp(src(p), f"{top}/{p}", False)
            except OSError: return False
        with concurrent.futures.ThreadPoolExecutor(16) as pool:
            for p, equal in zip(now, pool.map(same, now)): old[p] = now[p] if equal else None
    want = lambda p: (not only or under(p, only)) and not under(p, skip)
    new, changed, gone = dict(old), [], []
    try:
        for p, s in now.items():
            if want(p) and old.get(p) != s:
                d = f"{top}/{p}"; os.makedirs(os.path.dirname(d), exist_ok=True)
                shutil.copyfile(src(p), d); new[p] = s; changed.append(p)  # new time, so ninja rebuilds
        for p in old:
            if p not in now and want(p):
                if os.path.exists(f"{top}/{p}"): os.remove(f"{top}/{p}")
                del new[p]; gone.append(p)
    finally:
        json.dump(new, open(mf, "w"))
    print(f"synced: {len(changed)} copied, {len(gone)} removed"); [print("  " + p) for p in (changed + gone)[:25]]
    if bad: print(f"unreadable, skipped: {len(bad)}, e.g. " + ", ".join(bad[:3]))
    stale = [p for p in now if not want(p) and new.get(p) != now[p]]
    if stale: print(f"left as they were: {len(stale)}, e.g. " + ", ".join(stale[:5]))

def build(top, name):
    LLVM = os.path.dirname(os.path.dirname(tool("llvm-mingw/*/bin/clang++.exe", "clang++")))
    CMAKE, NINJA = tool("cmake/*/bin/cmake.exe", "cmake"), tool("ninja/ninja.exe", "ninja")
    if not os.path.exists(MAIN + "/build-dev/CMakeCache.txt"): sys.exit("build the game in the repository (build-dev) first")
    b = top + "/build-dev"; os.makedirs(b + "/bin", exist_ok=True); os.makedirs(b + "/tmp", exist_ok=True)
    env = dict(os.environ); env["PATH"] = os.pathsep.join([LLVM + "/bin", LLVM + "/python/bin", top + "/dependencies-win-x86_64/bin", env["PATH"]])
    log = open(top + "/build.log", "w"); go = lambda *c: subprocess.call(c, cwd=top, env=env, stdout=log, stderr=subprocess.STDOUT, creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS)
    if not os.path.exists(b + "/CMakeCache.txt"):
        s = open(MAIN + "/build-dev/CMakeCache.txt", encoding="utf8").read()
        path = r"([/\\])".join(map(re.escape, MAIN.split("/")))
        s = re.sub("(?i)" + path + r"(?![/\\]\.build-tools)", lambda m: top.replace("/", m[1]), s)
        s = re.sub(r"(?<![/\\])\.build-tools(?=[/\\])", lambda m: MAIN + "/.build-tools", s)   # these stay shared, read only
        open(b + "/CMakeCache.txt", "w", encoding="utf8", newline="\n").write(s)
    icon = b + "/tmp/icon.rc"
    if not os.path.exists(icon): open(icon, "w").write('100 ICON "../tools/windows_installer/icon.ico"\n')
    running = lambda: f"MK-{name}.exe" in subprocess.run(["tasklist", "/FI", f"IMAGENAME eq MK-{name}.exe"], capture_output=True, text=True).stdout
    for i in range(300):   # Windows can't replace the files of a running game
        if not running(): break
        if i == 0: print("waiting until your running games have ended", flush=True)
        time.sleep(1)
    else: sys.exit("your games are still running, nothing was built")
    keep = place("build", BUILDS); t = time.time()
    r = go(CMAKE, "-G", "Ninja", "-S", top, "-B", b) or go(sys.executable, top + "/refresh-dev-build-names.py") or go(NINJA, "-C", b, "-j", "10", "supertuxkart")
    log.close(); print(f"build exit {r} after {time.time()-t:.0f} s, log {top}/build.log")
    if r:
        l = open(top + "/build.log", errors="replace").read().splitlines()
        e = [x for x in l if "error" in x.lower() or "undefined" in x]; print("\n".join((e or l)[-15:])); sys.exit(1)
    for f in glob.glob(top + "/dependencies-win-x86_64/bin/*.dll") + [f"{LLVM}/bin/{x}" for x in ("libc++.dll", "libunwind.dll", "libwinpthread-1.dll")]: shutil.copy2(f, b + "/bin")
    shutil.copy2(b + "/bin/MinkowskiKart.exe", exe(top, name))   # own name: never mistaken for another helper's game

exe = lambda top, name: f"{top}/build-dev/bin/MK-{name}.exe"
def genv(top):
    e = dict(os.environ); e["SUPERTUXKART_DATADIR"] = top; e["SUPERTUXKART_ASSETS_DIR"] = top + "/stk-assets/"; e["MKT_COPY"] = top; return e

def run(top, name, a):
    i = a.index("--"); label, secs = a[0], float(a[1]); e = genv(top); e["SUPERTUXKART_SAVEDIR"] = f"{top}/saves/{label}"
    e.update(x.split("=", 1) for x in a[2:i]); os.makedirs(e["SUPERTUXKART_SAVEDIR"], exist_ok=True); os.makedirs(top + "/logs", exist_ok=True)
    g = a[i + 1:]; g += [x for x in ("--no-sound", "--windowed") if x not in g]
    # Without a connected screen nothing limits the frame rate. MKT_FPS=120 is the game's own default.
    cfg = f"{top}/saves/{label}/config-0.10/config.xml"
    if os.path.exists(cfg):
        c = open(cfg, encoding="utf8").read()
        open(cfg, "w", encoding="utf8").write(re.sub(r'(\smax_fps=")\d+"', r'\g<1>' + e.get("MKT_FPS", "60") + '"', c))
    keep = alone() if e.get("MKT_ALONE") else place("game", GAMES); log = f"{top}/logs/{label}.log"; t = time.time()
    p = subprocess.Popen([exe(top, name)] + g, cwd=top, env=e, stdout=open(log, "w"), stderr=subprocess.STDOUT)
    try: r = f"ended by itself with {p.wait(secs)}"
    except subprocess.TimeoutExpired: r = "closed after the set time"
    finally:
        if p.poll() is None: p.kill(); p.wait()
    n = open(log, errors="replace").read().count("crashed!")
    q = subprocess.run(["query", "session"], capture_output=True, text=True, errors="replace").stdout
    remote = "remote-connected" if re.search(r"rdp-tcp#\S*\s+\S+\s+\d+\s+Active", q, re.I) else "remote-DISCONNECTED"
    others = subprocess.run(["tasklist"], capture_output=True, text=True, errors="replace").stdout.lower()
    with open(ROOT + "/runs.txt", "a") as h: h.write(f"{time.strftime('%H:%M:%S')} {name} {label} crashes={n} {remote} other_games={others.count('mk-') + others.count('minkowskikart')} fps={e.get('MKT_FPS', '60')}\n")
    print(f"{label}: {r}, {time.time()-t:.0f} s, crashes={n}, log {log}, files in {e['SUPERTUXKART_SAVEDIR']}")

if __name__ == "__main__":
    if len(sys.argv) < 3: sys.exit(__doc__)
    cmd, name, a = sys.argv[1], sys.argv[2], sys.argv[3:]
    if not name.replace("-", "").isalnum(): sys.exit("bad name")
    tie_children()
    top = f"{ROOT}/{name}"; os.makedirs(top, exist_ok=True)
    if cmd in ("sync", "build"):
        own = open(top + "/.busy", "a+"); own.seek(0)
        try: msvcrt.locking(own.fileno(), msvcrt.LK_NBLCK, 1)
        except OSError: sys.exit(f"{name} is already syncing or building")
    if cmd == "sync": sync(top, a)
    elif cmd == "build": build(top, name)
    elif cmd == "run": run(top, name, a)
    elif cmd == "exec":
        keep = place("game", GAMES); e = genv(top); e["MKT_EXE"] = exe(top, name); sys.exit(subprocess.call(a[a.index("--") + 1:], env=e))
    elif cmd == "info": print("exe  ", exe(top, name), os.path.exists(exe(top, name))); print("data ", top)
    else: sys.exit(__doc__)
