#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Pavel Stupka
# SPDX-License-Identifier: GPL-2.0-or-later
r"""Dark title bar check (feature 552): no window of the program keeps a light title bar in the Dark theme.

Windows draws the title bar, and draws it light unless the window asks for the dark one: ThemeApplyToTopLevel for a plain
window, ThemeApplyToDialog for a dialog (the dialog classes CCommonDialog of the core and CDialog of winliblt call it by
themselves). The check looks at the core and at the shipped plug-ins (the files of tools/check_cp_calls.py):
  * a creation of a window (CreateWindow, CreateWindowEx, SalCreateWindowExU8, Create / CreateEx of the window classes, ...) whose
    style can have a title bar - every style that is not written there as a child or as a popup without a title - needs one of
    the two calls after it in the same function, before the next such window is created;
  * a dialog made with a dialog procedure of its own (DialogBoxParam, CreateDialogParam, SalDialogBoxParamU8, ...) needs one of
    them in that procedure, or in a function of the same file that it calls.
A place that is right without it gets a mark, on its line, in its statement or in the comment before it:
        // title theme: <where it is themed, or why it is never seen; at least three words>
A mark without a reason, or one that guards nothing, is a finding.

Usage: python tools/check_dark_titles.py           check the tree; exit 0 = nothing found, 1 = findings
       python tools/check_dark_titles.py --list    every place with its judgement
       python tools/check_dark_titles.py --help    this text
Tests: python tools/test_check_dark_titles.py
"""
import multiprocessing
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_cp_calls as cp  # noqa: E402
from check_plain_paths import DECL_WORDS, scope_start, split_args  # noqa: E402

THEME_RE = re.compile(r"\bThemeApplyTo(?:TopLevel|Dialog)\s*\(")
# function -> index of the style; 'Create' is CWindow::Create only with its ten arguments (many classes have a Create)
WINDOWS = {"CreateWindow": 2, "CreateWindowEx": 3, "CreateEx": 3, "SalCreateWindowExU8": 3, "MyCreateWindow": 3, "Create": 2}
CREATE_ARGS = 10
# function -> index of the dialog procedure
DIALOGS = {"DialogBox": 3, "DialogBoxParam": 3, "DialogBoxIndirect": 3, "DialogBoxIndirectParam": 3, "CreateDialog": 3,
           "CreateDialogParam": 3, "CreateDialogIndirect": 3, "CreateDialogIndirectParam": 3, "SalDialogBoxParamU8": 3,
           "SalCreateDialogParamU8": 3}
CALL_RE = re.compile(r"(?<!\w)(%s)[AW]?\s*\(" % "|".join(sorted([*WINDOWS, *DIALOGS], key=len, reverse=True)))
TITLED_RE = re.compile(r"\bWS_(?:CAPTION|OVERLAPPEDWINDOW|TILEDWINDOW|POPUPWINDOW|SYSMENU|THICKFRAME|SIZEBOX|DLGFRAME|"
                       r"MINIMIZEBOX|MAXIMIZEBOX)\b")
# functions of another file that a dialog procedure hands every message to: they call ThemeApplyToDialog in WM_INITDIALOG
HELPERS = {"ZIPThemeDlgMsg", "SFTPThemeDlgMsg"}
# the dialog classes that theme themselves (CCommonDialog of the core, CDialog of winliblt)
CLASS_PROC = "CDialog::CDialogProc"
MARK_RE = re.compile(r"title theme:\s*(.*?)\s*$")
# the wrappers themselves: they hand on the caller's style or procedure
WRAPPERS = {"src/common/winlib.cpp", "src/common/winlib.h", "src/common/saltextu8.h", "src/plugins/shared/winliblt.cpp",
            "src/plugins/shared/winliblt.h", "src/plugins/diskmap/DiskMap/GUI.CWindow.h"}
# other programs of the repository, not windows of the product
SKIP = ("src/common/dep/",)


def matching_brace(code, start):
    depth = 0
    for i in range(start, len(code)):
        if code[i] == "{":
            depth += 1
        elif code[i] == "}":
            depth -= 1
            if depth == 0:
                return i
    return len(code)


def rest_of_function(code, pos):
    """the code from 'pos' to the end of the function around it"""
    beg = scope_start(code, pos)
    brace = code.find("{", beg, pos)
    return "" if brace < 0 else code[pos:matching_brace(code, brace) + 1]


def body_of(code, name):
    """the body of the function 'name' defined in this file, or None"""
    for m in re.finditer(r"(?<![\w.>])%s\s*\(" % re.escape(name), code):
        args, end = split_args(code, m.end())
        if args is None:
            continue
        rest = re.match(r"\s*(?:const\b|noexcept\b|override\b|\s)*\{", code[end + 1:])
        if rest and not re.search(r"\b(?:if|while|for|switch)\s*\(?\s*$", code[:m.start()]):
            brace = end + rest.end()
            return code[brace:matching_brace(code, brace) + 1]
    return None


def themed(code, body, depth=2):
    if body is None:
        return False
    if THEME_RE.search(body):
        return True
    if depth == 0:
        return False
    for name in set(re.findall(r"(?<!\w)([A-Za-z_]\w*)\s*\(", body)):
        if name in HELPERS or themed(code, body_of(code, name), depth - 1):
            return True
    return False


def can_have_title(style):
    """by the text of the style: a child never, a popup only with a title word, everything else yes"""
    if re.search(r"\bWS_CHILD(?:WINDOW)?\b", style):
        return False
    if re.search(r"\bWS_POPUP\b", style):
        return bool(TITLED_RE.search(style))
    return True


