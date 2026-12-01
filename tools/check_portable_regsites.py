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
Scanned (feature 443): the core (src\*.c, *.cpp, *.h), every .c / .cpp / .h under src\common
(not dep\, vendored), reglib (src\reglib\src\*.cpp, *.h), and every .c / .cpp / .h under src\plugins (enabled and disabled
plug-ins alike); a scan folder that does not exist fails the check. Every use counts, not only
writes: a write usually goes through a handle opened earlier. HKEY_CURRENT_USER_LOCAL_SETTINGS
counts too. The marker counts only as a comment that starts with it (after spaces: "// portable:"
and "/* portable: */" count; "/// portable:", "//! portable:" and "// not portable:" do not).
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

# (folder, extensions, recursive); every folder must exist - a renamed one would otherwise pass
# the check with nothing scanned
SCAN = [
    ("src", (".c", ".cpp", ".h"), False),
    (os.path.join("src", "common"), (".c", ".cpp", ".h"), True),  # without dep\ (vendored)
    (os.path.join("src", "reglib", "src"), (".cpp", ".h"), False),
    (os.path.join("src", "plugins"), (".c", ".cpp", ".h"), True),
]
SKIP_DIRS = {os.path.join("src", "common", "dep")}
# HKEY_CURRENT_USER_LOCAL_SETTINGS is the user's registry too (HKCU\Software\Classes\Local Settings)
TOKEN = re.compile(r"\b(?:HKEY_CURRENT_USER(?:_LOCAL_SETTINGS)?|RegOpenCurrentUser)\b")


def is_digit_separator(line, i):
    """Is the apostrophe at 'i' a C++14 digit separator? It is when the run of identifier
    characters before it starts with a digit (1'000, 0xFF'FF); L'a' and u8'a' are literals."""
    j = i
    while j > 0 and (line[j - 1].isalnum() or line[j - 1] == "_"):
        j -= 1
    return j < i and line[j].isdigit()


def strip_code(line, in_block, comments=None):
    """The line without comments and string / character literals; the block-comment state.
    The text of the line's comments is appended to 'comments' (a list) when given."""
    out = []
    i = 0
    n = len(line)
    while i < n:
        if in_block:
            j = line.find("*/", i)
            if comments is not None:
                comments.append(line[i:] if j < 0 else line[i:j])
            if j < 0:
                return "".join(out), True
            i = j + 2
            in_block = False
            continue
        c = line[i]
        if line.startswith("//", i):
            if comments is not None:
                comments.append(line[i + 2:])
            break
        if line.startswith("/*", i):
            in_block = True
            i += 2
            continue
        if c == "'" and is_digit_separator(line, i):
            out.append(c)  # 1'000, 0xFF'FF: not a character literal
            i += 1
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


def missing_folders(root):
    """The scan folders that do not exist under 'root'."""
    return [folder for folder, _, _ in SCAN if not os.path.isdir(os.path.join(root, folder))]


def source_files(root):
    """Every file to scan, in a stable order."""
    skip = {os.path.normcase(os.path.join(root, s)) for s in SKIP_DIRS}
    for folder, exts, recursive in SCAN:
        d = os.path.join(root, folder)
        if recursive:
            for dirpath, dirnames, filenames in os.walk(d):
                dirnames[:] = sorted(x for x in dirnames if os.path.normcase(os.path.join(dirpath, x)) not in skip)
                for name in sorted(filenames):
                    if name.lower().endswith(exts):  # RESOURCE.H is a header too
                        yield os.path.join(dirpath, name)
        else:
            for name in sorted(os.listdir(d)):
                path = os.path.join(d, name)
                if name.lower().endswith(exts) and os.path.isfile(path):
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
            comments = []
            code, in_block = strip_code(line, in_block, comments)
            if TOKEN.search(code):
                sites += 1
                # the marker counts only as a comment that starts with it ("portable:" inside a
                # string literal or in the middle of a comment - "not portable: TODO" - does not)
                if not any(c.lstrip().startswith("portable:") for c in comments):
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
    missing = missing_folders(root)
    if missing:
        print("check_portable_regsites: FAILED - scan folder(s) missing (renamed? update SCAN): " + ", ".join(missing))
        return 1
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
