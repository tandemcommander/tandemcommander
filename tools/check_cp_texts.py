#!/usr/bin/env python3
"""Code-page text check (feature 546): the core and the shipped plug-ins show and read the texts of the program
as UTF-8 / UTF-16, never through the system code page - a letter the code page does not have becomes another
letter or '?' ("Zmenit" for "Změnit" on a Windows with code page 1252).

The compiler refuses the code-page functions (src/common/salnocptexts.h, C4995). This check refuses what it
cannot see:
  - SendMessage / SendDlgItemMessage / PostMessage ... (without W) with a message that carries a text and has one
    name for both kinds: WM_SETTEXT, WM_GETTEXT, LB_ADDSTRING, CB_ADDSTRING, CB_GETLBTEXT, EM_REPLACESEL, ...
    A number or a string literal in place of the text is allowed.  -> saltextu8.h, or the W function
  - LoadStr() - a text of a language module in the code page - as a function or as the service of the plug-in
    interface.  -> LoadStrU8 / LoadStrW
  - ListView_GetItem, TreeView_GetItem, TabCtrl_GetItem, GetMenuItemInfo ... (without W) that ask for the text: it
    comes in the code page and never equals the UTF-8 text it is compared with.  -> SalListViewGetItemTextU8, or
    the W message
  - the deliberate code-page helpers (SalGetWindowTextCp, SalGetDlgItemTextCp, SalGetWindowTextCpAlloc,
    SalSetWindowTextCp, SalSendDlgItemTextCp, LoadStrCodePage, LoadStrCpBuf) without a reason: they are for
    numbers, stored data in the code page and the services of older plug-ins, not for texts of the program.
  - a control subclassed with a code-page procedure (SetWindowLongPtr GWLP_WNDPROC without W, AttachToWindow): it
    paints its own text through the code page and list boxes, combos and edits lose the letters given to them.
    -> AttachToWindowKeepKind, AttachToControl, the W function
  - a dialog made by a code-page function (DialogBoxParam, CreateDialogParam ... without W): Windows takes its title
    through the code page.  -> SalDialogBoxParamU8, SalCreateDialogParamU8, CDialog, the W function
  - a plain literal with a letter outside ASCII, VERSINFO_COPYRIGHT included: it is compiled in the code page of the
    computer that builds.  -> SAL_U8_LITERAL, L""
An exception is marked on its line or on the line before:   // code-page text: <reason, three words or more>
A mark that marks nothing is a finding too.

Scope: the files check_cp_calls.py scans (the core, the plug-ins on in plugins.cfg with their helpers, the shared
plug-in code); comments and strings are not code.

Usage: python tools/check_cp_texts.py                     check the tree; exit 0 = nothing found, 1 = findings
       python tools/check_cp_texts.py --list              the marked exceptions
       python tools/check_cp_texts.py --self-test         check the rules on built-in examples
       python tools/check_cp_texts.py --negative-control  code-page texts added (in memory) to the core and to
                                                          every shipped plug-in must be found
       python tools/check_cp_texts.py --help              this text
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_cp_calls as calls  # noqa: E402
from check_plugin_services import strip  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

MESSAGES = ("WM_SETTEXT", "WM_GETTEXT", "LB_ADDSTRING", "LB_INSERTSTRING", "LB_FINDSTRING", "LB_FINDSTRINGEXACT",
            "LB_SELECTSTRING", "LB_GETTEXT", "LB_ADDFILE", "CB_ADDSTRING", "CB_INSERTSTRING", "CB_FINDSTRING",
            "CB_FINDSTRINGEXACT", "CB_SELECTSTRING", "CB_GETLBTEXT", "EM_REPLACESEL", "EM_GETLINE")
MESSAGE_RE = re.compile(r"\b(%s)\b" % "|".join(MESSAGES))
SEND_RE = re.compile(r"\b(SendMessage|PostMessage|SendNotifyMessage|SendMessageTimeout|SendMessageCallback|"
                     r"SendDlgItemMessage|DefWindowProc|CallWindowProc|DefDlgProc)(A?)\s*\(")
# the index of the message in the arguments
MESSAGE_ARG = {"SendDlgItemMessage": 2, "CallWindowProc": 2}
LOADSTR_RE = re.compile(r"\bLoadStr\s*\(")
GETITEM_RE = re.compile(r"\b(ListView_GetItem|TreeView_GetItem|TabCtrl_GetItem|Header_GetItem|ListView_GetItemText|"
                        r"LVM_GETITEM|LVM_GETITEMTEXT|TVM_GETITEM|TCM_GETITEM|HDM_GETITEM|TTM_GETTEXT|SB_GETTEXT|"
                        r"GetMenuItemInfo|GetMenuString)(A?)\b")
ALWAYS_TEXT = {"ListView_GetItemText", "LVM_GETITEMTEXT", "TTM_GETTEXT", "SB_GETTEXT", "GetMenuString"}
MASK_RE = re.compile(r"\b(?:\w*[mM]ask)\s*=\s*([^;]*);")
MASK_TEXT_RE = re.compile(r"\b(LVIF_TEXT|TVIF_TEXT|TCIF_TEXT|HDI_TEXT|MIIM_STRING|MIIM_TYPE)\b")
MASK_BACK = 4000  # how far back (characters) the mask of the structure is looked for
HELPER_RE = re.compile(r"\b(SalGetWindowTextCp|SalGetDlgItemTextCp|SalGetWindowTextCpAlloc|SalSetWindowTextCp|"
                       r"SalSendDlgItemTextCp|LoadStrCodePage|LoadStrCpBuf)\s*\(")
PROC_RE = re.compile(r"\bSetWindowLongPtr(A?)\s*\(")
ATTACH_RE = re.compile(r"\bAttachToWindow\s*\(")
DIALOG_RE = re.compile(r"\b(DialogBox|CreateDialog)(?:Indirect)?(?:Param)?A?\s*\(")
LITERAL_RE = re.compile(r'//[^\n]*|/\*.*?\*/|\'(?:\\.|[^\'\\\n])*\'|(\bVERSINFO_COPYRIGHT\b)|(R"(\w*)\(.*?\)\3")|("(?:\\.|[^"\\\n])*")', re.S)
WIDE_BEFORE_RE = re.compile(r'(?:\b(?:L|u8|u|U)|\bSAL_U8_LITERAL\((?:\s|\\\n|//[^\n]*\n|"(?:\\.|[^"\\\n])*"|\b\w+\b)*|\b(?:L|u8)"(?:\\.|[^"\\\n])*"(?:\s|\\\n|"(?:\\.|[^"\\\n])*"|\b[A-Z_][A-Z0-9_]*\b)*)$')
MARK_RE = re.compile(r"//\s*code-page text:\s*(.*?)\s*$")
CONSTANT_RE = re.compile(r"^(?:\(\s*(?:LPARAM|WPARAM|LPCSTR|LPCTSTR|const char\s*\*)\s*\)\s*)*-?\s*(?:0[xX][0-9a-fA-F]+|\d+|NULL)?$")

# files that define the helpers, or whose method has the same name but another meaning
DEFINITIONS = {
    "src/common/saltextu8.h": "defines the code-page setters",
    "src/common/salwintext.h": "defines the code-page readers",
    "src/common/salnocptexts.h": "names the functions the compiler refuses",
}
LIBRARIES = {  # the window libraries and the hooks of the theme: both kinds of a procedure are handled there
    "src/common/winlib.cpp", "src/common/winlib.h",
    "src/plugins/shared/winliblt.cpp", "src/plugins/shared/winliblt.h",
}
OWN_LOADSTR = {
    "src/plugins/ftp/ftp.h": "CSrvTypeColumn::LoadStr: a stored text of a server type",
    "src/plugins/ftp/ftp2.cpp": "CSrvTypeColumn::LoadStr: a stored text of a server type",
    "src/plugins/undelete/library/miscstr.h": "String<CHAR>::LoadStr: UTF-8 or UTF-16",
    "src/plugins/shared/spl_gen.h": "the service of the interface, for plug-ins built earlier",
    "src/plugins.h": "the service of the interface, for plug-ins built earlier",
    "src/zip.cpp": "the service of the interface, for plug-ins built earlier",
}


def arguments(code, start):
    """the arguments of the call whose '(' is just before 'start' (texts of the stripped code)"""
    out = []
    depth = 0
    beg = start
    for i in range(start, min(len(code), start + 4000)):
        c = code[i]
        if c in "([{":
            depth += 1
        elif c in ")]}":
            if depth == 0:
                out.append(code[beg:i])
                return out
            depth -= 1
        elif c == "," and depth == 0:
            out.append(code[beg:i])
            beg = i + 1
    return out


def code_sites(text, rel):
    """[(line index, message)] - every place the rules name, marked or not"""
    if rel in DEFINITIONS:
        return []
    letters = not text.isascii() or "VERSINFO_COPYRIGHT" in text
    if not (MESSAGE_RE.search(text) or "LoadStr" in text or "TextCp" in text or GETITEM_RE.search(text) or
            "GWLP_WNDPROC" in text or "AttachToWindow" in text or DIALOG_RE.search(text) or letters):
        return []
    code = strip(text)
    sites = []

    def add(pos, msg):
        sites.append((code.count("\n", 0, pos), msg))

    for m in SEND_RE.finditer(code):
        args = arguments(code, m.end())
        at = MESSAGE_ARG.get(m.group(1), 1)
        if len(args) <= at:
            continue
        msg = MESSAGE_RE.search(args[at])
        if msg is None:
            continue
        if len(args) > at + 2 and CONSTANT_RE.match(" ".join(args[at + 2].split())):
            continue  # a number, NULL or a string literal (blank in the stripped code)
        add(m.start(), "%s with %s goes through the code page: saltextu8.h or the W function" % (m.group(1), msg.group(1)))
    for m in LOADSTR_RE.finditer(code):
        before = code[max(0, m.start() - 40):m.start()].rstrip()
        if re.search(r"\bString\s*<\s*\w+\s*>\s*::$", before):
            continue  # Undelete: UTF-8 or UTF-16
        if rel in OWN_LOADSTR and not before.endswith(("->", ".")):
            continue
        add(m.start(), "LoadStr gives a text of the language module in the code page: LoadStrU8 or LoadStrW")
    for m in GETITEM_RE.finditer(code):
        if m.group(1) not in ALWAYS_TEXT:
            masks = MASK_RE.findall(code, max(0, m.start() - MASK_BACK), m.start())
            if not masks or not MASK_TEXT_RE.search(masks[-1]):
                continue
        add(m.start(), "%s gives a text in the code page: SalListViewGetItemTextU8 or the W message" % m.group(1))
    for m in HELPER_RE.finditer(code):
        line_start = code.rfind("\n", 0, m.start()) + 1
        if re.match(r"(?:static\s+|inline\s+)*(?:int|void|BOOL|LRESULT|char\s*\*)\s*$", code[line_start:m.start()].strip() + " "):
            continue  # the declaration or the definition
        add(m.start(), "%s is for numbers and data kept in the code page: say which" % m.group(1))
    if rel not in LIBRARIES:
        for m in PROC_RE.finditer(code):
            args = arguments(code, m.end())
            if len(args) > 1 and "GWLP_WNDPROC" in args[1]:
                add(m.start(), "SetWindowLongPtr makes the window a code-page one: AttachToWindowKeepKind or SetWindowLongPtrW")
        for m in ATTACH_RE.finditer(code):
            add(m.start(), "AttachToWindow makes the window a code-page one: AttachToWindowKeepKind")
        for m in DIALOG_RE.finditer(code):
            add(m.start(), "%s takes the title of the dialog through the code page: SalDialogBoxParamU8, SalCreateDialogParamU8" % m.group(1))
    if letters:
        for m in LITERAL_RE.finditer(text):
            if m.group(1) is None and (m.group(2) or m.group(4) or "").isascii():
                continue
            line_start = text.rfind("\n", 0, m.start()) + 1
            if re.match(r"\s*#", text[line_start:m.start()]):
                continue  # a definition: judged where it is used
            if WIDE_BEFORE_RE.search(text[max(0, m.start() - 300):m.start()]):
                continue
            add(m.start(), "a plain literal with a letter outside ASCII is code-page text: SAL_U8_LITERAL")
    return sorted(set(sites))


def scan(text, rel):
    """(findings, marks): [(line, message)], [(line, reason)]"""
    text = text.replace("\r\n", "\n")
    sites = code_sites(text, rel)
    if not sites and "code-page text:" not in text:
        return [], []
    lines = text.split("\n")
    marks = {}
    for i, l in enumerate(lines):
        m = MARK_RE.search(l)
        if m:
            marks[i] = m.group(1)
    used = set()
    found = []
    for line, msg in sites:
        mark = line if line in marks else line - 1 if line - 1 in marks and lines[line - 1].lstrip().startswith("//") else None
        if mark is None:
            found.append((line + 1, msg))
        else:
            used.add(mark)
            if len(marks[mark].split()) < 3:
                found.append((mark + 1, "the mark 'code-page text:' needs a reason of three words or more"))
    if rel not in DEFINITIONS:
        for i in marks:
            if i not in used and "<reason" not in marks[i]:
                found.append((i + 1, "the mark 'code-page text:' marks nothing (it belongs on the line of the call or alone on the line before)"))
    return sorted(set(found)), [(i + 1, marks[i]) for i in sorted(used)]


def files_of(root):
    """[(rel, owner)]: the core's files, then those of the shipped plug-ins"""
    core = [calls.rel_of(root, p) for p in calls.scan_files(root)]
    guarded, _, _, _ = calls.guarded_projects(root)
    plug, _, _ = calls.plugin_scan_files(root, guarded)
    return core, [f for f in plug if f not in set(core)]


