"""Every object of every room, as the game's files have it, for study and for check_names.py.

Usage: python tools/objects.py [room]
       python tools/objects.py --exits > src/game/exits.h
"""
import glob
import os
import re
import struct
import sys

import dump_scripts
import pak

SCRIPTS = os.path.join(os.path.dirname(__file__), "../extracted/scripts")
CLICKED = {3, 10, 44, 63, 70, 75, 89, 117, 132, 141, 164, 169, 170}  # close-ups, where things are only clicked, and rooms with ways of their own
ARROWS = {414: "left", 415: "right", 416: "away", 417: "near"}


def all_objects():
    """{(room, number): dict(name, x, y, w, h, actions, arrow)}"""
    with pak.open_pak(dump_scripts.GAME + "/full.data") as p:
        d = p.read("classic/en/ft.la1")
    starts, loff = {}, d.index(b"LOFF")
    for i in range(d[loff + 8]):
        room, off = struct.unpack_from("<BI", d, loff + 9 + 5 * i)
        starts[off] = room
    found = {}

    def walk(a, b, room):
        for tag, x, y in dump_scripts.blocks(d, a, b):
            if tag == b"ROOM":
                room = starts.get(x, room)
            if tag == b"OBCD":
                number = struct.unpack_from("<H", d, d.index(b"CDHD", x, y) + 12)[0]
                o = d.find(b"OBNA", x, y)
                found.setdefault((room, number), {})["name"] = d[o + 8:d.index(b"\0", o + 8)].decode("latin1") if o >= 0 else ""
            elif tag == b"OBIM":
                number, _, *place = struct.unpack_from("<6H", d, d.index(b"IMHD", x, y) + 12)
                found.setdefault((room, number), {}).update(zip("xywh", place))
            elif tag in dump_scripts.CONTAINERS:
                walk(x + 8, y, room)

    walk(0, len(d), 0)
    for (room, number), o in found.items():
        o.setdefault("name", "")
        o["actions"], o["arrow"], o["script"] = [], None, ""
        for f in glob.glob("%s/%03d/object %d *.txt" % (SCRIPTS, room, number)) + glob.glob("%s/%03d/object %d.txt" % (SCRIPTS, room, number)):
            text = o["script"] = open(f, encoding="latin1").read()
            o["actions"] = sorted({int(v, 16) for v in re.findall(r"^\s*([0-9A-F]+) - ", text, re.M)})
            a = re.search(r"var304 = (41\d)", text)
            o["arrow"] = int(a[1]) if a else None
    return found


def exits_header():
    print("#pragma once\n// Made by tools/objects.py --exits. Which way each exit leads: l left, r right, a further away, n nearer.")
    print("// same_as: another exit, with a lower number, that is the same way out; the exit itself, if walking to it does nothing.")
    print("constexpr struct {\n  short object;\n  char way;\n  short same_as = 0;\n} kExits[] = {")
    row, first = [], {}
    for (room, n), o in sorted(all_objects().items(), key=lambda i: i[0][1]):
        if not o["arrow"]:
            continue
        same = 0
        if room not in CLICKED:
            to = re.search(r"loadRoomWithEgo\([^)]*\)", o["script"])
            also = re.search(r"startObject\(0,(\d+),11,", o["script"])
            same = int(also[1]) if also else first.setdefault((room, to[0]), n) if to else 0
            same = 0 if same == n else same
            # Only the arrow of its own: then the room's script must answer for it, as it does for the roads out of the town.
            rest = "".join(open(f, encoding="latin1").read() for f in glob.glob("%s/%03d/local *.txt" % (SCRIPTS, room)))
            if o["actions"] == [94] and not re.search(r"dup\[1\] == %d\b" % n, rest):
                same = n
        row.append("{%d, '%s'%s}" % (n, ARROWS[o["arrow"]][0], ", %d" % same if same else ""))
    for i in range(0, len(row), 8):
        print("    " + ", ".join(row[i:i + 8]) + ",")
    print("};")


if __name__ == "__main__" and sys.argv[1:] == ["--exits"]:
    exits_header()
elif __name__ == "__main__":
    for (room, number), o in sorted(all_objects().items()):
        if len(sys.argv) < 2 or int(sys.argv[1]) == room:
            print(room, number, repr(o["name"]), [o.get(k) for k in "xywh"], o["actions"], ARROWS.get(o["arrow"], ""))
