import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "tools"))
import film_gaps


def chunk(tag, body):
    return tag + struct.pack(">I", len(body)) + body + b"\0" * (len(body) & 1)


def film(rate, pictures):  # pictures: the line numbers on each
    head = struct.pack("<HHH", 2, len(pictures), 0) + b"\0" * 768 + struct.pack("<I", rate) + b"\0" * 16
    body = chunk(b"AHDR", head)
    for numbers in pictures:
        # a chunk of odd length before the text, as sound often is
        body += chunk(b"FRME", chunk(b"IACT", b"\1\2\3") + b"".join(chunk(b"TRES", b"\0" * 16 + struct.pack("<H", n)) for n in numbers))
    return b"ANIM" + struct.pack(">I", len(body)) + body


sample = film(12, [[7] if 12 <= i <= 35 else [] for i in range(60)])
assert film_gaps.length(sample) == 5000
assert film_gaps.lines(sample) == [(7, 1000, 3000)]
assert film_gaps.gaps([(7, 1000, 3000)], 5000) == [(0, 1000), (3000, 5000)]
assert film_gaps.gaps([(7, 1000, 3000), (8, 3100, 5000)], 5000) == [(0, 1000)]
assert film_gaps.gaps([(7, 1000, 3000), (8, 2000, 4000)], 5000) == [(0, 1000), (4000, 5000)]  # two at once
assert film_gaps.lines(film(10, [[7], [7], [], [7]])) == [(7, 0, 200), (7, 300, 400)]  # said twice
old = b"ANIM" + struct.pack(">I", 0) + chunk(b"AHDR", struct.pack("<HHH", 1, 20, 0) + b"\0" * 768) + chunk(b"FRME", b"") * 20
assert film_gaps.length(old) == 2000  # the older header has no speed: ten pictures a second
print("OK")