def read(root, rel):
    with open(os.path.join(root, rel), "rb") as f:
        return f.read().decode("utf-8-sig", "replace")


SELF_TESTS = [  # (what, code, findings expected, marks expected)
    ("a combo text", "SendMessage(combo, CB_ADDSTRING, 0, (LPARAM)LoadStrU8(IDS_A));", 1, 0),
    ("the A name", "SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM)buf);", 1, 0),
    ("a dialog item", "SendDlgItemMessage(HWindow, IDC_X, WM_SETTEXT, 0, (LPARAM)buf);", 1, 0),
    ("over lines", "SendDlgItemMessage(HWindow, IDC_X,\n  WM_SETTEXT, 0,\n (LPARAM)buf);", 1, 0),
    ("the W name", "SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)w);", 0, 0),
    ("a number", "SendMessage(list, LB_ADDSTRING, 0, -1); SendMessage(list, LB_ADDSTRING, 0, (LPARAM)-1);", 0, 0),
    ("a literal", 'SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM) "");', 0, 0),
    ("no text message", "SendMessage(list, LB_GETCURSEL, 0, 0);", 0, 0),
    ("a chosen message", "SendMessage(c, add ? CB_ADDSTRING : CB_FINDSTRING, 0, (LPARAM)t);", 1, 0),
    ("a comment", "// SendMessage(combo, CB_ADDSTRING, 0, (LPARAM)buf);\n/* LoadStr(1) */", 0, 0),
    ("a string", 'TRACE_E("SendMessage(c, WM_SETTEXT, 0, t)");', 0, 0),
    ("marked", "SendMessage(e, WM_SETTEXT, 0, (LPARAM)b); // code-page text: digits of a number", 0, 1),
    ("marked before", "// code-page text: digits of a number\nSendMessage(e, WM_SETTEXT, 0, (LPARAM)b);", 0, 1),
    ("no reason", "SendMessage(e, WM_SETTEXT, 0, (LPARAM)b); // code-page text: ok", 1, 1),
    ("a mark of another line", "f(); // code-page text: digits of a number\nSendMessage(e, WM_SETTEXT, 0, (LPARAM)b);", 2, 0),
    ("a stale mark", "f(); // code-page text: digits of a number", 1, 0),
    ("LoadStr", "SalMessageBox(h, LoadStr(IDS_A), LoadStrU8(IDS_B), MB_OK);", 1, 0),
    ("the service", "SalamanderGeneral->LoadStr(HLanguage, id);", 1, 0),
    ("other loaders", "LoadStrU8(1); LoadStrW(2); String<char>::LoadStr(3); String<wchar_t>::LoadStr(4);", 0, 0),
    ("a cell's text", "lvi.mask = LVIF_TEXT;\nListView_GetItem(list, &lvi);", 1, 0),
    ("a cell's data", "lvi.mask = LVIF_TEXT;\nset(lvi);\nlvi.mask = LVIF_PARAM;\nListView_GetItem(list, &lvi);", 0, 0),
    ("a cell's text macro", "ListView_GetItemText(list, 0, 1, buf, 10);", 1, 0),
    ("a menu text", "mi.fMask = MIIM_TYPE | MIIM_ID;\nGetMenuItemInfo(m, 0, TRUE, &mi);", 1, 0),
    ("a menu state", "mi.fMask = MIIM_STATE;\nGetMenuItemInfo(m, 0, TRUE, &mi);", 0, 0),
    ("a menu text wide", "mi.fMask = MIIM_TYPE;\nGetMenuItemInfoW(m, 0, TRUE, &mi);", 0, 0),
    ("a code-page reader", "SalGetDlgItemTextCp(dlg, IDC_X, buf, 20);", 1, 0),
    ("a code-page reader, marked", "SalGetDlgItemTextCp(dlg, IDC_X, buf, 20); // code-page text: a number is typed", 0, 1),
    ("its declaration", "char* LoadStrCodePage(int resID);\nvoid LoadStrCpBuf(int resID, char* buf, int size);", 0, 0),
    ("a code-page subclass", "SetWindowLongPtr(edit, GWLP_WNDPROC, (LONG_PTR)EditProc);", 1, 0),
    ("a wide subclass", "SetWindowLongPtrW(edit, GWLP_WNDPROC, (LONG_PTR)EditProc);", 0, 0),
    ("other data of a window", "SetWindowLongPtr(w, GWLP_USERDATA, (LONG_PTR)this);", 0, 0),
    ("attached in the code page", "lv->AttachToWindow(GetDlgItem(h, IDC_L)); b->AttachToWindowKeepKind(h);", 1, 0),
    ("a dialog", "return DialogBoxParam(HLanguage, MAKEINTRESOURCE(IDD_A), parent, Proc, 0);\nCreateDialogIndirectParamA(m, t, p, Proc, 0);", 2, 0),
    ("a dialog with its title", "SalDialogBoxParamU8(HLanguage, IDD_A, parent, Proc, 0); DialogBoxParamW(m, i, p, Proc, 0); DialogBoxW(m, i, p, Proc);", 0, 0),
    ("a letter in a literal", 'f("Copyright \u00a9 2026");', 1, 0),
    ("the copyright", 'SetData(VERSINFO_VERSION, VERSINFO_COPYRIGHT, x);\ns = "%s " VERSINFO_VERSION "\\n" VERSINFO_COPYRIGHT;', 2, 0),
    ("the copyright in UTF-8", 'f(SAL_U8_LITERAL(VERSINFO_COPYRIGHT), SAL_U8_LITERAL("%s " VERSINFO_VERSION "\\n"\n VERSINFO_COPYRIGHT "\u00a9"));', 0, 0),
    ("wide literals", 'f(L"\u00a9", L"" VERSINFO_COPYRIGHT, u8"\u00a9");', 0, 0),
    ("a letter in a comment", '// "\u00a9" VERSINFO_COPYRIGHT\nf("a"); /* "\u00e1" */', 0, 0),
    ("bytes by number", 'f("\\xC2\\xA9");', 0, 0),
    ("the default procedure", "DefWindowProc(hWnd, WM_SETTEXT, 0, (LPARAM)t);", 1, 0),
    ("the previous procedure", "CallWindowProc(old, hWnd, WM_SETTEXT, 0, (LPARAM)t);", 1, 0),
]


