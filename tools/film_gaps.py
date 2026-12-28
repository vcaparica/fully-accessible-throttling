"""When characters speak in the game's films, and the pauses between.

Usage: python tools/film_gaps.py NAME...    times in milliseconds
"""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pak

GAME = os.environ.get("FT_GAME", "C:/Program Files (x86)/Steam/steamapps/common/Full Throttle Remastered")
SHORTEST = 600
RUSSIAN = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../extracted/russian")  # its files: docs/findings/2026-12-languages.md


def _chunks(data, at, end):
    while at + 8 <= end:
        size = struct.unpack_from(">I", data, at + 4)[0]
        yield data[at:at + 4], at + 8, at + 8 + size
        at += 8 + size + (size & 1)


def _rate(san):  # pictures a second, after the palette in the header; the older header has none
    return struct.unpack_from("<I", san, 16 + 6 + 768)[0] if struct.unpack_from("<H", san, 16)[0] > 1 else 10


def length(san):
    return sum(tag == b"FRME" for tag, _, _ in _chunks(san, 8, len(san))) * 1000 // _rate(san)


def lines(san):
    """(line number, first and last millisecond) of every text on the screen, in order."""
    rate, found, open_ = _rate(san), [], {}
    pictures = [b[1:] for b in _chunks(san, 8, len(san)) if b[0] == b"FRME"]
    for i, (start, end) in enumerate(pictures + [(0, 0)]):
        now = {struct.unpack_from("<H", san, at + 16)[0] for tag, at, _ in _chunks(san, start, end) if tag == b"TRES"}
        for n in [n for n in open_ if n not in now]:
            found.append((n, open_.pop(n) * 1000 // rate, i * 1000 // rate))
        for n in now:
            open_.setdefault(n, i)
    return sorted(found, key=lambda l: l[1:])


def gaps(spoken, length_ms):
    free, at = [], 0
    for _, start, end in sorted(spoken, key=lambda l: l[1]) + [(0, length_ms, length_ms)]:
        if start - at >= SHORTEST:
            free.append((at, start))
        at = max(at, end)
    return free


def texts(archive, name, language="PT"):
    """The lines of a film by number, without those that only show lettering."""
    if language == "RU":  # a translation by fans, which is not in the game
        path = os.path.join(RUSSIAN, "VIDEO", name.upper() + ".TRS")
        if not os.path.exists(path):
            return {}
        with open(path, "rb") as f:
            raw = f.read().decode("cp866", "replace")
    else:
        path = f"{language}/VIDEO/{name.upper()}.TRS"
        if path not in archive.names():
            return {}
        raw = archive.read(path).decode("cp850", "replace")
    found = re.findall(r"^#(?:define\s+\S+)?\s*(\d+)\s*\r?\n//([^\r\n]*)", raw, re.M)
    return {int(n): t for n, t in found if not t.startswith("^f")}


def film(archive, name):
    """Length, spoken lines and pauses."""
    san = archive.read(f"VIDEO/{name.upper()}.SAN")
    said = texts(archive, name) or texts(archive, name, "EN")
    spoken = [l for l in lines(san) if l[0] in said]
    return length(san), spoken, gaps(spoken, length(san)), said


if __name__ == "__main__":
    with pak.open_pak(GAME + "/full.data") as p:
        for name in sys.argv[1:]:
            total, spoken, free, said = film(p, name)
            print(f"{name} {total}")
            for kind, start, end, text in sorted([("says", s, e, said[n]) for n, s, e in spoken] + [("pause", s, e, "") for s, e in free], key=lambda x: x[1]):
                print(f"  {start:6} {end:6} {kind} {text}")
