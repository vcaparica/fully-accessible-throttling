"""Whether the descriptions of films fit between the spoken lines, at the mod's own pace. It needs no running game.

Usage: python tools/check_scenes.py [LANGUAGE...] [NAME...]
"""
import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import film_gaps
import pak

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SPOKEN_MS, VOICE_MS, SHORT_VOICE_MS, SHORTEST, TOO_LATE = 60, 65, 1000, 600, 4000  # as in speech_queue.h and describer.cpp
ALLOWED = 300
# Never said: the line before it lasts as long as the film. The next film's description tells of the camera.
ACCEPTED = {("fr", "snapfoto", 4400)}
LANGUAGES = "en", "fr", "it", "de", "sp", "pt", "ru"  # as the game names its files; Russian is a translation by fans


def problems(told, lines, said, length):
    """told: (millisecond, text). Gives (over, end or lost; the description's moment; by how many ms)."""
    found, free = [], 0
    lines = sorted(lines, key=lambda l: l[1])
    voice = [(s, s + max(len(said[n]) * VOICE_MS, SHORT_VOICE_MS)) for n, s, _ in lines]
    for due, text in sorted(told):
        at = max(due, free)
        for start, end in voice:  # the describer waits for the character it has heard
            if start <= at < end:
                at = end
        if at - due > TOO_LATE:
            found.append(("lost", due, at - due))
            continue
        free = at + max(SHORTEST, len(text) * SPOKEN_MS)
        over = [free - s for s, _ in voice if at < s < free]
        if over and max(over) > ALLOWED:
            found.append(("over", due, max(over)))
        elif free - length > ALLOWED:
            found.append(("end", due, free - length))
    return found


def next_at_once(script):
    """Films that another film follows without a word or a wait: it cuts what is still being said."""
    parts = re.split(r'VAR_VIDEONAME\[0\] = "([\w-]+)\.san"', script)
    names, between = parts[1::2], parts[2::2]
    return {a.lower(): b.lower() for a, b, gap in zip(names, names[1:], between) if not re.search(r"talkActor|\.msg\(sound|delaySeconds|loadRoom|delayFrames\(\d\d", gap)}


def described(language):
    films = {}
    for l in open(os.path.join(ROOT, "text", f"scenes.{language}.txt"), encoding="utf-8"):
        if m := re.match(r"film\.([\w-]+)\.(\d+) = (.*)", l):
            films.setdefault(m[1], []).append((int(m[2]), m[3]))
    return films


if __name__ == "__main__":
    asked = [a for a in sys.argv[1:] if a in LANGUAGES] or LANGUAGES
    names = [a for a in sys.argv[1:] if a not in LANGUAGES]
    bad, follows = 0, {}
    for f in glob.glob(os.path.join(ROOT, "extracted", "scripts", "*", "*.txt")):
        follows |= next_at_once(open(f, encoding="utf-8", errors="replace").read())
    with pak.open_pak(film_gaps.GAME + "/full.data") as p:
        for language in asked:
            for name, told in described(language).items():
                if names and name not in names:
                    continue
                length, lines, _, _ = film_gaps.film(p, name)
                said = film_gaps.texts(p, name, "EN") | film_gaps.texts(p, name, language.upper())
                for kind, due, ms in problems(told, lines, said, length):
                    if (language, name, due) in ACCEPTED:
                        continue
                    after = follows.get(name)
                    bad += kind != "end" or bool(after)
                    how = {"over": "runs into a line by", "lost": "comes too late by", "end": f"is cut by {after} by" if after else "(only to know) goes on after the film for"}[kind]
                    print(language, name, due, how, ms)
    print(f"{bad} that do not fit")
    sys.exit(bad > 0)