def self_test():
    failed = 0
    for what, code, want, want_marks in SELF_TESTS:
        found, marks = scan(code, "x.cpp")
        if len(found) != want or len(marks) != want_marks:
            failed += 1
            print("self-test '%s': %d finding(s) for %d, %d mark(s) for %d: %s" % (what, len(found), want, len(marks), want_marks, found))
    print("check_cp_texts self-test: %d checks, %d failed" % (len(SELF_TESTS), failed))
    return 1 if failed else 0


def negative_control():
    core, plug = files_of(ROOT)
    added = "\nvoid f(){ SendMessage(h, CB_ADDSTRING, 0, (LPARAM)t); g(LoadStr(1)); }\n"
    per_owner = {}
    for rel in core + plug:
        if rel.endswith(".cpp"):
            owner = "/".join(rel.split("/")[:3]) if rel.startswith("src/plugins/") else "the core"
            per_owner.setdefault(owner, rel)
    missed = [o for o, rel in per_owner.items() if len(scan(read(ROOT, rel) + added, rel)[0]) != 2]
    for o in missed:
        print("not found in %s" % o)
    print("check_cp_texts negative control: %s (%d parts of the tree)" % ("FAILED" if missed else "OK", len(per_owner)))
    return 1 if missed or len(per_owner) < 10 else 0


def main(argv):
    if len(argv) > 1 or (argv and argv[0] not in ("--list", "--self-test", "--negative-control", "--help", "-h")):
        print("check_cp_texts: unknown argument(s); see --help")
        return 2
    what = argv[0] if argv else ""
    if what in ("--help", "-h"):
        print(__doc__)
        return 0
    if what == "--self-test":
        return self_test()
    if what == "--negative-control":
        return negative_control()
    core, plug = files_of(ROOT)
    total = 0
    marked = 0
    for rel in core + plug:
        found, marks = scan(read(ROOT, rel), rel)
        for line, msg in found:
            print("%s:%d: %s" % (rel, line, msg))
        total += len(found)
        marked += len(marks)
        if what == "--list":
            for line, reason in marks:
                print("%s:%d: %s" % (rel, line, reason))
    print("check_cp_texts: TOTAL: %d finding(s), %d marked place(s) in %d files (feature 546)" % (total, marked, len(core) + len(plug)))
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
