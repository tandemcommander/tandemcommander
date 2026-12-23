#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Pavel Stupka
# SPDX-License-Identifier: GPL-2.0-or-later
r"""Feature 543: a probe takes a picture only through tools/probe_capture.ps1.

The surface of a window starts as a copy of the real screen, also on the hidden desktop of the
probes, and everything the window does not paint keeps it. A picture taken with PrintWindow, from a
window DC or from the screen can so carry the maintainer's screen into the repository. The shared
helper fills the surface grey first and refuses a picture it cannot guarantee.

The build fails (exit 1) when a script of specs/, tools/, bin/, setup/, translations/, help/ or
backlog/ (.ps1 .psm1 .py .cs .c .cc .cpp .cxx .h .hpp .cmd .bat .vbs .sh .js .mjs .cjs .jsx .ts .tsx)
  * declares or calls PrintWindow, GetWindowDC, GetDC, GetDCEx, CopyFromScreen, Graphics.FromHwnd,
    CreateDC, a DWM thumbnail, Windows.Graphics.Capture, desktop duplication or a Python screen
    grabber, and is not listed in tools/probe_captures.tsv,
  * is listed and holds more such places than the list says (the number can only fall),
  * is listed and holds fewer, or is gone (shorten the list).
A line that takes no picture (a DC to measure a text, a control row of the helper's own test) is
marked `probe-capture: <reason>` in a comment on that line; the reason is required.

The list, one line each:  file <TAB> number of places <TAB> reason
It holds the scripts written before the feature; their committed pictures were looked at one by one
(specs/543-probe-capture-privacy/fix-log.md). A new script is never added: it uses the helper.
Not seen: a name put together at run time, a tool started as another program.

Usage:
  python tools/check_probe_captures.py                check; exit 1 on a finding
  python tools/check_probe_captures.py --list         every place found (file:line)
  python tools/check_probe_captures.py --drop-stale   lower fallen numbers, remove entries that are gone
  python tools/check_probe_captures.py --images P...  look at pictures (files or folders; needs Pillow):
        reports the ones whose window frame - the outer 4 pixels - holds many colours, as a copy of a
        screen does. A help for the eye, not a proof: look at every new picture before it is committed.
"""

import ast
import os
import re
import sys
import warnings

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
LIST_REL = "tools/probe_captures.tsv"
DIRS = ("specs", "tools", "bin", "setup", "translations", "help", "backlog")
EXTS = (".ps1", ".psm1", ".py", ".cs", ".c", ".cc", ".cpp", ".cxx", ".h", ".hpp", ".cmd", ".bat", ".vbs", ".sh",
        ".js", ".mjs", ".cjs", ".jsx", ".ts", ".tsx")
# the helper itself, and this check with its test
OWN = {"tools/probe_capture.cs", "tools/probe_capture.ps1", "tools/check_probe_captures.py", "tools/test_check_probe_captures.py"}
SKIP_DIRS = {"node_modules", "__pycache__", ".venv", "venv"}
SKIP_OUTPUT = {"dist", "build"}   # build outputs of tools/; under specs/ such a folder is evidence like any other

API = r"(?:PrintWindow|GetWindowDC|GetDCEx|GetDC|CreateDC[AW]?|CreateIC[AW]?)"
FORBIDDEN = re.compile(
    r"\b(?!PrintWindow\b)" + API + r"\s*\("               # a declaration or a call
    r"|\bPrintWindow\s*\((?!\s*(?:\d|PW_)[^,()]*\))"      # the same; PrintWindow(0) is prose, a call has three arguments
    r"|\b" + API + r"\s*\.\s*(?:argtypes|restype|Invoke)\b"
    r"|\.\s*" + API + r"\b(?!\s*\()"                       # u32.PrintWindow taken as a value
    r"|[=&]\s*" + API + r"\b(?!\s*\()"                    # &PrintWindow, f = PrintWindow
    r"|EntryPoint\s*=\s*@?\"" + API + r"\""
    r"|(?:GetProcAddress|getattr|GetMethod)\s*\([^\n]*[\"']" + API + r"[\"']"
    r"|\bCopyFromScreen\b"
    r"|\bGraphics\s*\]?\s*(?:\.|::)\s*FromHwnd"
    r"|\bDwmRegisterThumbnail\b|\bGraphicsCaptureItem\b|\bGraphicsCaptureSession\b|\bIDXGIOutputDuplication\b|\bDuplicateOutput\b"
    r"|\bImageGrab\b|\bdesktopCapturer\b|\bpyautogui\b|\bpyscreenshot\b|\bimport\s[^\n;]*\bmss\b|\bfrom\s+mss\b",
    re.IGNORECASE)
QUICK = re.compile(r"printwindow|getwindowdc|getdc|createdc|createic|fromscreen|fromhwnd|thumbnail|graphicscapture|desktopcapturer|duplicat|imagegrab|pyautogui|pyscreenshot|mss", re.I)
PY_QUOTED = re.compile(r"[\"']" + API + r"[\"']")            # a table of ctypes functions
MARK = re.compile(r"(?:#|//|/\*).*?probe-capture:\s*(\S.*)?")


