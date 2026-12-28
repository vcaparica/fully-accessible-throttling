"""Plays the game through the mod: hears only what the mod says (the lines of its log) and presses only the player's keys.
play_through.py LOG [--from LINE] STEPS-FILE    or    play_through.py LOG -c "step; step"
Steps, one a line ("#" starts a comment, "== name" a chapter):
  NAME LETTER            chooses the thing whose words hold NAME, then presses LETTER (E P K T W, or ENTER)
  use THING > NAME       a carried thing, on something here (or on another carried thing)
  say WORDS              chooses what Ben says
  talk [WORDS]           says everything there is to say, WORDS and the last line last
  hear WORDS [| seconds] waits for the words; without any, until somebody speaks
  next WORDS [| seconds] waits until the words are said anew
  arrive [WORDS]         waits until another place has been told
  quiet SECONDS          waits until nothing has been said for so long
  menu WORDS             chooses a line of a menu
  key KEY [times]        presses a key; key KEY:ms holds it
  list, carried          lists what is here, what Ben carries
  fight WORDS [| secs [| OPPONENT=WEAPON, ...]]
                         fights by the sounds of the road until the words are said
  free [seconds]         waits until Ben can be moved again
A step that cannot be done ends the run with the line's number: something has no name, or was not said."""
import ctypes, os, re, sys, time

u, k = ctypes.windll.user32, ctypes.windll.kernel32
KEYS = dict(LEFT=0x25, UP=0x26, RIGHT=0x27, DOWN=0x28, ENTER=0x0D, ESC=0x1B, TAB=9, BACK=8, SPACE=0x20, PERIOD=0xBE, SHIFT=0x10, F1=0x70, F2=0x71, F3=0x72, F4=0x73)


RIDERS = "Rottwheeler", "Vulture", "Cavefish"


class Failed(Exception):
    pass


def front():
    name, pid, size = ctypes.create_unicode_buffer(300), ctypes.c_ulong(), ctypes.c_ulong(300)
    u.GetWindowThreadProcessId(u.GetForegroundWindow(), ctypes.byref(pid))
    h = k.OpenProcess(0x1000, False, pid.value)
    k.QueryFullProcessImageNameW(h, 0, name, ctypes.byref(size))
    k.CloseHandle(h)
    return name.value.lower().endswith("throttle.exe")


