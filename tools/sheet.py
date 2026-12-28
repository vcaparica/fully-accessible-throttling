"""Puts a session's pictures on one sheet: python tools/sheet.py <session> <first> <last> [step]"""
import glob, sys
from PIL import Image, ImageDraw
s, a, b = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
step = int(sys.argv[4]) if len(sys.argv) > 4 else 1
files = [f for f in sorted(glob.glob(s + "/A11y/shot_*.bmp")) if a <= int(f[-7:-4]) <= b][::step][:12]
sheet = Image.new("RGB", (4 * 426, (len(files) + 3) // 4 * 240))
for i, f in enumerate(files):
    im = Image.open(f).resize((426, 240))
    ImageDraw.Draw(im).text((3, 3), f[-7:-4], fill=(255, 255, 0))
    sheet.paste(im, (i % 4 * 426, i // 4 * 240))
sheet.save(s + "/sheet.png")
