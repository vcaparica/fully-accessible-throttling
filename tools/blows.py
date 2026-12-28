"""Lists each blow Ben strikes: the distances while he swings, and whether the opponent was hurt."""
import re, sys
swing = None
for line in open(sys.argv[1] + "/A11y/a11y.log", encoding="utf-8"):
    m = re.search(r"fight rider (\d) at (-?\d+) distance (-?\d+) ben (\d+)/\d+ weapon (-?\d+) foe (-?\d+)/(-?\d+) weapon -?\d+ kick (\d)", line)
    if not m: continue
    rider, at, dist, ben, weapon, foe, top, kick = map(int, m.groups())
    if kick and swing is None: swing = [line[:12], rider, weapon, [], foe]
    if swing:
        swing[3].append(dist)
        if not kick:
            print(swing[0], "rider", swing[1], "weapon", swing[2], "distances", min(swing[3]), "to", max(swing[3]), "damage", foe - swing[4], "of", top)
            swing = None
