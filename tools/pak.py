"""Read-only access to the game's full.data archive.

Usage: python tools/pak.py list [text]
       python tools/pak.py extract <name> <out folder>
"""
import os
import struct
import sys

COUNT, ENTRIES, NAMES, NAMES_SIZE, DATA = 6208, 48, 173872, 334814, 508686


class Pak:
    def __init__(self, path):
        self._f = open(path, "rb")
        if self._f.read(4) != b"KAPL":
            raise ValueError("not a KAPL archive")
        self._f.seek(ENTRIES)
        table = self._f.read(24 * COUNT)
        self._f.seek(NAMES)
        names = self._f.read(NAMES_SIZE).split(b"\0")
        # Names go with entries in order; the name offset field does not match.
        self._entries = {}
        for i in range(COUNT):
            offset, _, size, _, _ = struct.unpack_from("<QIIII", table, 24 * i)
            self._entries[names[i].decode("latin1")] = (offset, size)

    def names(self):
        return list(self._entries)

    def read(self, name):
        offset, size = self._entries[name]
        self._f.seek(DATA + offset)
        return self._f.read(size)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self._f.close()


def open_pak(path):
    return Pak(path)


if __name__ == "__main__":
    game = os.environ.get("FT_GAME", "C:/Program Files (x86)/Steam/steamapps/common/Full Throttle Remastered")
    with open_pak(game + "/full.data") as p:
        if sys.argv[1:2] == ["list"]:
            want = sys.argv[2].lower() if len(sys.argv) > 2 else ""
            print("\n".join(n for n in p.names() if want in n.lower()))
        elif sys.argv[1:2] == ["extract"] and len(sys.argv) == 4:
            data = p.read(sys.argv[2])
            os.makedirs(sys.argv[3], exist_ok=True)
            out = os.path.join(sys.argv[3], os.path.basename(sys.argv[2]))
            with open(out, "wb") as f:
                f.write(data)
            print(out, len(data))
        else:
            sys.exit(__doc__)