def comment_start(line, ext):
    """where a whole-line or trailing comment starts; only what is certain (a '#' or '//' after blanks)"""
    s = line.lstrip()
    if ext in (".ps1", ".psm1", ".py", ".sh"):
        lead = () if re.match(r"#\s*define\b", s) else ("#",)   # C code inside a string
    elif ext in (".cmd", ".bat", ".vbs"):
        lead = ("rem ", "::", "'")
    else:
        lead = ("//", "* ")   # "*out = ..." is code
    if s.lower().startswith(lead) or (ext == ".ps1" and s.startswith("//")):   # // = C# inside a here-string
        return 0
    return len(line)


def without_docstrings(text):
    """a Python file with its docstrings (strings that are a whole statement) blanked, lines kept; every
    other string stays, a probe keeps its C# or PowerShell code in one. Not parsable: nothing is blanked."""
    try:
        with warnings.catch_warnings():
            warnings.simplefilter("ignore")
            tree = ast.parse(text)
    except (SyntaxError, ValueError):
        return text
    lines = [x.encode("utf-8") for x in re.split(r"\r\n|\r|\n", text)]
    for node in ast.walk(tree):
        if not (isinstance(node, ast.Expr) and isinstance(node.value, ast.Constant) and isinstance(node.value.value, str)):
            continue
        a, b = node.lineno - 1, node.end_lineno - 1
        head, tail = lines[a][:node.col_offset], lines[b][node.end_col_offset:]
        for i in range(a, b + 1):
            lines[i] = b""
        lines[a] = head
        lines[b] += tail
    return "\n".join(x.decode("utf-8", "replace") for x in lines)


def scan_text(text, ext):
    """[(line number, text)] of the places, [(line number, text)] of marks without a reason"""
    found, bad = [], []
    if not QUICK.search(text):   # most files
        return found, bad
    if ext in (".ps1", ".psm1"):
        text = re.sub(r"(?m)^[ \t]*<#.*?#>", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    elif ext == ".py":
        text = without_docstrings(text)
    for n, line in enumerate(re.split(r"\r\n|\r|\n", text), 1):
        code = line[:comment_start(line, ext)]
        hits = len(FORBIDDEN.findall(code)) + (len(PY_QUOTED.findall(code)) if ext == ".py" else 0)
        if not hits:
            continue
        m = MARK.search(line)
        if m:
            if not m.group(1):
                bad.append((n, line.strip()))
            continue
        found += [(n, line.strip())] * hits
    return found, bad


def loaded_names(text):
    """file names (.ps1, lower case) a PowerShell script dot-sources, also through a variable"""
    names = set()
    for m in re.finditer(r"(?m)(?:^|[;{(])[ \t]*\.[ \t]+([^\n;}]*)", text):
        what = m.group(1)
        for var in re.findall(r"\$(\w+)", what):
            what += " ".join(re.findall(r"(?im)\$" + var + r"\b[ \t]*=[ \t]*([^\n]*)", text))
        names.update(x.lower() for x in re.findall(r"[\w.-]+\.ps1", what))
    return names


def not_loaded(texts):
    """PowerShell scripts that name the helper and load it neither themselves nor through a library that does"""
    code = {rel: re.sub(r"(?m)^[ \t]*#.*$", "", re.sub(r"(?ms)^[ \t]*<#.*?#>", lambda m: "\n" * m.group(0).count("\n"), t)) for rel, t in texts.items()}
    loads = {rel: loaded_names(t) for rel, t in code.items()}
    where = {}
    for rel in texts:
        where.setdefault(os.path.basename(rel).lower(), []).append(rel.replace(os.sep, "/"))
    good, more = set(), True

    def loaded(rel):
        here = os.path.dirname(rel.replace(os.sep, "/"))
        for name in loads[rel]:
            files = where.get(name, [])
            beside = [f for f in files if os.path.dirname(f) == here]   # two libraries of one name: the nearer one
            if name == "probe_capture.ps1" or any(f in good for f in beside or files):
                return True
        return False

    while more:   # libraries that load a library
        new = {rel.replace(os.sep, "/") for rel in loads if loaded(rel)} - good
        good, more = good | new, bool(new)
    res = []
    for rel, t in sorted(code.items()):
        m = re.search(r"\[TcProbeCapture\]|\bSave-ProbeCapture\b", t)
        if m and rel.replace(os.sep, "/") not in good:
            res.append("%s:%d: uses the shared helper but does not load tools\\probe_capture.ps1" % (rel, t.count("\n", 0, m.start()) + 1))
    return res


def scan_tree(root):
    res, bad, texts = {}, [], {}
    for d in DIRS:
        for base, dirs, files in os.walk(os.path.join(root, d)):
            dirs[:] = [x for x in dirs if x not in SKIP_DIRS and (d == "specs" or x not in SKIP_OUTPUT)]
            for f in files:
                ext = os.path.splitext(f)[1].lower()
                if ext not in EXTS:
                    continue
                full = os.path.join(base, f)
                rel = os.path.relpath(full, root).replace(os.sep, "/")
                if rel in OWN:
                    continue
                with open(full, "rb") as fh:
                    raw = fh.read()
                enc = "utf-16" if raw[:2] in (b"\xff\xfe", b"\xfe\xff") else "utf-8-sig"
                text = raw.decode(enc, "replace")
                if ext in (".ps1", ".psm1"):
                    texts[rel] = text
                places, marks = scan_text(text, ext)
                if places:
                    res[rel] = places
                bad += ["%s:%d: 'probe-capture:' without a reason" % (rel, n) for n, _ in marks]
    return res, bad + not_loaded(texts)


def read_list(root):
    entries, bad = {}, []
    path = os.path.join(root, *LIST_REL.split("/"))
    if not os.path.isfile(path):
        return entries, ["%s is missing" % LIST_REL]
    with open(path, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            line = line.rstrip("\r\n")
            if not line or line.startswith("#"):
                continue
            p = line.split("\t")
            if len(p) != 3 or not p[1].isdigit() or not int(p[1]) or not p[2].strip() or p[0] in entries:
                bad.append("%s:%d: not 'file<TAB>number<TAB>reason', or a file listed twice" % (LIST_REL, n))
                continue
            entries[p[0]] = (int(p[1]), p[2])
    return entries, bad


def check(root):
    found, bad = scan_tree(root)
    listed, errors = read_list(root)
    out = errors + bad
    for rel in sorted(found):
        places = found[rel]
        if rel not in listed:
            out += ["%s:%d: takes a picture itself - use tools\\probe_capture.ps1: %s" % (rel, n, t[:120]) for n, t in places]
        elif len(places) > listed[rel][0]:
            out.append("%s: %d places that can take a picture, the list allows %d - use tools\\probe_capture.ps1 for the new one" % (rel, len(places), listed[rel][0]))
    for rel in sorted(listed):
        n = len(found.get(rel, ()))
        if n < listed[rel][0]:
            out.append("%s: %d places, the list says %d - run: python tools/check_probe_captures.py --drop-stale" % (rel, n, listed[rel][0]))
    return out, found, listed


def drop_stale(root):
    found, _ = scan_tree(root)
    path = os.path.join(root, *LIST_REL.split("/"))
    with open(path, encoding="utf-8") as f:
        lines = f.read().splitlines()
    out = []
    for line in lines:
        p = line.split("\t")
        if not line.startswith("#") and len(p) == 3 and p[1].isdigit():
            n = len(found.get(p[0], ()))
            if not n:
                continue
            p[1] = str(min(n, int(p[1])))
            line = "\t".join(p)
        out.append(line)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out) + "\n")


