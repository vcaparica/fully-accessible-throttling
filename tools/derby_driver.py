"""Plays the derby knowing only what a player hears: the lines the mod says and how its two sounds are, 0.3 s late.

derby_driver.py LOG SECONDS OUT [push|corner]     LOG is the test game's A11y/a11y.log, written by a build with the probe; push: the orange car
is stalled already; corner: and in the corner by the right ramp.

Side is heard in steps of 15 degrees, distance in steps of one car. The heading is counted in taps of 10 degrees, and
set right by the direction the mod says after each turn. Crashes do not turn the car, only the player does.
Keys go out only while the game is in front.
"""
import ctypes, math, os, sys, time

LOG, SECONDS, OUT = sys.argv[1], float(sys.argv[2]), open(sys.argv[3], "w", encoding="utf-8")
LATE, LISTEN, STEP, CAR = 0.3, 0.9, 0.108, 62
u, k = ctypes.windll.user32, ctypes.windll.kernel32
KEYS = {"left": 0x25, "up": 0x26, "right": 0x27, "down": 0x28}
FACING = ['para a direita', 'para a direita, um pouco para cima', 'para cima e para a direita', 'para cima, um pouco à direita', 'para cima', 'para cima, um pouco à esquerda', 'para cima e para a esquerda', 'para a esquerda, um pouco para cima', 'para a esquerda', 'para a esquerda, um pouco para baixo', 'para baixo e para a esquerda', 'para baixo, um pouco à esquerda', 'para baixo', 'para baixo, um pouco à direita', 'para baixo e para a direita', 'para a direita, um pouco para baixo']
LEFT_RAMP, RIGHT_RAMP = (259, 239), (926, 306)
start = time.time()


class Over(Exception): pass
class Retry(Exception): pass


def note(*a):
    print(f"{time.time() - start:6.1f}", *a, file=OUT, flush=True)


def in_front():
    b, pid, size = ctypes.create_unicode_buffer(300), ctypes.c_ulong(), ctypes.c_ulong(300)
    u.GetWindowThreadProcessId(u.GetForegroundWindow(), ctypes.byref(pid))
    h = k.OpenProcess(0x1000, False, pid.value)
    k.QueryFullProcessImageNameW(h, 0, b, ctypes.byref(size))
    k.CloseHandle(h)
    return b.value.lower().endswith("throttle.exe")


held = set()
def press(code, down):
    if down and not in_front(): return
    u.keybd_event(code, u.MapVirtualKeyW(code, 0), (1 if 0x21 <= code <= 0x2E else 0) | (0 if down else 2), 0)
    (held.add if down else held.discard)(code)


def release():
    for code in list(held): press(code, False)


class Ear:
    """What has been heard so far."""
    def __init__(self):
        self.pos, self.queue, self.lines = 0, [], []
        self.wood = self.metal = None
        self.double = [False, False]
        self.last = [None, None]  # as before the arena went silent
        self.told = 0  # lines already dealt with

    def hear(self):
        try:
            with open(LOG, encoding="utf-8", errors="replace") as f:
                f.seek(self.pos); text = f.read(); end = text.rfind("\n") + 1
                self.pos += len(text[:end].encode("utf-8")); text = text[:end]
        except OSError: text = ""
        now = time.time()
        for line in text.split("\n"):
            w = line.split()
            if len(w) > 2 and w[1] == "pulses":
                self.queue.append((now + LATE, "pulses", " ".join(w[2:])))
            elif len(w) > 2 and w[1] == "say":
                self.queue.append((now + LATE, "say", " ".join(w[2:]).replace("at once ", "")))
        while self.queue and self.queue[0][0] <= now:
            _, kind, what = self.queue.pop(0)
            if kind == "say":
                self.lines.append(what); note("heard:", what)
            else:
                self.wood, self.metal = (self.place(p) for p in what.split(" / "))
                self.wood_left = float(what.split()[0]) > float(what.split()[1]) if what[0].isdigit() else False
                self.wood_low = " 0.7 " in what.split(" / ")[0]
                self.metal_low = " 0.7 " in what.split(" / ")[1]
                self.double = [p.endswith(" 1") for p in what.split(" / ")]
                if self.wood and self.metal: self.last = [self.wood, self.metal]
        if time.time() - start > SECONDS: raise Over("time")

    @staticmethod
    def place(p):
        if p == "none": return None
        left, right, pitch, gap, twice = map(float, p.split())
        if twice: angle = 0
        else:
            louder = max(left, right)
            side = 1 - min(left, right) / louder
            angle = round(math.degrees(math.asin(min(side, 1))) / 15) * 15
            if pitch < 1: angle = 180 - angle
            if left > right: angle = -angle
        far = 60 + 640 * (gap - 150) / 550
        return angle, round(far / CAR) * CAR