class Player:
    def __init__(self, log, out=print):
        self.log, self.out, self.lines, self.mark = log, out, [], log + ".pos"
        self.pos = int(open(self.mark).read()) if os.path.exists(self.mark) and os.path.getmtime(self.mark) > os.path.getctime(log) else 0
        self.pos = min(self.pos, os.path.getsize(log))
        self.start = self.last = time.time()
        self.road, self.said = (0, 0, False, False, 0), set()

    def hear(self):
        with open(self.log, "rb") as f:
            f.seek(self.pos)
            new = f.read()
        new = new[:new.rfind(b"\n") + 1]
        self.pos += len(new)
        for l in new.decode("utf-8", "replace").split("\n"):
            w = l.split(" ", 3)
            if len(w) == 4 and w[1] == "say":
                self.lines.append((w[2], w[3].strip()))
                self.last = time.time()
                self.out(f"  {w[0][:10]} {w[2]}: {w[3].strip()}")
            elif len(w) == 4 and w[1] == "cue":  # the sounds of the road: left edge, right edge, reach
                right, reach, fight = w[3].split()
                self.road = float(w[2]), float(right), reach == "true", fight == "1", time.time()
        open(self.mark, "w").write(str(self.pos))

    def quiet(self, seconds, most=300):
        end = time.time() + most
        self.last = max(self.last, time.time())
        while time.time() - self.last < seconds and time.time() < end:
            self.wait(.1)

    def wait(self, seconds):
        end = time.time() + seconds
        while True:
            self.hear()
            if time.time() >= end:
                return
            time.sleep(.03)

    def press(self, name, times=1):
        name, _, ms = name.partition(":")
        code = KEYS.get(name.upper()) or ord(name.upper())
        for _ in range(int(times)):
            if not front():
                raise Failed("the game is not in front")
            for up in (0, 1):
                u.keybd_event(code, u.MapVirtualKeyW(code, 0), (1 if 0x21 <= code <= 0x2E else 0) | 2 * up, 0)
                self.wait(int(ms or 70) / 1000 if not up else .06)

    def until(self, words, seconds, since, kinds=None):
        end = time.time() + seconds
        while True:
            self.hear()
            for kind, l in self.lines[since:]:
                if (not kinds or kind in kinds) and words.lower() in l.lower():
                    return l
            if time.time() > end:
                return None
            time.sleep(.03)

    def ask(self, key, seconds=1.0, kinds=("menu",)):
        n = len(self.lines)
        self.press(key)
        return self.until("", seconds, n, kinds)

    def free(self, seconds=240):
        end = time.time() + seconds
        while time.time() < end:
            if self.ask("RIGHT", .5) or self.ask("DOWN", .5) or self.ask("UP", .5):  # Right does nothing in a conversation
                return
            self.wait(.8)
        raise Failed("Ben cannot be moved")

    def choose(self, name, most=30, key="RIGHT"):
        first, same = None, 0
        for _ in range(most):
            l = self.ask(key)
            if not l:
                self.wait(.5)
                continue
            if name.lower() in l.lower():
                return l
            same += l == first
            first = first or l
            if same > 1:
                break
        raise Failed(f"nothing here is called {name}")

    def down(self, name, on):
        code = KEYS[name]
        u.keybd_event(code, u.MapVirtualKeyW(code, 0), (1 if 0x21 <= code <= 0x2E else 0) | 2 * (not on), 0)

    def fight(self, words, seconds, weapons=""):
        """By the sounds: strikes while the opponent is within reach, goes right to him otherwise, and away from an edge."""
        n, end = len(self.lines), time.time() + seconds
        fish, up, there = False, False, 0  # a Cavefish can only be hit while he looks up; until then it is best to stay away
        weapons = dict(w.strip().lower().split("=") for w in weapons.split(",") if w.strip())
        while time.time() < end:
            for kind, l in self.lines[n:]:
                n += 1
                if kind in ("event", "warning") and l.split(".")[0].split()[-1] in RIDERS:
                    fish = "Cavefish" in l
                    there = time.time() + 4.8  # until then he only rides up
                if "Olhou" in l or "Looks" in l:
                    up = "cima" in l or "up" in l
                if words.lower() in l.lower():
                    return
                if "Óleo" in l or "Oil" in l:  # swerves away from it
                    self.press("LEFT:600")
                wanted = weapons.get(l.split("at once ")[-1].split(".")[0].strip().lower())
                for _ in range(9 if wanted else 0):
                    if wanted in (self.ask("TAB", .5, ("event", "menu")) or "").lower():
                        break
                n = len(self.lines) if wanted else n
            left, right, reach, fighting, _ = self.road
            if left or right:
                self.press("RIGHT:120" if left else "LEFT:120")
            elif fish and (not up or time.time() < there):
                pass
            elif fish and fighting:  # one press carries Ben far to the right: he strikes on the way
                self.press("RIGHT:110")
                self.wait(.12)
                self.press("ENTER:120")
                self.wait(.3)
                up = False
            elif reach:
                self.press("ENTER:120")
            elif fighting:
                self.press("RIGHT:90")
            self.wait(.05)
        raise Failed("the fight does not end")

    def step(self, s):
        a, _, rest = s.partition(" ")
        if a == "key":
            self.press(*rest.split())
        elif a == "hear":
            words, _, seconds = rest.partition("|")
            if not self.until(words.strip(), float(seconds or 60), self.since, None if words.strip() else ("dialogue",)):
                raise Failed("not heard: " + words)
        elif a == "next":
            words, _, seconds = rest.partition("|")
            self.hear()
            if not self.until(words.strip(), float(seconds or 60), len(self.lines)):
                raise Failed("not heard anew: " + words)
        elif a == "arrive":
            if not self.until(rest, 40, self.since, ("place",)):
                raise Failed("did not arrive")
        elif a == "fight":
            words, seconds, weapons = (rest.split("|") + ["", ""])[:3]
            self.fight(words.strip(), float(seconds.strip() or 90), weapons)
        elif a == "quiet":
            while time.time() - self.last < float(rest):
                self.wait(.1)
        elif a == "wait":
            self.wait(float(rest))
        elif a == "free":
            self.free(float(rest or 240))
        elif a in ("list", "carried"):
            self.free()
            opened = a == "carried" and re.search("(?<!não )carrega |carrying \\d|carries \\d", said := self.ask("I") or "")
            seen = []
            while (l := self.ask("RIGHT")) and l not in seen:
                seen.append(l)
            if opened:
                self.press("ESC")
        elif a == "say":
            self.free()
            for key in ["DOWN"] + ["UP"] * 6 + ["DOWN"] * 6:
                if rest.lower() in (self.ask(key, .5) or "").lower():
                    break
            else:
                raise Failed("Ben cannot say " + rest)
            self.press("ENTER")
        elif a == "talk":
            empty = 0
            for _ in range(40):
                self.quiet(4)
                lines = []
                for key in ["UP"] * 5 + ["DOWN"] * 6:
                    if (l := self.ask(key, .35)) and l not in lines:
                        lines.insert(0 if key == "UP" else len(lines), l)
                if not lines:
                    empty += 1
                    if empty > 2:
                        return
                    continue
                empty = 0
                new = [l for l in lines if l not in self.said and not (rest and rest.lower() in l.lower())]
                pick = (new or lines)[0 if new[:-1] or len(new) == 1 and lines[-1:] != new else -1]
                self.said.add(pick)
                self.step("say " + pick.split("at once ")[-1])
                if not new or pick == lines[-1]:
                    return
        elif a == "menu":
            for key in [None, "DOWN"] + ["UP"] * 8 + ["DOWN"] * 12:
                heard = [l for kind, l in self.lines if kind == "menu"][-1:] if not key else [self.ask(key, .9) or ""]
                if heard and re.search((r"(^|\. |at once )" if rest.endswith(",") else "") + re.escape(rest.lower()), heard[0].lower()):  # "9," is a place, not a time
                    break
            else:
                raise Failed("the menu does not have " + rest)
            self.press("ENTER")
            self.wait(1.5)
        elif a == "use":
            thing, on = (x.strip() for x in rest.split(">"))
            self.free()
            self.press("I")
            self.choose(thing)
            self.ask("DOWN")
            self.ask("ENTER")
            self.choose(on)
            self.press("ENTER")
        else:
            name, letter = s.rsplit(" ", 1)
            self.free()
            self.choose(name)
            self.press(letter)

    def play(self, steps, first=1):
        self.since = 0
        for n, s in enumerate(steps, 1):
            s = s.split("#")[0].strip()
            if n < first or not s:
                continue
            self.out(f"[{time.time() - self.start:.0f}s] {n}: {s}")
            if s.startswith("=="):
                continue
            self.hear()
            before = len(self.lines)
            try:
                self.step(s)
            except Failed as e:
                self.out(f"FAILED at line {n}: {s}: {e}")
                return False
            if not s.startswith(("hear", "quiet", "wait", "arrive")):
                self.since = before
        return True


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", line_buffering=True)
    a = sys.argv[1:]
    p = Player(a.pop(0))
    first = 1
    if a[0] == "--from":
        a.pop(0)
        first = int(a.pop(0))
    steps = a[1].split(";") if a[0] == "-c" else open(a[0], encoding="utf-8").read().split("\n")
    ok = p.play(steps, first)
    p.wait(1)
    sys.exit(not ok)
