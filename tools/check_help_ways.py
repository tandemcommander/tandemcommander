#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Pavel Stupka
# SPDX-License-Identifier: GPL-2.0-or-later
r"""Feature 548: nothing in the program or its plug-ins leads to a manual - the product ships none.

The build fails (exit 1) when a source of src/ brings such a way back:
  resources (.rc .rc2 .dlg)
    * a button with the id IDHELP or the caption "Help" (any access key, dots, a hidden button too)
    * a menu item or a text with the key F1 or Shift+F1 ("...\tF1")
    * an accelerator VK_F1 without Ctrl and Alt
  code (.cpp .h .c .cc .cxx .hpp .inc .rh .rh2; comments and texts are not code)
    * a call of the help services: OpenHtmlHelp, OpenHtmlHelpForSalamander, SetHelpFileName, SetupWinLibHelp,
      OpenPluginHelpFile, HtmlHelp, HtmlHelpA / W, WinHelp, WinHelpA / W
    * a Help button: IDHELP, PSH_HASHELP, PSP_HASHELP, MSGBOXEX_HELP, MB_HELP, OFN_SHOWHELP, CC_SHOWHELP,
      CF_SHOWHELP, FR_SHOWHELP, PD_SHOWHELP, PSD_SHOWHELP
A place that has to stay carries  // help way: <reason>  on its line or the line before; the reason is required.
The plug-in interface and the source library of plug-ins declare and implement these names for plug-ins
that bring their own help file (specs/548-remove-help-buttons/contracts/help-services.md): INTERFACE below.
Not looked at: vendored code and the tools of src/ that are not part of the product (SKIP below).
Not seen: a button made by code with a text from the string table, a name put together at run time.

Usage: python tools/check_help_ways.py          check; exit 1 on a finding, last line TOTAL: <n>
       python tools/check_help_ways.py --list   also every marked place with its reason
       python tools/check_help_ways.py --help   this text
Tests: python tools/test_check_help_ways.py
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_plugin_services import strip  # noqa: E402  (comments and literals become spaces)

ROOT = Path(__file__).resolve().parent.parent
RESOURCES = {".rc", ".rc2", ".dlg"}
CODE = {".cpp", ".h", ".c", ".cc", ".cxx", ".hpp", ".inc", ".rh", ".rh2"}
INTERFACE = {  # path below src/: why the whole file may name the help services
    "common/salnocpcalls.h": "the list of refused code-page functions (520)",
    "plugins/shared/htmlhelp.h": "the header of Microsoft HTML Help",
    "plugins/shared/spl_gen.h": "the plug-in interface: append-only",
    "plugins/shared/spl_menu.h": "the plug-in interface: append-only",
    "plugins/shared/winliblt.cpp": "the source library of plug-ins",
    "plugins/shared/winliblt.h": "the source library of plug-ins",
}
SKIP = (  # below src/: vendored code, tools that are not part of the product
    "common/dep/", "translator/", "tserver/", "salopen/", "plugins/unchm/chmlib/", "plugins/pictview/exif/",
    "plugins/7zip/7za/", "plugins/unrar/unrar/", "plugins/zip/zip2sfx/",
)
MARK = "help way:"
CALLS = re.compile(r"\b(OpenHtmlHelp(?:ForSalamander)?|SetHelpFileName|SetupWinLibHelp|OpenPluginHelpFile"
                   r"|HtmlHelp[AW]?|WinHelp[AW]?)\s*\(")
FLAGS = re.compile(r"\b(IDHELP|PS[HP]_HASHELP|MSGBOXEX_HELP|MB_HELP|(?:OFN|CC|CF|FR|PD|PSD)_(?:SHOW|ENABLE)?HELP)\b")
RC_STRING = r'"((?:[^"]|"")*)"'
RC_BUTTON = re.compile(r"^\s*(?:DEF|AUTO)?(?:PUSHBUTTON|PUSHBOX)\s+" + RC_STRING + r"\s*,\s*(\w+)", re.I)
RC_CONTROL = re.compile(r"^\s*CONTROL\s+" + RC_STRING + r'\s*,\s*(\w+)\s*,\s*"?(\w+)"?', re.I)
RC_HELP_ID = re.compile(r"\bIDHELP\b")
RC_F1 = re.compile(r'\\t\s*(?:Shift\s*\+\s*)?F1\s*"', re.I)
RC_ACCEL = re.compile(r"^\s*(?:VK_F1|0x70|112)\s*,\s*\w+\s*(?:,\s*(.*))?$", re.I)
CAPTION = re.compile(r"help(?:\.{3}|…)?", re.I)


def is_help_caption(text):
    return CAPTION.fullmatch(text.replace("&", "").split("\\t")[0].strip()) is not None


def rc_code(text):
    """the lines of a resource file without comments; texts stay"""
    out = []
    block = False
    for line in text.split("\n"):
        res = ""
        i = 0
        quoted = False
        while i < len(line):
            two = line[i:i + 2]
            if block:
                if two == "*/":
                    block = False
                    i += 2
                else:
                    i += 1
                continue
            if line[i] == '"':
                quoted = not quoted
            elif not quoted and two == "//":
                break
            elif not quoted and two == "/*":
                block = True
                i += 2
                continue
            res += line[i]
            i += 1
        out.append(res.rstrip("\r"))
    return out


def join_controls(lines):
    """(line number, statement): a statement of a dialog that goes on on the next line is joined to its first"""
    i = 0
    while i < len(lines):
        first = i
        text = lines[i]
        while text.rstrip().endswith(",") and i + 1 < len(lines):
            i += 1
            text = text.rstrip() + " " + lines[i].strip()
        yield first, text
        i += 1


def scan_resource(text):
    found = []
    for n, line in join_controls(rc_code(text)):
        button = RC_BUTTON.match(line)
        control = RC_CONTROL.match(line)
        if button and (button.group(2) == "IDHELP" or button.group(2) == "9" or is_help_caption(button.group(1))):
            found.append((n, "a Help button"))
        elif control and (control.group(2) == "IDHELP"
                          or control.group(3).lower() == "button" and is_help_caption(control.group(1))):
            found.append((n, "a Help button"))
        elif RC_HELP_ID.search(re.sub(RC_STRING, '""', line)):
            found.append((n, "the id of a Help button (IDHELP)"))
        if RC_F1.search(line):
            found.append((n, "a command with the key F1"))
        accel = RC_ACCEL.match(line)
        if accel and not re.search(r"\b(CONTROL|ALT)\b", accel.group(1) or "", re.I):
            found.append((n, "an accelerator for F1"))
    return found


def scan_code(text):
    code = strip(text)
    found = []
    for rule, what in ((CALLS, "a help service"), (FLAGS, "a Help button")):
        for m in rule.finditer(code):
            found.append((code.count("\n", 0, m.start(1)), "%s: %s" % (what, m.group(1))))
    return sorted(set(found))


def reason_of(lines, n):
    for k in (n, n - 1):
        if 0 <= k < len(lines):
            m = re.search(r"(?://|/\*).*?" + re.escape(MARK) + r"\s*(\S.*)", lines[k])
            if m:
                return m.group(1).strip()
    return None


def scan(text, name):
    """(line from 1, what, reason or None) of a file"""
    text = text.replace("\r\n", "\n")
    lines = text.split("\n")
    found = scan_resource(text) if Path(name).suffix.lower() in RESOURCES else scan_code(text)
    return [(n + 1, what, reason_of(lines, n)) for n, what in found]


def files(root):
    src = root / "src"
    for path in sorted(src.rglob("*")):
        rel = path.relative_to(src).as_posix()
        if path.suffix.lower() not in RESOURCES | CODE or rel.lower().startswith(SKIP) or rel in INTERFACE:
            continue
        if path.is_file():
            yield path, rel


def read(path):
    data = path.read_bytes()
    if data[:2] in (b"\xff\xfe", b"\xfe\xff"):
        return data.decode("utf-16", "replace")
    return data.decode("utf-8-sig", "replace")


def check(root, show=False):
    findings = marked = count = 0
    for path, rel in files(root):
        count += 1
        for line, what, reason in scan(read(path), rel):
            if reason:
                marked += 1
                if show:
                    print("src/%s:%d: marked - %s (%s)" % (rel, line, what, reason))
            else:
                findings += 1
                print("src/%s:%d: %s - the product ships no manual; leave it out, or mark a place that has to stay "
                      "// %s <reason>" % (rel, line, what, MARK))
    return findings, marked, count


def main():
    if "--help" in sys.argv[1:] or "-h" in sys.argv[1:]:
        print(__doc__)
        return 0
    if any(a != "--list" for a in sys.argv[1:]):
        print("unknown argument; see --help")
        return 2
    findings, marked, count = check(ROOT, "--list" in sys.argv[1:])
    if count < 500:
        print("only %d files found below src/ - the check looks at the wrong place" % count)
        findings += 1
    print("check_help_ways: TOTAL: %d finding(s), %d marked place(s) in %d files (feature 548)" % (findings, marked, count))
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
