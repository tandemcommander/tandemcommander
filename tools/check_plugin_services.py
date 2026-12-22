#!/usr/bin/env python3
"""Plug-in services check (feature 527): no plug-in of the tree calls a service of the program that has a
UTF-8 or UTF-16 replacement.

The plug-in interface keeps the old services with texts in the code page for plug-ins built earlier
(interface 112, specs/527-plugin-utf8-services/contracts/plugin-api-112.md). The plug-ins of the tree -
shipped, switched off and sample ones - use the new ones; build.cmd runs this check and fails.

What is reported, in every .cpp / .h / .inc / .rh of src/plugins (comments and strings are not code):
  - a call through '->' or '.' of a replaced service (REPLACED below);
  - SetProgress / SetProgress2 with a text (the last argument is not NULL);
  - CopyTextToClipboard without the mark  // code-page content: <reason>  on its line or the line before:
    the content of a file in a code page keeps its bytes this way, any other text goes through
    CopyTextToClipboardW.
A class of a plug-in may have a method with the same name; those places are in OWN with the reason.

Usage: python tools/check_plugin_services.py               check the tree; exit 0 = nothing found, 1 = findings
       python tools/check_plugin_services.py --self-test   check the rules on built-in examples
       python tools/check_plugin_services.py --help        this text
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPLACED = {
    "GetTargetDirectory": "GetTargetDirectoryU8",
    "SafeGetOpenFileName": "SafeGetOpenFileNameW (or SplGetFileNameU8)",
    "SafeGetSaveFileName": "SafeGetSaveFileNameW (or SplGetFileNameU8)",
    "PrintDiskSize": "PrintDiskSizeU8",
    "PrintTimeLeft": "PrintTimeLeftU8",
    "ExpandPluralFilesDirs": "ExpandPluralFilesDirsU8",
    "ExpandPluralBytesFilesDirs": "ExpandPluralBytesFilesDirsU8",
    "EnumConversionTables": "EnumConversionTablesU8",
    "GetConversionTable": "GetConversionTableU8",
    "GetWindowsCodePage": "GetWindowsCodePageU8",
    "RecognizeFileType": "RecognizeFileTypeU8",
    "EnumInstalledModules": "EnumInstalledModulesU8",
    "EnumSalamanderCommands": "EnumSalamanderCommandsU8",
    "GetSalamanderCommand": "GetSalamanderCommandU8",
    "GetGFNErrorText": "GetGFNErrorTextU8",
    "GetMenuItemHotKey": "GetMenuItemHotKeyU8",
    "GetLastErrorText": "GetLastErrorTextU8",
}
PROGRESS = {"SetProgress": "SetProgressU8", "SetProgress2": "SetProgress2U8"}
CLIPBOARD = "CopyTextToClipboard"
MARK = "code-page content:"
CALL = re.compile(r"(?:->|\.)\s*(%s)\s*\(" % "|".join([*REPLACED, *PROGRESS, CLIPBOARD]))
# the program's own object: never an exception of OWN
PROGRAM = re.compile(r"\b(?:SalamanderGeneral|SalGeneral|SG)\s*$")
SUFFIXES = {".cpp", ".h", ".inc", ".rh", ".hpp", ".c"}
# (path below src/plugins, name): why the method is not the program's service
OWN = {
    ("sftp/fs.cpp", "GetLastErrorText"): "CSFTPSession: the text of the session's last error, UTF-8",
    ("sftp/operats.cpp", "GetLastErrorText"): "CSFTPSession: the text of the session's last error, UTF-8",
    ("undelete/library/exfat.h", "SetProgress"): "CSnapshotProgressDlg: a number only",
    ("undelete/library/fat.h", "SetProgress"): "CSnapshotProgressDlg: a number only",
    ("undelete/library/ntfs.h", "SetProgress"): "CSnapshotProgressDlg: a number only",
    ("pictview/render1.cpp", "SetProgress"): "CViewerWindow: a number only",
    ("pictview/saveas.cpp", "SetProgress"): "CViewerWindow: a number only",
}


def strip(text):
    """comments and string / character literals become spaces; the length and the lines stay"""
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        two = text[i:i + 2]
        if two == "//":
            j = text.find("\n", i)
            j = n if j < 0 else j
            while j < n and text[j - 1] == "\\":  # a continued line comment
                j = text.find("\n", j + 1)
                j = n if j < 0 else j
        elif two == "/*":
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
        elif c == 'R' and text[i:i + 2] == 'R"' and (i == 0 or not (text[i - 1].isalnum() or text[i - 1] == "_")):
            k = text.find("(", i)
            j = text.find(")" + text[i + 2:k] + '"', k)
            j = n if j < 0 else j + (k - i - 2) + 2
        elif c == '"' or c == "'" and not (i > 0 and text[i - 1].isalnum()):
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            j = min(n, j + 1)
            if text[j - 1] == "\n":
                j -= 1
        else:
            out.append(c)
            i += 1
            continue
        out.append("".join("\n" if x == "\n" else " " for x in text[i:j]))
        i = j
    return "".join(out)


def last_argument(code, start):
    """the text of the last argument of the call whose '(' is before 'start'; None = no end found"""
    depth = 0
    beg = start
    for i in range(start, len(code)):
        c = code[i]
        if c in "([{":
            depth += 1
        elif c in ")]}":
            if depth == 0:
                return code[beg:i].strip()
            depth -= 1
        elif c == "," and depth == 0:
            beg = i + 1
    return None


def scan(text, rel):
    code = strip(text)
    lines = text.split("\n")
    found = []
    for m in CALL.finditer(code):
        name = m.group(1)
        line = code.count("\n", 0, m.start(1))
        if (rel, name) in OWN and not PROGRAM.search(code, 0, m.start()):
            continue
        if name in PROGRESS:
            if last_argument(code, m.end()) in ("NULL", "nullptr"):
                continue
            new = PROGRESS[name]
        elif name == CLIPBOARD:
            near = lines[line] + "\n" + (lines[line - 1] if line > 0 else "")
            k = near.find(MARK)
            if k >= 0 and near[k + len(MARK):].split("\n")[0].strip():
                continue
            new = "CopyTextToClipboardW, or the mark // code-page content: <reason>"
        else:
            new = REPLACED[name]
        found.append((line + 1, name, new))
    return found


def self_test():
    cases = [
        ("a->PrintDiskSize(b, s, 0);", 1), ("a->PrintDiskSizeU8(b, 5, s, 0);", 0), ("PrintDiskSize(b);", 0),
        ("SG\n  ->\n PrintTimeLeft (b, s);", 1), ("// a->PrintDiskSize(b);", 0), ("/* a->PrintDiskSize(b); */", 0),
        ('x = "a->PrintDiskSize(b)";', 0), ("a.GetConversionTable(NULL, t, n);", 1),
        ("p->SetProgress(5, NULL);", 0), ("p->SetProgress(f(1, 2), text);", 1), ("p->SetProgress2(a, b,\n NULL);", 0),
        ("p->SetProgress2(a, b, LoadStr(5));", 1), ("p->SetProgressU8(5, text);", 0),
        ("a->CopyTextToClipboard(t, -1);", 1), ("a->CopyTextToClipboardW(t, -1);", 0),
        ("a->CopyTextToClipboard(t, -1); // code-page content: hex view", 0),
        ("// code-page content: a cell\na->CopyTextToClipboard(t, -1);", 0),
        ("a->CopyTextToClipboard(t, -1); // code-page content:", 1),
        ("c = '\"'; a->PrintDiskSize(b, s, 0);", 1), ('s = R"x(a->PrintDiskSize(")x"; a->PrintTimeLeft(b);', 1),
        ("n = 1'000; a->PrintDiskSize(b, s, 0);", 1), ('L"\\""; a->PrintDiskSize(b, s, 0); "x"', 1),
        ("// text \\\n a->PrintDiskSize(b);\n a->PrintTimeLeft(b);", 1),
    ]
    own = next(iter(OWN))
    cases_own = [(f"x->{own[1]}(5, a);", 0), (f"SalamanderGeneral->{own[1]}(5, a);", 1)]
    bad = [(t, want, scan(t, own[0])) for t, want in cases_own if len(scan(t, own[0])) != want]
    bad += [(t, want, scan(t, "x")) for t, want in cases if len(scan(t, "x")) != want]
    for x in bad:
        print("FAIL", x)
    print(f"self-test: {len(cases) + len(cases_own)} cases, {len(bad)} failed")
    return 1 if bad else 0


def main():
    if "--help" in sys.argv or "-h" in sys.argv:
        print(__doc__)
        return 0
    if "--self-test" in sys.argv:
        return self_test()
    base = ROOT / "src" / "plugins"
    total = files = 0
    used = set()
    for p in sorted(base.rglob("*")):
        if p.suffix.lower() not in SUFFIXES or not p.is_file():
            continue
        rel = p.relative_to(base).as_posix()
        text = p.read_bytes().decode("utf-8-sig", errors="replace").replace("\r\n", "\n")
        files += 1
        for r, name in OWN:
            if r == rel and re.search(r"\b%s\b" % name, text):
                used.add((r, name))
        for line, name, new in scan(text, rel):
            print(f"src/plugins/{rel}:{line}: {name} is kept for older plug-ins - use {new}")
            total += 1
    for r in sorted(set(OWN) - used):
        print(f"tools/check_plugin_services.py: the exception {r} is not needed any more")
        total += 1
    print(f"TOTAL: {total} finding(s) in {files} files")
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main())
