# field_driver.py LOG SECONDS OUT: crosses the minefield with the mod's keys, from the spoken lines alone, 0.3 s late. For tests, only while the game is in front.
import ctypes, os, re, sys, time
LOG, SECONDS, OUT = sys.argv[1], float(sys.argv[2]), open(sys.argv[3], "w", encoding="utf-8")
u, k = ctypes.windll.user32, ctypes.windll.kernel32
start = time.time(); pos = 0; lines = []; queue = []
LEFT, UP, RIGHT, DOWN, SHIFT, ENTER = 0x25, 0x26, 0x27, 0x28, 0x10, 0x0D
def note(*a): print(f"{time.time()-start:6.1f}", *a, file=OUT, flush=True)
def front():
    b, pid, size = ctypes.create_unicode_buffer(300), ctypes.c_ulong(), ctypes.c_ulong(300)
    u.GetWindowThreadProcessId(u.GetForegroundWindow(), ctypes.byref(pid)); h = k.OpenProcess(0x1000, False, pid.value)
    k.QueryFullProcessImageNameW(h, 0, b, ctypes.byref(size)); k.CloseHandle(h); return b.value.lower().endswith("throttle.exe")
def press(code, up): u.keybd_event(code, u.MapVirtualKeyW(code, 0), (1 if 0x21 <= code <= 0x2E else 0) | (2 if up else 0), 0)
def key(code, shift=False):
    if not front(): return
    if shift: press(SHIFT, False); wait(0.03)
    press(code, False); wait(0.06); press(code, True)
    if shift: press(SHIFT, True)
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
    while queue and queue[0][0] <= now: x = queue.pop(0)[1]; lines.append(x); note("heard:", x[:220])
    if now - start > SECONDS: note("time"); sys.exit()
def wait(s):
    e = time.time() + s
    while True:
        hear()
        if time.time() >= e: return
        time.sleep(.02)
def until(words, longest, since):
    e = time.time() + longest
    while True:
        for l in lines[since:]:
            if any(w in l for w in words): return l
        if time.time() > e: return None
        wait(.05)
def ask(code, words, longest=1.5, shift=False):
    n = len(lines); key(code, shift); return until(words, longest, n)
def choose(name, most=12):
    first = None
    for _ in range(most):
        l = ask(RIGHT, ["menu"])
        if l and name in l: return l
        if l and l == first and _ > 7: break
        first = first or l; wait(.1)
def use(name):  # a carried thing, with the field
    ask(ord("I"), ["menu"])
    if not choose(name): note("does not carry", name); key(0x1B); wait(.3); return False
    ask(DOWN, ["menu"]); wait(.1); ask(ENTER, ["menu"]); wait(.1)
    if not choose("Campo"): note("no field in the list"); return False
    key(ENTER); return True
def places(text):  # "2 à frente, 3 à esquerda; ..." -> [(right, ahead)]
    all = []
    for p in text.split(";"):
        x = y = 0
        for n, w in re.findall(r"(\d+) (à frente|atrás|à esquerda|à direita)", p):
            n = int(n); x += n * {"à direita": 1, "à esquerda": -1}.get(w, 0); y += n * {"à frente": 1, "atrás": -1}.get(w, 0)
        all.append((x, y))
    return all
marks, seen, at, bunnies = set(), set(), None, 0  # squares: (right of where he came to the field, rows into it; 0 is before it)
STEP = {LEFT: (-1, 0), RIGHT: (1, 0), UP: (0, 1), DOWN: (0, -1)}
def step(code):
    global at
    l = ask(code, ["À frente", "Ben fica", "Borda", "outro lado", "antes do campo", "Chão intacto.", "Pegadas.", "Cratera."], 6, True)
    if not l or "Ben fica" in l or "Borda" in l: note("no step:", l); return False
    at = (at[0] + STEP[code][0], at[1] + STEP[code][1]) if at else (0, 0)
    return True
def look():
    l = ask(ord("D"), ["rateras: ", "Nenhuma cratera"]) or ""
    x, y = at; seen.add(at)
    for word, dx, dy in (("À frente", 0, 1), ("Atrás", 0, -1), ("À esquerda", -1, 0), ("À direita", 1, 0), ("à frente e à esquerda", -1, 1), ("à frente e à direita", 1, 1)):
        if re.search(rf"\b{word}, (pegadas|cratera)", l): marks.add((x + dx, y + dy))
    for w in (r"Crateras: ([^.]*)", r"primeira fileira: ([^.]*)"):
        if m := re.search(w, l): marks.update((x + a, y + b) for a, b in places(m.group(1)))
def way(to):
    old, edge = {at: None}, [at]
    while edge:
        s = edge.pop(0)
        if s == to:
            path = []
            while old[s]: path.append(old[s][1]); s = old[s][0]
            return path[::-1]
        for c, (dx, dy) in STEP.items():
            n = (s[0] + dx, s[1] + dy)
            if n not in old and (n in marks or n[1] == 0 and abs(n[0]) < 12): old[n] = (s, c); edge.append(n)
def go(to):
    for c in way(to) or []:
        if not step(c): return False
    return at == to
def explore():
    look()
    while True:
        new = [m for m in marks - seen if way(m)]
        if not new: return
        best = max(new, key=lambda m: (m[1], -len(way(m))))
        if best[1] >= 12: go(best); return
        if not go(best): marks.discard(best); wait(.5)
        look()
while not os.path.exists(LOG) or os.path.getmtime(LOG) < start: time.sleep(.2)
until(["Campo minado. "], 2000, 0); wait(1)
n = len(lines); use("Caixa"); until(["saem da caixa"], 15, n)
end = time.time() + 14
while time.time() < end and bunnies < 6:
    n = len(lines)
    if not choose("Coelho", 6): break
    key(ord("P"))
    if until(["pegou"], 4, n): bunnies += 1
note("bunnies", bunnies); until(["nothing"], 12, len(lines)); step(UP); misses = 0
while True:
    explore(); note("at", at, "marks", sorted(marks, key=lambda m: -m[1])[:14])
    top = max([m for m in marks if way(m) is not None] or [(at[0], 0)], key=lambda m: m[1])
    go(top); note("top", top)
    if top[1] >= 12:
        n = len(lines); key(UP, True); note("CROSSED", until(["place"], 25, n)); wait(8); break
    n = len(lines)
    if not use("Coelho"):  # the field cannot be chosen while a bunny is on it
        misses += 1; key(0x1B); until(["Explosão"], 12, n); seen.clear()
        if misses > 4: note("no bunny left"); break
        continue
    misses = 0
    until(["Explosão"], 25, n); wait(.5); seen.clear()
