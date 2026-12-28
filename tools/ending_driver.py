# ending_driver.py LOG SECONDS OUT: plays the last chase with the mod's keys, from the spoken lines alone, 0.3 s late; with SLOW=1 in the environment
# each line is heard to its end (60 ms a letter) before a key is pressed. For tests, only while the game is in front.
import ctypes, os, re, sys, time
LOG, SECONDS, OUT = sys.argv[1], float(sys.argv[2]), open(sys.argv[3], "w", encoding="utf-8")
u, k = ctypes.windll.user32, ctypes.windll.kernel32
SLOW = os.environ.get("SLOW") == "1"; start = time.time(); pos = 0; lines = []; queue = []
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
# With ENGLISH=1 in the environment the game speaks English, and what is heard is put into the words used below.
ENGLISH = {"Beside the moving truck": "Ao lado do caminhão em movimento", "a fan is turning": "uma ventoinha gira", "Ripburger's cane comes out": "A bengala de Ripburger aparece", "Ripburger's cane": "Bengala de Ripburger", "My cane": "Minha bengala",
           "through with you": "acabado com você", "Fan": "Ventoinha", "Grill": "Grade", "Windshield": "Para-brisa", "Tire iron": "Chave de rodas", "Upper hose": "Mangueira de cima", "Behind the truck's cab": "Atrás da cabine do caminhão", "Inside the plane, beside the truck": "Dentro do avião, ao lado do caminhão",
           "Ladder": "Escada", "Cockpit of the plane": "Cabine de comando do avião", "Monitor of the plane": "Monitor do avião", "Monitor of the truck": "Monitor do caminhão", "At the edge of the abyss": "À beira do abismo", "Cab of the truck": "Cabine do caminhão",
           "First hold": "Primeiro apoio", "Inside the plane's fuselage": "Dentro da fuselagem do avião", "Bike": "Moto", "Life": "A vida"}
def portuguese(x):
    if os.environ.get("ENGLISH") == "1":
        for a, b in ENGLISH.items(): x = x.replace(a, b)
    return x
def hear():
    global pos
    try:
        with open(LOG, encoding="utf-8", errors="replace") as f:
            f.seek(pos); t = f.read(); e = t.rfind("\n") + 1; pos += len(t[:e].encode("utf-8")); t = t[:e]
    except OSError: t = ""
    now = time.time()
    for l in t.split("\n"):
        w = l.split()
        if len(w) > 2 and w[1] == "say": x = portuguese(" ".join(w[2:])); queue.append((now + (.2 if "bengala de Ripburger aparece" in x and not any("bengala" in l for l in lines) else .75 if "bengala de Ripburger aparece" in x else max(.6, .06 * len(x)) if SLOW else .3), x))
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
    n = len(lines); key(code, shift)
    if SLOW:  # wait to the end of what is being said, but not for a key that got no answer
        wait(.4); longest = max([1.0] + [t - time.time() + .5 for t, x in queue if any(w in x for w in words)])
    return until(words, longest, n)
def choose(name, most=12):
    first = None
    for _ in range(most):
        l = ask(RIGHT, ["menu"])
        if l and name in l: return l
        if l and l == first and _ > 7: break
        first = first or l; wait(.1)
def use(name, on):  # a carried thing, with something here
    ask(ord("I"), ["menu"])
    if not choose(name): note("does not carry", name); return False
    ask(DOWN, ["menu"]); wait(.1); ask(ENTER, ["menu"]); wait(.1)
    if not choose(on): note("not here:", on); return False
    key(ENTER); return True
def act(name, letter):
    if not choose(name): note("not here:", name); return False
    key(ord(letter)); return True
def lines_of(numbers):  # of a monitor, by the number keys
    for c in numbers: wait(.6); note("line", c, ask(ord(c), ["menu", "film"], 3))
done = 0  # lines already answered
if os.path.exists(LOG) and time.time() - os.path.getmtime(LOG) < 5: pos = os.path.getsize(LOG)  # joined under way
def heard(word):
    global done
    for i in range(done, len(lines)):
        if word in lines[i]: done = i + 1; return True
    return False
while not os.path.exists(LOG) or os.path.getmtime(LOG) < start: time.sleep(.2)
last = time.time()
while True:
    wait(.1)
    if heard("Ao lado do caminhão em movimento. "):
        act("Grade", "P"); until(["ventoinha gira"], 9, done); note("fan")
        for go in range(9):  # the first press is too early, on purpose
            wait(.5); n = len(lines); act("Para-brisa", "P")
            if not until(["bengala de Ripburger aparece"], 6, n): continue
            n = len(lines); wait(.15 if go else 0)
            if not go: note("early")
            key(ENTER)
            if until(["Minha bengala", "Ripburger."], 5, n): note("CANE"); break
        until(["acabado com você"], 8, 0); wait(5)
        use("Bengala", "Vent")
    elif heard("Atrás da cabine do caminhão. "):
        use("Chave de rodas", "Mangueira de cima")
    elif heard("Dentro do avião, ao lado do caminhão. "):
        for _ in range(5):
            n = len(lines); act("Escada", "P")
            if until(["Cabine de comando do avião. "], 9, n): break
    elif heard("Cabine de comando do avião. "):
        act("Monitor", "\r")
    elif heard("Monitor do avião. "):
        lines_of("2443")
    elif heard("À beira do abismo. 3") or heard("À beira do abismo. 7"):
        act("Cabine do caminhão", "W")
    elif heard("Cabine do caminhão. "):
        act("Monitor", "\r")
    elif heard("Monitor do caminhão. "):
        lines_of("24224")
    elif heard("À beira do abismo. 2") or heard("À beira do abismo. 6"):
        act("Primeiro apoio", "W")
    elif heard("Dentro da fuselagem do avião. "):
        act("Moto", "P")
    elif heard("A vida"):
        note("WON"); wait(3); break
