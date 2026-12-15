"""Applies one mutant of feature 499's rule to src/common/salnrgcdtext.h (run from the repository root).

  python -I specs/499-nrg-audio-names/probe/mutate499.py <no_convert | no_clean | no_cp1252 | lax_utf8>
"""
import sys

P = "src/common/salnrgcdtext.h"
M = {
    # the title kept as stored (the conversion skipped)
    "no_convert": ("    if (SalNrgTextIsStrictUtf8(src, len))\n    {\n        char* copy",
                   "    if (true)\n    {\n        char* copy"),
    # the name not cleaned
    "no_clean": ("    SalArcCleanItemName(safe, len + 2);\n", "    (void)0;\n"),
    # review 1: 0x80..0x9F as ISO 8859-1's C1 controls, not windows-1252
    "no_cp1252": ("    return c >= 0x80 && c <= 0x9F ? cp1252[c - 0x80] : c;", "    return (void)cp1252, c;"),
    # encoded surrogates and values above U+10FFFF taken for UTF-8
    "lax_utf8": ("                hi = 0x9F; // a surrogate", "                hi = 0xBF; // a surrogate"),
}


def main(argv):
    if len(argv) != 1 or argv[0] not in M:
        print(__doc__)
        return 2
    old, new = M[argv[0]]
    raw = open(P, "rb").read()
    crlf = b"\r\n" in raw
    s = raw.decode("utf-8-sig").replace("\r\n", "\n")
    if s.count(old) != 1:
        print("site not found once: " + argv[0])
        return 1
    s = s.replace(old, new)
    if crlf:
        s = s.replace("\n", "\r\n")
    with open(P, "wb") as f:
        f.write(b"\xef\xbb\xbf" + s.encode("utf-8"))
    print("mutant " + argv[0] + " applied")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
