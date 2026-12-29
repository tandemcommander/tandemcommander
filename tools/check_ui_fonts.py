#!/usr/bin/env python3
r"""Interface font check (feature 570): Segoe UI everywhere, as large as the text size of Windows, up to 150 %.

Refused in the core, in the shipped plug-ins and in the two self-extractors:

  old face       an old interface face in a text literal: Tahoma, MS Shell Dlg, Microsoft Sans Serif, ...
  stock font     GetStockObject(DEFAULT_GUI_FONT / SYSTEM_FONT / ANSI_VAR_FONT / DEVICE_DEFAULT_FONT): not Segoe UI,
                 does not follow the scaling nor the text size    -> SalUiFallbackFont(dpi), or WM_GETFONT of the dialog
  font of        SPI_GETNONCLIENTMETRICS, SPI_GETICONTITLELOGFONT, SPI_GETICONMETRICS, GetThemeSysFont: they know no
  Windows        maximum                                          -> SalDpiGet... (core), SalUiGetNonClientMetricsW
  dialog         DialogBoxParam, CreateDialogParam, ... from a resource: the text of the template stays at 100 %
                                                                  -> CDialog, SalDialogBoxParamU8, CSalUiTemplate
  template in    DialogBoxIndirectParam, CreateDialogIndirectParam, ... with anything but the template of a
  memory         CSalUiTemplate of this file (dlg.Get()) or of the self-extractors (SelfExtrTemplate): nobody chose its
                 text size; the same for a page of a property sheet from memory (PSP_DLGINDIRECT, always to be marked)
  template       a DIALOG of an .rc / .rc2 / .dlg file without the line  FONT 9, "Segoe UI", 400, 0, 0x1  (other
                 points: 8 and 10 would not follow the rule of src/common/saluitext.h)

A place that must stay is marked on its line or in the comment before it:  // ui font: <reason of at least three words>
A mark that guards nothing is a finding. Fixed-width fonts (Consolas) and fonts the user chose are not concerned.
Not seen: a face name put together at run time, and a font read from a window of somebody else.

Left out: vendored code, tools that are not shipped, the uninstaller, and plug-ins that are off in plugins.cfg.

Usage: python tools/check_ui_fonts.py [--root DIR] [--list]    exit 0 = nothing found, 1 = findings
Tests: python tools/test_check_ui_fonts.py
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_dll_loads import disabled, read  # noqa: E402
from check_plugin_services import strip  # noqa: E402  (comments and literals become spaces)

CODE = {".cpp", ".h", ".c", ".cc", ".cxx", ".hpp", ".inc", ".inl"}
TEMPLATES = {".rc", ".rc2", ".dlg"}
SKIP = ("common/dep/", "translator/", "tserver/", "salopen/", "setup/", "reglib/src/tester.cpp", "saltests/",
        "plugins/7zip/7za/", "plugins/pictview/exif/", "plugins/pictview/pvenvelope.cpp", "plugins/zip/zip2sfx/",
        "plugins/zip/sfxmake/", "plugins/portables/wtl/")
#: The rule itself reads the fonts of Windows and puts the limit on them.
RULE = ("common/saluifont.h", "common/saluistub.h", "saldpi.cpp")
FACE = re.compile(r'^(?:L|u8)?"(?:Tahoma|MS Shell Dlg(?: 2)?|(?:Microsoft|MS) Sans Serif|MS UI Gothic|Helv(?:etica)?|Arial|Verdana)"$', re.I)
LITERAL = re.compile(r'(?:\bL|\bu8)?"(?:[^"\\\n]|\\.)*"')
STOCK = re.compile(r"\b(?:DEFAULT_GUI_FONT|SYSTEM_FONT|ANSI_VAR_FONT|DEVICE_DEFAULT_FONT)\b")
WINDOWS = re.compile(r"\bSPI_GET(?:NONCLIENTMETRICS|ICONTITLELOGFONT|ICONMETRICS)\b|\bGetThemeSysFont\s*\(")
DIALOG = re.compile(r"\b(?:DialogBox|CreateDialog)(?:Param)?(?:[AW]|U8)?\s*\(")
#: The template must come from the rule: its argument says so (a CSalUiTemplate of the same file, or that of a stub).
INDIRECT = re.compile(r"\b(?:DialogBox|CreateDialog)Indirect(?:Param)?[AW]?\s*\((?![^;]*?\b(?:SelfExtrTemplate|SalUiStubTemplate)\s*\()|\bPSP_DLGINDIRECT\b")
GET = re.compile(r"[^;]*?\b(\w+)\s*\.\s*Get\s*\(\s*\)")
OURS = re.compile(r"\bCSalUiTemplate\s+(\w+)")
DEFINE = re.compile(r"^\s*#\s*(?:define|undef|ifn?def|if|elif)\b")
MARK = re.compile(r"//.*?\bui font:\s*(.*)")
TEMPLATE = re.compile(r"^[ \t]*(\w+)[ \t]+DIALOG(EX)?\b", re.M)
FONT = re.compile(r'^[ \t]*FONT[ \t]+(\d+)[ \t]*,[ \t]*"([^"]*)"[ \t]*(?:,[ \t]*(\d+)[ \t]*,[ \t]*(\d+)[ \t]*(?:,[ \t]*(\w+))?)?', re.M)
GOOD = ("9", "Segoe UI", "400", "0", "0x1")


def code_places(text, rel):
    """[(line from 0, what)] of the places in C++ code"""
    code, out = strip(text), []
    ours = set(OURS.findall(code))
    for m in LITERAL.finditer(text):
        if FACE.match(m[0]) and not in_comment(text, m.start()):
            out.append((text.count("\n", 0, m.start()), "an old interface face: %s" % m[0]))
    for what, rule in ((STOCK, "a stock font (SalUiFallbackFont, or WM_GETFONT of the dialog)"),
                       (WINDOWS, "the fonts of Windows without the maximum (SalDpiGetNonClientMetrics, SalUiGetNonClientMetricsW)"),
                       (DIALOG, "a dialog of a fixed text size (CDialog, SalDialogBoxParamU8, CSalUiTemplate)"),
                       (INDIRECT, "a dialog from a template in memory nobody gave the text size (CSalUiTemplate)")):
        if what is WINDOWS and rel.lower() in RULE:
            continue
        for m in what.finditer(code):
            line = code.count("\n", 0, m.start())
            if what is INDIRECT and m[0].endswith("("):
                get = GET.match(code, m.end())
                if get and get[1] in ours:
                    continue
            if not DEFINE.match(code.split("\n")[line]):
                out.append((line, "%s: %s" % (rule, m[0].rstrip("( "))))
    return sorted(out)


def in_comment(text, at):
    """is the literal at 'at' a part of a comment? (strip() blanks both)"""
    line = text.rfind("\n", 0, at) + 1
    before = LITERAL.sub(lambda m: " " * len(m[0]), text[line:at])
    if "//" in before or before.lstrip().startswith("*"):
        return True
    return text.rfind("/*", 0, at) > text.rfind("*/", 0, at)


def template_places(text):
    """[(line from 0, what)] of the dialog templates that are not in the interface font"""
    code = re.sub(r'"(?:[^"\n]|"")*"|/\*.*?\*/|//[^\n]*',
                  lambda m: m[0] if m[0][0] == '"' else re.sub(r"[^\n]", " ", m[0]), text, flags=re.S)
    heads, out = list(TEMPLATE.finditer(code)), []
    for m, after in zip(heads, heads[1:] + [None]):
        body = code[m.end():after.start() if after else len(code)]
        begin = re.search(r"^[ \t]*(?:BEGIN|\{)", body, re.M)
        font = FONT.search(body[:begin.start()] if begin else body)
        line = code.count("\n", 0, m.start())
        if m[2] is None:
            out.append((line, "%s: DIALOG, not DIALOGEX: the font has no character set" % m[1]))
        elif font is None:
            out.append((line, "%s: the template names no font" % m[1]))
        elif font.groups() != GOOD:
            out.append((line, '%s: %s - the interface font is  FONT 9, "Segoe UI", 400, 0, 0x1' % (m[1], font[0].strip())))
    return out


def scan(text, rel):
    """[(line from 1, what, reason or None)], [(line, what)] of bad marks"""
    text = text.replace("\r\n", "\n")
    lines = text.split("\n")
    marks = {n: m.group(1).strip() for n, l in enumerate(lines) for m in [MARK.search(l)] if m}
    template = Path(rel).suffix.lower() in TEMPLATES
    places = template_places(text) if template else code_places(text, rel)
    if not places and not marks:
        return [], []
    blank = strip(text).split("\n")
    used, found, bad = set(), [], []
    for n, what in places:
        k = n
        while k not in marks and k > 0 and k > n - 6 and not blank[k - 1].strip():
            k -= 1  # up through the comment before the place
        reason = marks.get(k)
        if reason is not None and k not in used and len(reason.split()) < 3:
            bad.append((k + 1, "the mark needs a reason of at least three words"))
        if reason is not None:
            used.add(k)
        found.append((n + 1, what, reason))
    bad += [(n + 1, "the mark guards nothing (no place of an interface font here)") for n in marks if n not in used]
    return found, sorted(bad)


def check(root, show=False):
    src, off = root / "src", disabled(root)
    findings = marked = count = 0
    for path in sorted(src.rglob("*")):
        rel = path.relative_to(src).as_posix()
        if path.suffix.lower() not in CODE | TEMPLATES or rel.lower().startswith(SKIP + off) or not path.is_file():
            continue
        count += 1
        found, bad = scan(read(path), rel)
        for line, what, reason in found:
            if reason is None:
                findings += 1
                print("src/%s:%d: %s - or mark it // ui font: <reason>" % (rel, line, what))
            else:
                marked += 1
                if show:
                    print("src/%s:%d: marked - %s (%s)" % (rel, line, what, reason))
        for line, what in bad:
            findings += 1
            print("src/%s:%d: %s" % (rel, line, what))
    return findings, marked, count


def main():
    args = sys.argv[1:]
    if "--help" in args or "-h" in args:
        print(__doc__)
        return 0
    root = Path(__file__).resolve().parent.parent
    if "--root" in args and args.index("--root") + 1 < len(args):
        i = args.index("--root")
        root = Path(args[i + 1])
        del args[i:i + 2]
    if [a for a in args if a != "--list"]:
        print("unknown argument; see --help")
        return 2
    findings, marked, count = check(root, "--list" in args)
    if count == 0:
        print("no source files found below %s" % (root / "src"))
        findings += 1
    print("check_ui_fonts: %d marked place(s) in %d files (feature 570)" % (marked, count))
    print("check_ui_fonts TOTAL: %d" % findings)
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