def scan(text):
    """[(line, call, judgement or None, mark line or None)], [(line, problem)], {line: reason}"""
    raw = text.split("\n")
    lexed = cp.code_and_strings(text)
    code = "\n".join(c for c, _ in lexed)

    def line_of(pos):
        return code.count("\n", 0, pos)

    marks, problems = {}, []
    for i, line in enumerate(raw):
        m = MARK_RE.search(line)
        if m is None or "//" not in line[:m.start()] or MARK_RE.search(lexed[i][0]) or any(
                "title theme:" in s for s in lexed[i][1]):
            continue
        marks[i] = m.group(1)
        if len(m.group(1).split()) < 3:
            problems.append((i, "the mark needs a reason of at least three words"))
    used, found, places = set(), [], []
    for m in CALL_RE.finditer(code):
        name = m.group(1)
        before = code[:m.start()].rstrip(" \t")
        if code[code.rfind("\n", 0, m.start()) + 1:m.start()].lstrip().startswith("#"):
            continue
        if re.search(r"\w::$", before):
            continue  # the definition of a method, or a call of a base class
        prev = re.search(r"(\w+|[\w>][*&]+)$", before)
        if prev and prev.group(1) not in DECL_WORDS and not before.endswith("&&"):
            continue  # a declaration
        args, end = split_args(code, m.end())
        idx = WINDOWS.get(name, DIALOGS.get(name))
        if args is None or len(args) <= idx or (name == "Create" and len(args) < CREATE_ARGS):
            continue
        titled = (name in WINDOWS and can_have_title(args[idx]) and "HWND_MESSAGE" not in args and
                  not any(a.startswith("TOOLTIPS_CLASS") for a in args))
        places.append((m, name, before, args, end, idx, titled))
    titled_at = [p[0].start() for p in places if p[6]]
    for m, name, before, args, end, idx, titled in places:
        judged = None
        if name in WINDOWS:
            following = next((p for p in titled_at if p > m.start()), len(code))
            if not titled:
                judged = "no title bar"
            elif THEME_RE.search(rest_of_function(code, m.start())[:following - m.start()]):
                judged = "themed here"
        else:
            proc = re.sub(r"^\(\s*(?:DLGPROC|INT_PTR)\s*\)\s*", "", args[idx]).split("::")[-1].strip("& ")
            if CLASS_PROC in args[idx]:
                judged = "themed by the class"
            elif themed(code, body_of(code, proc)):
                judged = "themed in " + proc
        k = max(before.rfind(";"), before.rfind("{"), before.rfind("}")) + 1
        while k < m.start() and code[k].isspace():
            k += 1
        first = min(line_of(k), line_of(m.start()))
        lines = [*range(line_of(end), first - 1, -1)]
        i = first - 1
        while i >= 0 and raw[i].strip().startswith("//"):
            lines.append(i)
            i -= 1
        mark = next((i for i in lines if i in marks), None)
        if judged is None and mark is not None:
            used.add(mark)
        found.append((line_of(m.start()), "%s(%s)" % (name, " ".join(args[idx].split())), judged, mark))
    problems += [(i, "the mark guards nothing (no place here needs it)") for i in marks if i not in used]
    return found, problems, marks


def core_sources(root):
    out = []
    for base in ("src", "src/common"):
        for dirpath, _, names in os.walk(os.path.join(root, base)):
            if base == "src" and os.path.relpath(dirpath, root).replace("\\", "/") != "src":
                break
            out += [os.path.relpath(os.path.join(dirpath, n), root).replace("\\", "/") for n in names]
    return {f for f in out if f.endswith((".cpp", ".h"))}


def sources(root):
    guarded = cp.guarded_projects(root)[0]
    plugins = {f.replace("\\", "/") for f in cp.plugin_scan_files(root, guarded)[0]}
    return sorted(f for f in core_sources(root) | plugins if f.lower().endswith((".cpp", ".h", ".c", ".inc", ".hpp")) and
                  f not in WRAPPERS and not f.startswith(SKIP))


def scan_file(path):
    text = cp.read_text(path)
    return scan(text) if CALL_RE.search(text) or "title theme:" in text else ([], [], {})


def main(argv):
    if "--help" in argv or "-h" in argv:
        print(__doc__)
        return 0
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    files = sources(root)
    with multiprocessing.Pool(min(8, os.cpu_count() or 1)) as pool:
        results = pool.map(scan_file, [os.path.join(root, f) for f in files], chunksize=32)
    total = places = 0
    for rel, (found, problems, marks) in zip(files, results):
        places += len(found)
        for line, call, judged, mark in found:
            open_ = judged is None and mark is None
            total += open_
            if "--list" in argv:
                print("%s:%d: %s: %s" % (rel, line + 1, call, judged or ("NOT THEMED" if open_ else "mark - " + marks[mark])))
            elif open_:
                print("%s:%d: %s: this window has no dark title bar in the Dark theme - call ThemeApplyToTopLevel "
                      "(ThemeApplyToDialog for a dialog), or say why not: // title theme: <reason>" % (rel, line + 1, call))
        for line, what in sorted(problems):
            print("%s:%d: %s" % (rel, line + 1, what))
            total += 1
    if total:
        print("What to do: python tools/check_dark_titles.py --help (feature 552)")
    print("TOTAL: %d finding(s), %d places in %d files" % (total, places, len(files)))
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
