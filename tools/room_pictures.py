"""Pictures of the rooms, put together from the game's own files, for writing descriptions. Never shipped.

Usage: python tools/room_pictures.py <out folder> [--objects] room ...
"""
import concurrent.futures
import io
import os
import re
import struct
import sys
import zlib

from PIL import Image, ImageDraw

import dump_scripts
import objects
import pak

SMALLER = 4            # the pictures are 4440 by 2400 for a room of 320 by 200
UNIT = 4440 / 320 / SMALLER


def texture(data):
    """A DXT picture whose blocks are packed with deflate."""
    kind, w, h = struct.unpack_from("<4sII", data)
    raw = zlib.decompressobj(-15).decompress(data[12:])
    head = struct.pack("<4s7I44s2I4s5I5I", b"DDS ", 124, 0x81007, h, w, len(raw), 0, 0, b"", 32, 4, kind, 0, 0, 0, 0, 0, 0x1000, 0, 0, 0, 0)
    return Image.open(io.BytesIO(head + raw)).convert("RGBA")


def layer(data):
    """[(texture, [triangle of (x, y, u, v)])]"""
    n = struct.unpack_from("<I", data)[0]
    corners = [struct.unpack_from("<4f", data, 4 + 16 * i) for i in range(n)]
    at = 4 + 16 * n
    m = struct.unpack_from("<H", data, at)[0]
    order = struct.unpack_from("<%dH" % m, data, at + 2)
    at += 2 + 2 * m
    parts = [struct.unpack_from("<HH", data, at + 2 + 4 * i) for i in range(struct.unpack_from("<H", data, at)[0])]
    at += 2 + 4 * len(parts)
    out = []
    for first, count in parts:
        at = (at + 3) & ~3
        size = struct.unpack_from("<I", data, at)[0]
        out.append((texture(data[at + 4:at + 4 + size]), [[corners[i] for i in order[k:k + 3]] for k in range(first, first + count, 3)]))
        at += 4 + size
    return out


def draw(picture, image, triangle):
    (x0, y0, u0, v0), (x1, y1, u1, v1), (x2, y2, u2, v2) = [(x / SMALLER, y / SMALLER, u * image.width, v * image.height) for x, y, u, v in triangle]
    area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
    if abs(area) < 1e-6:
        return
    left, top = int(min(x0, x1, x2)), int(min(y0, y1, y2))
    size = (int(max(x0, x1, x2)) + 2 - left, int(max(y0, y1, y2)) + 2 - top)

    def plane(a0, a1, a2):
        dx = ((a1 - a0) * (y2 - y0) - (a2 - a0) * (y1 - y0)) / area
        dy = ((a2 - a0) * (x1 - x0) - (a1 - a0) * (x2 - x0)) / area
        return dx, dy, a0 + dx * (left - x0) + dy * (top - y0)

    piece = image.transform(size, Image.AFFINE, plane(u0, u1, u2) + plane(v0, v1, v2), Image.BILINEAR)
    mask = Image.new("L", size)
    ImageDraw.Draw(mask).polygon([(x - left, y - top) for x, y in ((x0, y0), (x1, y1), (x2, y2))], fill=255)
    empty = Image.new("RGBA", size)
    picture.alpha_composite(Image.composite(piece, empty, mask), (max(left, 0), max(top, 0)))


def room(number, out, with_objects):
    with pak.open_pak(dump_scripts.GAME + "/full.data") as p:
        names = sorted(n for n in p.names() if re.match(r"rooms/%03d-[^/]+/%03d-(?!.*(state|frame)).*-layer\d+\.chnk$" % (number, number), n))  # a folder also holds things and close-ups
        layers = [layer(p.read(n)) for n in names]
    if not layers:
        return "%d has no picture" % number
    right = max(c[0] for l in layers for _, t in l for tri in t for c in tri)
    bottom = max(c[1] for l in layers for _, t in l for tri in t for c in tri)
    picture = Image.new("RGBA", (int(right / SMALLER) + 1, int(bottom / SMALLER) + 1), (0, 0, 0, 255))
    for l in layers:
        for image, triangles in l:
            for t in triangles:
                draw(picture, image, t)
    if with_objects:
        pen = ImageDraw.Draw(picture)
        for (r, n), o in objects.all_objects().items():
            if r == number and o.get("w"):
                pen.rectangle([o["x"] * UNIT, o["y"] * UNIT * 0.865, (o["x"] + o["w"]) * UNIT, (o["y"] + o["h"]) * UNIT * 0.865], outline="yellow")
                pen.text((o["x"] * UNIT + 3, o["y"] * UNIT * 0.865 + 2), str(n), fill="yellow")
    picture.convert("RGB").save(os.path.join(out, "%03d.png" % number))
    return "%d %dx%d" % (number, *picture.size)


if __name__ == "__main__":
    out, rest = sys.argv[1], sys.argv[2:]
    os.makedirs(out, exist_ok=True)
    with concurrent.futures.ProcessPoolExecutor(4) as ex:
        for line in ex.map(room, [int(r) for r in rest if r.isdigit()], [out] * 999, ["--objects" in rest] * 999):
            print(line)
