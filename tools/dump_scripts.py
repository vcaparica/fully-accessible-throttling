"""Turns the game's scripts into readable text, for study only.

Usage: python tools/dump_scripts.py <descumm.exe> [out folder]
descumm comes from ScummVM's tools; it is built separately and never shipped.
"""
import concurrent.futures
import os
import re
import struct
import subprocess
import sys
import tempfile

import pak

GAME = os.environ.get("FT_GAME", "C:/Program Files (x86)/Steam/steamapps/common/Full Throttle Remastered")
CONTAINERS = {b"LECF", b"LFLF", b"ROOM", b"RMSC", b"OBCD"}
SCRIPTS = {b"SCRP", b"LSCR", b"ENCD", b"EXCD", b"VERB"}


def blocks(d, a, b):
    while a + 8 <= b:
        tag, size = d[a:a + 4], struct.unpack_from(">I", d, a + 4)[0]
        if size < 8 or a + size > b:
            return
        yield tag, a, a + size
        a += size


def global_scripts(la0):
    """(room, offset) -> script number, from the DSCR directory."""
    i = la0.index(b"DSCR") + 8
    n = struct.unpack_from("<H", la0, i)[0]
    rooms = la0[i + 2:i + 2 + n]
    offsets = struct.unpack_from("<%dI" % n, la0, i + 2 + n)
    return {(r, o): s for s, (r, o) in enumerate(zip(rooms, offsets)) if r}


def main():
    descumm, out = os.path.abspath(sys.argv[1]), sys.argv[2] if len(sys.argv) > 2 else "extracted/scripts"
    with pak.open_pak(GAME + "/full.data") as p:
        d, la0 = p.read("classic/en/ft.la1"), p.read("classic/en/ft.la0")
    numbers = global_scripts(la0)
    starts = {}
    loff = d.index(b"LOFF")
    for i in range(d[loff + 8]):
        room, off = struct.unpack_from("<BI", d, loff + 9 + 5 * i)
        starts[off] = room
    jobs = []

    def walk(a, b, room, start, obj):
        for tag, x, y in blocks(d, a, b):
            if tag == b"ROOM":
                room, start = starts.get(x, room), x
            if tag == b"OBCD":
                cd = d.index(b"CDHD", x, y)
                num = struct.unpack_from("<H", d, cd + 12)[0]
                o = d.find(b"OBNA", x, y)
                name = d[o + 8:d.index(b"\0", o + 8)].decode("latin1") if o >= 0 else ""
                walk(x + 8, y, room, start, "%d %s" % (num, re.sub(r"[^\w -]", "_", name)))
            elif tag in CONTAINERS:
                walk(x + 8, y, room, start, obj)
            elif tag in SCRIPTS:
                t = tag.decode()
                if tag == b"SCRP":
                    t = "global %s" % numbers.get((room, x - start), "unknown at %x" % x)
                elif tag == b"LSCR":
                    t = "local %d" % struct.unpack_from("<H", d, x + 8)[0]
                elif tag == b"VERB":
                    t = "object " + obj
                jobs.append((room, t, d[x:y]))

    walk(0, len(d), 0, 0, "")

    with tempfile.TemporaryDirectory() as tmp:
        def one(j):
            i, (room, name, data) = j
            src = os.path.join(tmp, str(i))
            with open(src, "wb") as f:
                f.write(data)
            r = subprocess.run([descumm, "-7", src], capture_output=True)
            os.makedirs("%s/%03d" % (out, room), exist_ok=True)
            with open("%s/%03d/%s.txt" % (out, room, name.strip()), "wb") as f:
                f.write(r.stdout.replace(b"\r\n", b"\n") + r.stderr)
            return r.returncode
        with concurrent.futures.ThreadPoolExecutor(8) as ex:
            codes = list(ex.map(one, enumerate(jobs)))
    print(len(jobs), "scripts,", sum(c != 0 for c in codes), "failed")


if __name__ == "__main__":
    main()