def frame_colours(path):
    """the most colours found along one of the four edges, per 100 pixels of it"""
    from PIL import Image
    im = Image.open(path).convert("RGB")
    w, h = im.size
    if w < 40 or h < 40:
        return 0
    worst = 0
    for box in ((0, 0, w, 4), (0, h - 4, w, h), (0, 0, 4, h), (w - 4, 0, w, h)):
        part = im.crop(box)
        colours = part.getcolors(part.size[0] * part.size[1])
        worst = max(worst, len(colours) * 100 // max(part.size))
    return worst


def images(paths):
    files = []
    for p in paths:
        if os.path.isdir(p):
            files += [os.path.join(b, f) for b, _, fs in os.walk(p) for f in fs if f.lower().endswith((".png", ".bmp", ".jpg", ".jpeg", ".gif"))]
        elif os.path.isfile(p):
            files.append(p)
        else:
            print("%s: no such file" % p)
            return 2
    hits = 0
    for f in sorted(files):
        c = frame_colours(f)
        if c >= 25:
            hits += 1
            print("%s: the edge holds %d colours per 100 pixels - look at it" % (f, c))
    print("%d pictures, %d to look at" % (len(files), hits))
    return 1 if hits else 0


def main(argv):
    if "-h" in argv or "--help" in argv:
        print(__doc__)
        return 0
    if argv[:1] == ["--images"] and len(argv) > 1:
        return images(argv[1:])
    if argv == ["--list"]:
        for rel, places in sorted(scan_tree(ROOT)[0].items()):
            for n, t in places:
                print("%s:%d: %s" % (rel, n, t[:160]))
        return 0
    if argv == ["--drop-stale"]:
        drop_stale(ROOT)
        return 0
    if argv:
        print("unknown argument; see --help")
        return 2
    out, found, listed = check(ROOT)
    for line in out:
        print(line)
    print("Probe captures: %d finding(s); %d old scripts listed, %d places" % (len(out), len(listed), sum(v[0] for v in listed.values())))
    return 1 if out else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
