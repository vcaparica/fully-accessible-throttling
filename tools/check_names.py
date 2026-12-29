"""Fails if something the player can act on has no name fit to be spoken, by the same rule as src/core/names.cpp."""
import os
import re
import struct
import sys

import check_scenes
import dump_scripts
import film_gaps
import objects
import pak

TEXT = os.path.join(os.path.dirname(__file__), "../text")
RIDING = {117}  # never shown: its script only plays a film and goes on to room 98
ACTIONS = {5, 7, 8, 9, 10}  # kick, use, look, hands, mouth


def own(name):
    with open(os.path.join(TEXT, name), encoding="utf-8") as f:
        return dict(line.rstrip("\n").split(" = ", 1) for line in f if " = " in line and line[0] != "#")


def not_everywhere(texts):
    return ["%s is not in English and %s alike" % (n, lang) for lang in texts for n in sorted(set(texts[lang]) ^ set(texts["en"]))]


def game_words(language):
    """The names in the game's own table; of a word that is there twice, the first, as in src/core/ui_text.cpp."""
    if language == "ru":  # it stands in the place of German
        with open(os.path.join(film_gaps.RUSSIAN, "localization/de.uitext.info"), "rb") as f:
            d = f.read()
    else:
        with pak.open_pak(dump_scripts.GAME + "/full.data") as p:
            d = p.read("localization/%s.uitext.info" % language)

    def text(at):  # each offset counts from the place where it is written
        start = at + struct.unpack_from("<I", d, at)[0]
        return d[start:d.index(b"\0", start)].decode("cp1251" if language == "ru" else "cp1252", "replace")

    words = {}
    for i in range(struct.unpack_from("<I", d)[0]):
        words.setdefault(text(4 + 8 * i), text(8 + 8 * i))
    return words


def hard_to_tell(things, spoken):
    """things: {(room, number): English name}. Names shortened for the screen, and different things of a room that sound the same."""
    bad, heard = [], {}
    for (room, number), english in sorted(things.items()):
        name = spoken(number, english)
        if re.search(r"\w\.(?!\w)", re.sub(r"\b(Co|Cia|I\.D)\.$", "", name, flags=re.I)):
            bad.append("room %d, object %d: shortened, %r" % (room, number, name))
        other = heard.setdefault((room, name.lower()), english)
        if other != english:
            bad.append("room %d, object %d: %r and %r are both %r" % (room, number, other, english, name))
    return bad


def main():
    names = {lang: own("names.%s.txt" % lang) for lang in check_scenes.LANGUAGES}
    bad = not_everywhere(names)
    for (room, number), o in sorted(objects.all_objects().items()):
        fit = o["name"] and not re.match(r"[a-z].*-", o["name"])
        if ACTIONS & set(o["actions"]) and not o["arrow"] and not fit and str(number) not in names["pt"]:
            bad.append("room %d, object %d: %r at %s" % (room, number, o["name"], [o.get(k) for k in "xywh"]))
    things = {place: o["name"] for place, o in objects.all_objects().items()
              if (ACTIONS | {11}) & set(o["actions"]) and o["name"] and not re.match(r"[a-z].*-", o["name"])}
    for lang in names:
        table = game_words(lang)
        bad += [lang + ": " + b for b in hard_to_tell(things, lambda n, english: names[lang].get(str(n)) or table.get(english, english))]
    rooms = {lang: own("rooms.%s.txt" % lang) for lang in check_scenes.LANGUAGES}
    bad += not_everywhere(rooms)
    scenes = {lang: own("scenes.%s.txt" % lang) for lang in check_scenes.LANGUAGES}
    bad += not_everywhere(scenes)
    bad += ["%s is not an event and a time" % n for n in scenes["pt"] if not re.fullmatch(r"(film\.\w+|voice\.[0-9A-F]+|room\.\d+-\d+|car\.\d|thing\.\d+|road\.\d+|scene\.\d+|flag\.\d+|names\.end)\.(\d+|short)", n)]
    for room in sorted({room for (room, _), o in objects.all_objects().items() if o["arrow"]} - RIDING):
        bad += ["room %d has no %s" % (room, part) for part in ("name", "text") if "%d.%s" % (room, part) not in rooms["pt"]]
    print("\n".join(bad + ["%d without a name" % len(bad)]))
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
