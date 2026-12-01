r"""Feature 428 (plug-ins: 443): every direct use of HKEY_CURRENT_USER is classified.

The portable edition keeps its configuration in a private session hive; code reaches it through
SalCfgBaseKey() (src\consts.h) or the program's registry services, which map it there. A site that
still names HKEY_CURRENT_USER (or opens the user's key with RegOpenCurrentUser) would read and
write the user's registry in the portable edition - the one thing it promises never to do - and
nothing else would notice until a registry snapshot shows it. So build.cmd runs this check on
every build: each such use in the code (comments and string literals do not count) must carry, on
the same line, a marker

    // portable: <why this is not the configuration> (system read, reglib name, ...)

or the site is reported. A new configuration site is written with SalCfgBaseKey() instead.
Scanned: the core (src\*.cpp, src\*.h), src\common\*.cpp and *.h (not dep\), reglib, and every
.c / .cpp / .h under src\plugins (feature 443 - enabled and disabled plug-ins alike). Every use
counts, not only writes: a write usually goes through a handle opened earlier.
(HKEY_LOCAL_MACHINE / HKEY_CLASSES_ROOT are not listed here: the code only reads them, and the
registry snapshot probe of the portable edition - specs\428-portable-build\probe - checks writes.)

Usage: python tools/check_portable_regsites.py [--root <dir>] [--help]
  --root <dir>  scan the tree <dir> instead of this repository (the tool's tests use it)
Exit code 0 when every site is classified, 1 when one is not (each is listed), 2 on bad usage.
Test: python -m unittest tools/test_check_portable_regsites.py
"""

import os
import re
import sys

# (folder, extensions, recursive)
SCAN = [
    ("src", (".cpp", ".h"), False),
    (os.path.join("src", "common"), (".cpp", ".h"), False),
    (os.path.join("src", "reglib", "src"), (".cpp",), False),
    (os.path.join("src", "plugins"), (".c", ".cpp", ".h"), True),
]
TOKEN = re.compile(r"\b(?:HKEY_CURRENT_USER|RegOpenCurrentUser)\b")


def strip_code(line, in_block):
    """The line without comments and string / character literals; the block-comment state."""
    out = []
    i = 0
    n = len(line)
    while i < n:
        if in_block:
            j = line.find("*/", i)
            if j < 0:
                return "".join(out), True
            i = j + 2
            in_block = False
            continue
        c = line[i]
        if line.startswith("//", i):
            break
        if line.startswith("/*", i):
            in_block = True
            i += 2
            continue
        if c in "\"'":
            q = c
            i += 1
            while i < n and line[i] != q:
                i += 2 if line[i] == "\\" else 1
            i += 1
            out.append(" ")
            continue
        out.append(c)
        i += 1
    return "".join(out), in_block


def source_files(root):
    """Every file to scan, in a stable order."""
    for folder, exts, recursive in SCAN:
        d = os.path.join(root, folder)
        if not os.path.isdir(d):
            continue
        if recursive:
            for dirpath, dirnames, filenames in os.walk(d):
                dirnames.sort()
                for name in sorted(filenames):
                    if name.endswith(exts):
                        yield os.path.join(dirpath, name)
        else:
            for name in sorted(os.listdir(d)):
                path = os.path.join(d, name)
                if name.endswith(exts) and os.path.isfile(path):
                    yield path


def scan(root):
    """(number of sites, list of unclassified sites as 'path:line: text')."""
    bad = []
    sites = 0
    for path in source_files(root):
        with open(path, encoding="utf-8-sig", errors="replace") as f:
            text = f.read()
        if not TOKEN.search(text):
            continue  # most files: no need to strip comments line by line
        in_block = False
        # split on "\n" only: splitlines() would also split on form feeds and Unicode separators and
        # report wrong line numbers
        for lineno, line in enumerate(text.split("\n"), 1):
            line = line.rstrip("\r")
            code, in_block = strip_code(line, in_block)
            if TOKEN.search(code):
                sites += 1
                if "portable:" not in line:
                    bad.append("%s:%d: %s" % (os.path.relpath(path, root), lineno, line.strip()))
    return sites, bad


def main(argv):
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    args = argv[1:]
    while args:
        a = args.pop(0)
        if a in ("--help", "-h", "/?"):
            print(__doc__.strip())
            return 0
        if a == "--root" and args and os.path.isdir(args[0]):
            root = os.path.abspath(args.pop(0))
            continue
        sys.stderr.write("usage: python tools/check_portable_regsites.py [--root <dir>] [--help]\n")
        return 2
    sites, bad = scan(root)
    if bad:
        print("check_portable_regsites: FAILED - HKEY_CURRENT_USER without SalCfgBaseKey() or a 'portable:' marker:")
        for b in bad:
            print("  " + b)
        return 1
    print("check_portable_regsites: OK (%d classified sites)" % sites)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
