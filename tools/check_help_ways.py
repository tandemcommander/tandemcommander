#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Pavel Stupka
# SPDX-License-Identifier: GPL-2.0-or-later
r"""Feature 548: nothing in the program or its plug-ins leads to a manual - the product ships none.

The build fails (exit 1) when a source of src/ brings such a way back:
  resources (.rc .rc2 .dlg)
    * a button with the id IDHELP or the caption "Help" (any access key, dots, a hidden button too)
    * a menu item or a text with the key F1 or Shift+F1 ("...\tF1"); a menu item "Help", "Help Contents", "Help Index" ...
    * an English text that sends the user to a manual ("see help", "see ... documentation", "press F1"); "Help > ..." is a menu
    * an accelerator VK_F1 without Ctrl and Alt
  code (.cpp .h .c .cc .cxx .hpp .inc .rh .rh2; comments and texts are not code)
    * the help services, called or taken as a pointer: OpenHtmlHelp, OpenHtmlHelpForSalamander, SetHelpFileName, SetupWinLibHelp,
      OpenPluginHelpFile, HtmlHelp, HtmlHelpA / W, WinHelp, WinHelpA / W
    * a text of the code with a help file ("x.chm", "x.hlp") or the name of a help function of Windows
    * a Help button: IDHELP, PSH_HASHELP, PSP_HASHELP, MSGBOXEX_HELP, MB_HELP, OFN_SHOWHELP, CC_SHOWHELP,
      CF_SHOWHELP, FR_SHOWHELP, PD_SHOWHELP, PSD_SHOWHELP
A place that has to stay carries  // help way: <reason>  on its line or the line before; the reason is required.
The plug-in interface and the source library of plug-ins declare and implement these names for plug-ins
that bring their own help file (specs/548-remove-help-buttons/contracts/help-services.md): INTERFACE below.
Not looked at: vendored code and the tools of src/ that are not part of the product (SKIP below).
Not seen: any other button or a menu item made by code with a text from the string table, a name put together at run time, another
wording of a text, the translations (they follow the English texts).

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
                   r"|HtmlHelp[AW]?|WinHelp[AW]?)\b")
FLAGS = re.compile(r"\b(IDHELP|PS[HP]_HASHELP|MSGBOXEX_HELP|MB_HELP|(?:OFN|CC|CF|FR|PD|PSD)_(?:SHOW|ENABLE)?HELP)\b")
LITERAL = re.compile(r"//[^\n]*|/\*.*?\*/|'(?:[^'\\\n]|\\.)*'|" + r'"((?:[^"\\\n]|\\.)*)"', re.S)  # comments first: no literal in them
CHM = re.compile(r"(?<!\*)\.(?:chm|hlp)\b|^HtmlHelp[AW]?$|^WinHelp[AW]?$", re.I)  # a help file (not a mask), or a service by its name
SENDS = re.compile(r"\b(?:see|refer to|consult|look (?:in|into|at|up))\b[^.!?]*\b(?:help|manual|documentation)\b(?!\s*>)"
                   r"|\bpress (?:Shift\s*\+\s*)?F1\b", re.I)
RC_STRING = r'L?"((?:[^"]|"")*)"'
RC_BUTTON = re.compile(r"^\s*(?:DEF|AUTO)?(?:PUSHBUTTON|PUSHBOX)\s+" + RC_STRING + r"\s*,\s*(\w+)", re.I)
RC_CONTROL = re.compile(r"^\s*CONTROL\s+" + RC_STRING + r'\s*,\s*(\w+)\s*,\s*"?(\w+)"?', re.I)
CODE_BUTTON = re.compile(r'(?:"button"|\bWC_BUTTONW?)\s*,\s*(?:L|u8)?"&?H&?e&?l&?p(?:\.{3})?"', re.I)
RC_HELP_ID = re.compile(r"\bIDHELP\b")
RC_F1 = re.compile(r'\\t\s*(?:Shift\s*\+\s*)?F1\s*"', re.I)
RC_ACCEL = re.compile(r"^\s*(?:VK_F1|0x0*70|0*112)\s*,\s*\w+\s*(?:,\s*(.*))?$", re.I)
MENU_HELP = re.compile(r"help(?:\s+(?:contents|index|topics|search)\b.*)?(?:\.{3}|…)?(?:\\t.*)?$", re.I)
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
        if button and (button.group(2) in ("IDHELP", "9") or is_help_caption(button.group(1))):
            found.append((n, "a Help button"))
        elif control and (control.group(2) in ("IDHELP", "9")
                          or control.group(3).lower() in ("button", "wc_button") and is_help_caption(control.group(1))):
            found.append((n, "a Help button"))
        elif RC_HELP_ID.search(re.sub(RC_STRING, '""', line)):
            found.append((n, "the id of a Help button (IDHELP)"))
        texts = re.findall(RC_STRING, line)
        if re.match(r"\s*MENUITEM\b", line) and texts and MENU_HELP.match(texts[0].replace("&", "")):
            found.append((n, "a menu item of the manual"))
        if any(SENDS.search(t) for t in texts):
            found.append((n, "a text that sends the user to a manual"))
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
    comments = [m.span() for m in LITERAL.finditer(text) if m.group(0).startswith(("//", "/*"))]
    for m in CODE_BUTTON.finditer(text):
        if not any(a <= m.start() < b for a, b in comments):
            found.append((text.count("\n", 0, m.start()), "a Help button"))
    for m in LITERAL.finditer(text):
        if m.group(1) and CHM.search(m.group(1)):
            found.append((text.count("\n", 0, m.start()), 'a help file or service in a text: "%s"' % m.group(1)[:60]))
    return sorted(set(found))


def reason_of(lines, n):
    for k in (n, n - 1):
        if 0 <= k < len(lines):
            comments = [m.group(0) for m in LITERAL.finditer(lines[k]) if m.group(0).startswith(("//", "/*"))]
            for comment in comments:
                m = re.search(re.escape(MARK) + r"\s*(\S.*)", re.sub(r"\*/$", "", comment))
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
