"""The manuals in all languages have the same shape and say where to get the mod and where to report.

README.md holds two of them, English and then Portuguese. Run: python tests/test_readmes.py
"""
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
ISSUES = "https://github.com/vcaparica/fully-accessible-throttling/issues"
RELEASES = "https://github.com/vcaparica/fully-accessible-throttling/releases"


def manuals():
    """Each manual's name and text."""
    with open(os.path.join(ROOT, "README.md"), encoding="utf-8") as f:
        both = f.read()
    cut = both.index("\n# ", 1) + 1 if "\n# " in both[1:] else len(both)
    found = [("en", both[:cut]), ("pt", both[cut:])]
    for code in ("fr", "it", "de", "es", "ru"):
        with open(os.path.join(ROOT, "README.%s.md" % code), encoding="utf-8") as f:
            found.append((code, f.read()))
    return found


def shape(text):
    """How many level-3 headings stand under each level-2 heading."""
    counts = []
    for line in text.splitlines():
        if line.startswith("## "):
            counts.append(0)
        elif line.startswith("### ") and counts:
            counts[-1] += 1
    return counts


def faults(code, text, english_shape):
    found = []
    if not text.startswith("# Fully Accessible Throttling"):
        found.append("does not begin with the mod's name as its title")
    if "Full Throttle Access" in text:
        found.append("still has the old name")
    if len(shape(text)) != 7:
        found.append("has %d sections, not 7" % len(shape(text)))
    if shape(text) != english_shape:
        found.append("its sections are divided differently from the English ones: %s" % shape(text))
    for needed in ("1.1.891868", ISSUES, RELEASES, "Setup.exe", "Lirin", "Tolk", "a11y.log", "F2", "F3", "F4"):
        if needed not in text:
            found.append("does not mention %s" % needed)
    for number, line in enumerate(text.splitlines(), 1):
        # The readers use screen readers: no tables, no lines drawn with characters.
        if line.lstrip().startswith("|") or re.fullmatch(r"\s*[-=_*|+ ]{3,}\s*", line):
            found.append("line %d draws with characters: %r" % (number, line))
    return found


def main():
    all_of_them = manuals()
    english_shape = shape(all_of_them[0][1])
    wrong = 0
    if english_shape and english_shape[2] < 12:
        print("en: How To Play has only %d parts" % english_shape[2])
        wrong += 1
    for code, text in all_of_them:
        for fault in faults(code, text, english_shape):
            print("%s: %s" % (code, fault))
            wrong += 1
    print("%d faults in %d manuals" % (wrong, len(all_of_them)))
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
