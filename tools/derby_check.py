"""Compares car positions in the log with the coloured cars in the pictures."""
import re, sys
import numpy as np
from PIL import Image
for s in sys.argv[1:]:
    pos, room, n, bad = {}, 0, 0, 0
    for line in open(s + "/A11y/a11y.log", encoding="utf-8"):
        t = line.split()[1:]
        if t[0] == "room": room = int(t[1])
        if t[0] == "actor": pos[int(t[1])] = (int(t[2]), int(t[3]))
        if t[0] == "shot" and room == 142:
            for c in t[2:]: k, v = c.split("="); pos[int(k)] = tuple(map(int, v.split(",")))
            a = np.asarray(Image.open("%s/A11y/shot_%03d.bmp" % (s, int(t[1])))).astype(int)
            r, g, b = a[..., 0], a[..., 1], a[..., 2]
            def mid(m):
                ys, xs = np.nonzero(m)
                return (xs.mean(), ys.mean(), len(xs)) if len(xs) > 400 else None
            red = mid((r > 150) & (g < 60) & (b < 70)); orange = mid((r > 170) & (g > 80) & (g < 150) & (b < 70)); blue = mid((b > 170) & (r < 130) & (g < 130))
            for name, c, who in (("orange", orange, 6), ("blue", blue, 5)):
                if red and c:
                    dx, dy = c[0] - red[0], c[1] - red[1]; lx, ly = pos[who][0] - pos[1][0], pos[who][1] - pos[1][1]
                    print(s[-8:], t[1], name, "picture %4d %4d" % (dx, dy), "log %4d %4d" % (lx, ly), "at", pos[1], "scale %.2f %.2f" % (dx / lx if lx else 0, dy / ly if ly else 0))
