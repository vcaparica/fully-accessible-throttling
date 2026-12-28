# stadium_driver.py LOG SECONDS OUT: plays the stadium floor after the derby from the spoken lines alone, 0.3 s late. For tests, only while the game is in front.
import ctypes, os, sys, time
LOG, SECONDS, OUT = sys.argv[1], float(sys.argv[2]), open(sys.argv[3], "w", encoding="utf-8")
u, k = ctypes.windll.user32, ctypes.windll.kernel32
start = time.time(); pos = 0; lines = []; queue = []
def note(*a): print(f"{time.time()-start:6.1f}", *a, file=OUT, flush=True)
def front():
    b, pid, size = ctypes.create_unicode_buffer(300), ctypes.c_ulong(), ctypes.c_ulong(300)
    u.GetWindowThreadProcessId(u.GetForegroundWindow(), ctypes.byref(pid)); h = k.OpenProcess(0x1000, False, pid.value)
    k.QueryFullProcessImageNameW(h, 0, b, ctypes.byref(size)); k.CloseHandle(h); return b.value.lower().endswith("throttle.exe")
def key(code):
    if not front(): return
    ext = 1 if 0x21 <= code <= 0x2E else 0
    u.keybd_event(code, u.MapVirtualKeyW(code, 0), ext, 0); wait(0.06); u.keybd_event(code, u.MapVirtualKeyW(code, 0), ext | 2, 0)
def hear():
    global pos
    try:
        with open(LOG, encoding="utf-8", errors="replace") as f:
            f.seek(pos); t = f.read(); e = t.rfind("\n") + 1; pos += len(t[:e].encode("utf-8")); t = t[:e]
    except OSError: t = ""
    now = time.time()
    for l in t.split("\n"):
        w = l.split()
        if len(w) > 2 and w[1] == "say": queue.append((now + .3, " ".join(w[2:])))
    while queue and queue[0][0] <= now: x = queue.pop(0)[1]; lines.append(x); note("heard:", x[:110])
    if now - start > SECONDS: note("time"); sys.exit()
def wait(s):
    e = time.time() + s
    while True:
        hear()
        if time.time() >= e: return
        time.sleep(.02)
def until(words, longest, since=None):
    n = len(lines) if since is None else since; e = time.time() + longest
    while time.time() < e:
        for l in lines[n:]:
            if any(w in l for w in words): return l
        wait(.05)
def choose(name):
    for _ in range(9):
        n = len(lines); key(0x27); l = until(["menu"], 1.5, n)
        if l and name in l: return True
        wait(.2)
    note("not in the list:", name); return False
while not os.path.exists(LOG) or os.path.getmtime(LOG) < start: time.sleep(.2)
until(["place Arena do estádio"], 2000); wait(1)
choose("Muro"); key(ord("W")); 
until(["Olha que correria"], 90); wait(3)
while True:
    if not choose("Carro azul"): wait(2); continue
    n = len(lines) - 1
    if not any("bate nos" in x for x in lines[-6:]):
        note("W out of the wreck"); n = len(lines); key(ord("W"))
        if not until(["bate nos", "alcançou"], 14, n): continue
    note("W to the car"); n = len(lines); key(ord("W"))
    l = until(["pulou em cima"], 4, n)
    if not l: continue
    note("ON")
    if not choose("Bola de fogo"): continue
    n = len(lines); until(["se afasta"], 9, n); wait(float(sys.argv[4]) if len(sys.argv) > 4 else 0)
    note("W to the fireball"); n = len(lines); key(ord("W"))
    until(["pulou do carro"], 3, n); key(ord("W"))
    l = until(["alcançou", "dialogue"], 12, n); wait(2)
    if l and "dialogue" in l: note("WON"); wait(60)