ear = Ear()


def wait(seconds):
    end = time.time() + seconds
    while True:
        ear.hear()
        while ear.told < len(ear.lines):
            line = ear.lines[ear.told]; ear.told += 1
            hero.told_direction(line)
            if "voltou a andar" in line and hero.pushing: raise Retry("the orange car moves again")
        if time.time() >= end: return
        time.sleep(0.015)


def heard(words, since): return next((l for l in ear.lines[since:] if words in l), None)


class Hero:
    heading, sure, pushing, told = 40, False, False, 0
    cornered = "corner" in sys.argv  # for trying the end alone

    def tap(self, side, times=1):
        for _ in range(times):
            wait_control()
            press(KEYS[side], True); wait(0.06); press(KEYS[side], False); wait(0.17)  # quicker taps are lost
        self.heading = (self.heading + (10 if side == "left" else -10) * times) % 360

    def told_direction(self, line):
        """The mod says the direction after each turn: one of sixteen, "bem" when exactly along a wall."""
        words = line.split(" ", 1)[-1].rstrip(".")
        if " Virado " in words: words = words.split(" Virado ")[1].split(".")[0]
        words = words.lower().removeprefix("bem ")
        if words not in FACING: return
        i = FACING.index(words)
        self.told = time.time()
        among = [i // 4 * 90 + off for off in ([0], [10, 20], [30, 40, 50, 60], [70, 80])[i % 4]]
        self.heading = min(among, key=lambda h: abs((h - self.heading + 180) % 360 - 180)) % 360

    def turn(self, to):
        for _ in range(3):
            steps = round(((to - self.heading + 180) % 360 - 180) / 10)
            if not steps: return
            side = "left" if steps > 0 else "right"
            if abs(steps) > 3:  # one step at once; held for 0.3 s, it goes on about 9 times a second
                wait_control()
                press(KEYS[side], True); wait(0.3 + (abs(steps) - 1.5) * STEP); press(KEYS[side], False)
                self.heading = (self.heading + steps * 10) % 360
            else: self.tap(side, abs(steps))
            wait(0.7)

    def ask(self, key):
        for _ in range(4):
            n = len(ear.lines)
            press(ord(key), True); wait(0.05); press(ord(key), False)
            end = time.time() + 2
            while time.time() < end:
                wait(0.05)
                for l in ear.lines[n:]:
                    if l.startswith("menu "): wait(LISTEN); return l[5:]
            wait_control()
        raise Retry("no answer")

    def face(self, to):
        """Exact heading: when unsure, tap until it is said to be exactly along a wall."""
        to %= 360
        for _ in range(12):
            if self.sure: break
            n = len(ear.lines)
            self.tap("right"); wait(0.7)
            self.sure = heard(" Bem para ", n) is not None
        for _ in range(4):
            began, was = time.time(), self.heading
            self.turn(to)
            if was != to % 360 and self.told < began: self.ask("D")  # the words were lost among others
            if self.heading == to % 360: break

    def me(self):
        """Where Ben is, from the ramp's sound."""
        a, d = ear.last[1]
        t = math.radians(self.heading - a)
        return min(max(ramp[0] - d * math.cos(t), 32), 928), min(max(ramp[1] + d * math.sin(t), 32), 376)

    def orange(self):
        a, d = ear.last[0]
        t = math.radians(self.heading - a)
        x, y = self.me()
        return x + d * math.cos(t), y - d * math.sin(t)

    def drive(self, seconds, key="up"):
        press(KEYS[key], True)
        try: wait(seconds)
        finally: press(KEYS[key], False)

    def run(self, words, longest):
        """Drives on until these words are heard."""
        n, end = len(ear.lines), time.time() + longest
        while time.time() < end and not heard(words, n):
            wait_control(); press(KEYS["up"], True); wait(0.05)
        press(KEYS["up"], False); wait(0.4)
        return heard(words, n)

    def go(self, x, y, near=45, tries=25, until=None):
        since = len(ear.lines)
        stuck = 0
        for _ in range(tries):
            wait_control(); wait(LATE)
            a, b = self.me()
            d = math.hypot(x - a, y - b)
            if d <= near or (until and heard(until, since)): return
            to = round(math.degrees(math.atan2(b - y, x - a)) / 10) * 10 % 360
            note("go to", round(x), round(y), "from", round(a), round(b), "heading", to, "hears", ear.metal)
            self.face(to)
            n = len(ear.lines)
            self.drive(max(0.15, min(d, 250) / 120 - 0.45)); wait(0.8)
            if (a, b) == self.me() or heard("Não sai do lugar", n):  # nothing has changed to the ear
                stuck += 1
                note("stuck"); self.drive(0.7, "down"); wait(0.6)
                if stuck > 1: self.turn((self.heading + (90 if stuck % 2 else 270)) % 360); self.drive(0.7); wait(0.6)
        raise Retry(f"cannot get to {x},{y}")


ramp = LEFT_RAMP
hero = Hero()


begun = False


def wait_control():
    global begun  # before the first time, the presentation may still be on
    end = time.time() + (40 if begun else 150)
    while not (ear.wood and ear.metal):
        if time.time() > end or (begun and heard("say dialogue", len(ear.lines))): raise Over("the arena is gone")
        release(); wait(0.1)
    begun = True


def follow(which):
    global ramp
    hero.ask("2" if which is LEFT_RAMP else "3")
    ramp = which
    wait(LATE + 0.1)


def around(x, y, near=70):
    """The way there, without crossing a ramp."""
    a, b = hero.me()
    if (a - 320) * (x - 320) < 0:
        low = 345 if b > 160 or y > 160 else 100
        if abs(b - low) > 60: hero.go(max(a, 460) if a > 320 else min(a, 180), low, 75)
        hero.go(460 if x > 320 else 180, low, 90)
    hero.go(x, y, near)


def jump_left():
    follow(LEFT_RAMP)
    # The green car leaves alone whoever keeps to the left wall. Up along it, the ramp's sound gets lower when it is passed.
    a, b = hero.me()
    if a > 90:
        high = b < 215
        hero.face(90 if high else 270); hero.run("Borda de cima" if high else "Borda de baixo", 4)
        hero.face(180)
        for _ in range(4):
            if hero.run("à esquerda.", 9) and heard("Canto", len(ear.lines) - 3) or heard("Borda esquerda", len(ear.lines) - 3) or hero.run("Canto", 5): break
            hero.drive(0.5, "down"); wait(0.8); hero.face(90 if high else 270); hero.drive(0.2); wait(0.4); hero.face(180)
        else: raise Retry("cannot reach the left wall")
        hero.drive(0.1, "down"); wait(0.5)
    step, before = 0.3, None
    for _ in range(60):
        hero.face(90)
        wait_control(); wait(LATE)
        if hero.me()[0] > 160: raise Retry("pushed away from the wall")
        low = ear.metal_low  # the ramp is behind: Ben is too high up
        note("wall", ear.last[1], "low" if low else "high", step)
        flipped = before is not None and low != before
        if flipped and step < 0.1:  # one tap from level
            hero.face(0); wait(LATE)
            note("level", ear.last[1], "double" if ear.double[1] else "single")
            if ear.double[1]: break
            hero.face(90)
        if flipped: step = 0.15 if step > 0.2 else 0.06
        hero.drive(step, "down" if low else "up"); wait(0.6 if step > 0.1 else 0.45)
        before = low
    else: raise Retry("not level with the ramp")
    for _ in range(4):  # the green car guards the way: back a little, and at it again
        n = len(ear.lines)
        note("up the left ramp", ear.last, hero.heading)
        press(KEYS["up"], True)
        end = time.time() + 3.5
        while time.time() < end and not heard("Na rampa da esquerda", n) and not heard("carro verde", n): wait(0.03)
        if heard("Na rampa da esquerda", n) and hero.heading: hero.tap("right" if hero.heading < 90 else "left", 1)
        end = time.time() + 5
        while time.time() < end and heard("Na rampa da esquerda", n) and not heard("No ar!", n) and not heard("Saiu da rampa", n): wait(0.03)
        press(KEYS["up"], False)
        wait(0.8)
        if heard("Na rampa da esquerda", n) or not heard("carro verde", n) or not ear.double[1]: break
        note("the green car is in the way")
        hero.drive(0.4, "down"); wait(0.8)
        if not ear.double[1]: break
    if not heard("Caiu em cima do carro laranja", n): raise Retry("missed the orange car")
    wait_control()


def beside():
    """Where Ben is from the orange car, by its sound."""
    a, d = ear.last[0]
    t = math.radians(hero.heading - a)
    return -d * math.cos(t), d * math.sin(t)


def gap():
    """Key 1: how far the stalled orange car is from the way up the ramp, in steps of half a car: right, down."""
    line = hero.ask("1")
    if "Parado" not in line: raise Retry("the orange car moves")
    if "Está bem na subida" in line: return 0, 0
    if "Dele até" not in line: return None
    x = y = 0
    for part in line.split("direita: " if "rampa da direita: " in line else "esquerda: ")[-1].rstrip(".").split(", "):
        cars = 0.5 if part.startswith("meio") else int(part.split()[0]) + (0.5 if "e meio" in part else 0)
        if "direita" in part: x = cars * CAR
        elif "esquerda" in part: x = -cars * CAR
        elif "baixo" in part: y = cars * CAR
        else: y = -cars * CAR
    note("gap", x, y)
    return x, y


def along_across(heading):
    x, y = beside()
    t = math.radians(heading)
    ux, uy = math.cos(t), -math.sin(t)
    return x * ux + y * uy, x * uy - y * ux  # the second is more to the left of that heading


def step(pixels):
    """That far ahead, or back; how far a press of the key goes was learned by ear."""
    n = len(ear.lines)
    hero.drive(max(0.06, min(abs(pixels), 260) / 130 - 0.3), "up" if pixels > 0 else "down"); wait(0.7 if abs(pixels) > 40 else 0.45)
    return not heard("Não sai do lugar", n)


def get_behind(heading, side):
    """Behind the orange car, as seen from someone who drives that way. side: 1 goes around by the left."""
    was = None
    for _ in range(10):
        wait_control(); wait(LATE)
        along, across = along_across(heading)
        blocked, was = was == (along, across), (along, across)
        note("behind?", heading, "along", round(along), "across", round(across))
        if along < -85 or along < -50 and abs(across) < 35: return
        if blocked and 40 < abs(across) < 95 and abs(along) < 95:  # wedged between it and the wall: straight back
            hero.face(heading); step(-(along + 130))
        elif abs(across) < 95:
            if abs(across) > 40: side = 1 if across > 0 else -1
            hero.face(heading + 90 * side)
            if not step(130 - abs(across)): side = -side
        else:
            hero.face(heading)
            if not step(-(along + 130)) or blocked:
                if along < -50: return  # something is behind, but there is room enough
                hero.face(heading + 90 * (1 if across > 0 else -1)); step(70)
    raise Retry("cannot get behind the orange car")


def level(heading):
    """In line with it: across its way, its sound gets lower when it is passed."""
    along, across = along_across(heading)
    hero.face(heading + (90 if across < 0 else 270)); wait(LATE)
    n = len(ear.lines)
    size, before = max(abs(across), 25), None
    for _ in range(16):
        wait_control(); wait(LATE)
        low = ear.wood_low
        if before is not None and low != before:
            if size <= 8: break
            size = 25 if size > 25 else 8
        if not step(-size if low else size): return False
        before = low
        if heading == 90 and heard("Canto de baixo, à direita", n): break  # the corner is the lane of the ramp
        if heard("Borda", n) and size > 8: step(-8); break  # a car at the wall is level with one at the wall
    hero.face(heading); wait(LATE)
    note("level", heading, ear.last[0], ear.double[0])
    return ear.double[0] or heading == 90 and abs(ear.last[0][0]) < 60 or heading == 30 and abs(ear.last[0][0]) <= 30


def shove(heading, side, done, tries=14):
    """Pushes the orange car that way until done, which is told how far it is from the ramp."""
    hero.pushing = True
    n = len(ear.lines)
    for _ in range(tries):
        wait_control(); wait(LATE)
        if done(n): return
        again = hero.heading == heading and (ear.double[0] or heading == 90 and abs(ear.last[0][0]) < 60)
        if again: step(-110); wait(LATE)  # back, and once more
        if not again or not (ear.double[0] or heading == 90):
            try: get_behind(heading, side)
            except Retry as r: note("once more:", r); continue
            if not level(heading): continue
        k, lost = len(ear.lines), 0
        press(KEYS["up"], True); end = time.time() + 3
        while time.time() < end and (lost < 6 or heading == 90) and not heard("em parte na rampa da direita", k) and not heard("passou por cima", k) and not heard("Não sai do lugar", k):
            wait(0.05); lost = 0 if ear.double[0] else lost + 1
        press(KEYS["up"], False); wait(0.6)
    raise Retry("cannot push it")


def off_the_wall():
    """The orange car stands at the upper wall, with no room behind it: pushed along the wall, but slantwise."""
    for _ in range(10):
        wait_control(); wait(LATE)
        try: get_behind(0, -1)
        except Retry as r: note("once more:", r); continue
        hero.face(90)
        k, end = len(ear.lines), time.time() + 3
        press(KEYS["up"], True)  # up to the wall, as the orange car is
        while time.time() < end and not heard("Não sai do lugar", k): wait(0.05)
        press(KEYS["up"], False); wait(0.4)
        hero.face(0)
        k, end = len(ear.lines), time.time() + 1.2
        press(KEYS["up"], True)
        while time.time() < end and not heard("carro laranja", k): wait(0.03)
        press(KEYS["up"], False); wait(0.5)
        hero.face(330); wait(LATE)
        k = len(ear.lines)
        press(KEYS["up"], True); end = time.time() + 1.6
        while time.time() < end and not heard("Não sai do lugar", k): wait(0.05)
        press(KEYS["up"], False); wait(0.6)
        far = gap()
        note("OFF THE WALL?", far)
        if not far or far[1] < 3.5 * CAR: return


def play():
    wait_control()
    hero.sure = False
    if "Parado" in hero.ask("1"): note("still stalled")
    else:
        jump_left()
        note("STALLED")
    push_it()


def push_it():
    follow(RIGHT_RAMP)
    hero.face(270)
    on_ramp = lambda n: heard("em parte na rampa da direita", n)
    if not hero.cornered:
        far = gap()
        if far and far[1] >= 4 * CAR: off_the_wall()
        shove(270, 1, lambda n: on_ramp(n) or (gap() or (0, 0))[1] <= -CAR)
    note("DOWN")
    def in_corner(n):
        far = gap()
        return on_ramp(n) or not far or far[0] <= CAR / 2
    if not hero.cornered: shove(0, 1, in_corner, 25)
    note("IN THE CORNER")
    shove(30, 1, lambda n: on_ramp(n) or (gap() or (0, 0))[1] >= 0, 25)  # a car goes the way that the one that hits it was going: slantwise from the lower wall, up the ramp
    note("BELOW THE RAMP")
    shove(90, 1, lambda n: heard("passou por cima da rampa da direita", n))
    note("OVER")
    hero.pushing = False
    hero.drive(0.6, "down"); wait(0.8)
    hero.face(90)
    hero.drive(3); wait(2)


try:
    while not os.path.exists(LOG) or os.path.getmtime(LOG) < start:
        if time.time() - start > 30: raise Over("no game")
        time.sleep(0.2)
    first = True
    while True:
        try:
            hero.pushing = False
            push_it() if len(sys.argv) > 4 and first else play()
            first = False
        except Retry as r:
            first = hero.cornered = False; note("AGAIN:", r); release(); hero.sure = False; hero.pushing = False
except Over as o: note("end:", o)
finally: release()
