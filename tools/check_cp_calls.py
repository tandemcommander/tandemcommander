r"""Feature 520: the core never calls a code-page Windows file function.

The core keeps paths and names as UTF-8 (WTF-8) and is built without UNICODE, so an
un-suffixed CreateFile(path) is CreateFileA and names another file. src/common/salnocpcalls.h,
included last by src/precomp.h, marks the code-page variants as deprecated and makes their use
error C4995 - the compiler refuses them. This script guards what the compiler cannot see:

  * every exception is marked on the line before the call, in exactly this form, with a reason
    of at least three words (the backlog item's slug when one exists):
        #pragma warning(suppress : 4995) // code-page call: <reason>
  * no other pragma, project option or command switches C4995 off (#pragma warning(disable),
    push/pop, default, a level, __pragma / _Pragma, /wd4995, DisableSpecificWarnings): the
    number 4995 may appear in code only in a mark (comments and strings aside, continued
    lines joined); a mark inside a comment is no mark;
  * a mark that guards nothing (its next line names no listed function) is stale;
  * a code-page flag such as SHCNF_PATH / SHARD_PATH (a flag, not a function), a listed name
    in a string literal (GetProcAddress; adjacent literals joined, raw strings too) and the
    shlwapi path functions - also named without a call, e.g. their address taken (their header
    is not included by every source) - are refused unless marked.
  * a reason is free text: what it says is checked by a person (--list), not by this script.

Scope: src\*.cpp|*.h|*.c, src\common\*.cpp|*.h (not dep\, webhost\), src\reglib\src\*, and
the core's project files for /wd4995.

Usage:
  python tools/check_cp_calls.py [--root DIR]          scan; exit 1 on a finding
  python tools/check_cp_calls.py --list [--root DIR]   list every marked exception
  python tools/check_cp_calls.py --self-test           the scanner's own fixtures
  python tools/check_cp_calls.py --negative-control [--config Debug|Release] [--portable]
        compiles a scratch file with the core's recorded compile command and precompiled header
        (from the last build's tlog): one added code-page call must fail with C4995, the same
        call marked must compile. Needs a build of that configuration first.
  python tools/check_cp_calls.py --help
"""

import glob
import os
import re
import shutil
import subprocess
import sys
import tempfile

HEADER_REL = os.path.join("src", "common", "salnocpcalls.h")
MARK_RE = re.compile(r"^\s*#\s*pragma\s+warning\s*\(\s*suppress\s*:\s*4995\s*\)\s*//\s*code-page call:\s*(.*?)\s*$")
MARK_CODE_RE = re.compile(r"^\s*#\s*pragma\s+warning\s*\(\s*suppress\s*:\s*4995\s*\)\s*$")
# any integer literal (decimal, hex, octal, binary, digit separators, suffixes): its value is
# compared with 4995 - "disable : 0x1383" or "4995L" switch the warning off too (review 2)
INT_LITERAL_RE = re.compile(r"(?<![0-9A-Za-z_.'])(0[xX][0-9A-Fa-f']+|0[bB][01']+|[0-9][0-9']*)([uUlLzZ]*)(?![0-9A-Za-z_.'])")


class _Token4995:
    """search(code): a match object-like truth value when an integer literal of value 4995 is in it."""

    @staticmethod
    def search(code):
        for m in INT_LITERAL_RE.finditer(code):
            digits = m.group(1).replace("'", "")
            try:
                if digits[:2] in ("0x", "0X"):
                    v = int(digits[2:], 16)
                elif digits[:2] in ("0b", "0B"):
                    v = int(digits[2:], 2)
                elif len(digits) > 1 and digits[0] == "0":
                    v = int(digits[1:], 8)
                else:
                    v = int(digits, 10)
            except ValueError:
                continue
            if v == 4995:
                return m
        return None


TOKEN_4995_RE = _Token4995()
HEADER_ERROR_LINE = "#pragma warning(error : 4995)"
FLAG_RE = re.compile(r"\b(SHCNF_PATHA?|SHCNF_PRINTERA?|SHARD_PATHA?)\b")
SHLWAPI_NAMES = (
    # file-system access
    "PathFileExists", "PathIsDirectory", "PathIsDirectoryEmpty", "PathCreateFromUrl",
    "PathSearchAndQualify", "PathFindOnPath", "PathResolve", "PathIsNetworkPath",
    "PathIsSystemFolder", "PathMakeSystemFolder", "PathUnmakeSystemFolder",
    "PathCompactPath", "PathCompactPathEx", "UrlCreateFromPath", "PathSetDlgItemPath",
    "PathIsContentType", "PathYetAnotherMakeUniqueName", "PathMakeUniqueName",
    # path text read by the code page's character rules (CharNext: a UTF-8 byte is taken
    # for a DBCS lead byte and the next character - a backslash too - is skipped)
    "PathCombine", "PathAppend", "PathAddBackslash", "PathAddExtension", "PathRemoveBackslash",
    "PathRemoveExtension", "PathRemoveFileSpec", "PathRenameExtension", "PathStripPath",
    "PathStripToRoot", "PathSkipRoot", "PathFindFileName", "PathFindExtension",
    "PathFindNextComponent", "PathCanonicalize", "PathCommonPrefix", "PathRelativePathTo",
    "PathIsRelative", "PathIsRoot", "PathIsSameRoot", "PathIsUNC", "PathIsUNCServer",
    "PathIsUNCServerShare", "PathIsFileSpec", "PathIsLFNFileSpec",
    "PathGetDriveNumber", "PathBuildRoot", "PathQuoteSpaces", "PathUnquoteSpaces",
    "PathRemoveBlanks", "PathRemoveArgs", "PathGetArgs", "PathMatchSpec", "PathMatchSpecEx",
    "PathCleanupSpec", "PathMakePretty", "PathGetCharType", "PathParseIconLocation",
    # (PathIsPrefix is left out: the plug-in interface's own method of that name; the core
    # #undefs the shlwapi macro)
)
# the global function, named in any way (called, its address taken); not a member of the same
# name (CSalamanderGeneral::PathIsPrefix, obj.PathX, p->PathX)
SHLWAPI_RE = re.compile(r"(?<![\w.])(?<!->)(?<!\w::)(?:::)?\b(" + "|".join(SHLWAPI_NAMES) + r")A?\b")
SLUG_RE = re.compile(r";\s*([a-z0-9]+(?:-[a-z0-9]+){2,})\s*$")
PROJECT_FILES = ("src/vcxproj/*.vcxproj", "src/vcxproj/*.props", "src/reglib/*.vcxproj",
                 "src/plugins/shared/vcxproj/*.props")
# /wd4995 switches the warning off, /w14995../w44995 make it a plain warning again (review 1)
PROJECT_OFF_RE = re.compile(r"(/w[d1-4]\s*4995\b|DisableSpecificWarnings>[^<]*\b4995\b)")
# headers of other folders that core sources include: only the pragma rule applies there
PRAGMA_ONLY_FILES = ("src/plugins/shared/**/*.h", "src/common/webhost/**/*.h", "src/common/dep/**/*.h")


def read_text(path):
    with open(path, "rb") as f:
        data = f.read()
    if data.startswith(b"\xef\xbb\xbf"):
        data = data[3:]
    return data.decode("utf-8", errors="replace")


def listed_names(header_text):
    """The names of the header's #pragma deprecated lines."""
    names = []
    for m in re.finditer(r"#\s*pragma\s+deprecated\s*\(([^)]*)\)", header_text):
        names += [n.strip() for n in m.group(1).split(",") if n.strip()]
    return names


def name_forms(names):
    """Each listed name and, for an 'A' name, its un-suffixed macro (CreateFileA -> CreateFile)."""
    forms = set(names)
    for n in names:
        if n.endswith("A") and len(n) > 2:
            forms.add(n[:-1])
    return forms


def add_literal(code, strings, lit):
    """A string literal; one right after another (only blanks between) is also joined with it,
    as the compiler joins "CreateFile" "A"."""
    tail = "".join(code[-8:]).rstrip() if code else ""
    if strings and tail.endswith('""'):
        strings.append(strings[-1] + lit)
        return
    strings.append(lit)


def code_and_strings(text):
    """Per line: (code without comments and string contents, [string literals]) - a small C
    lexer: // and /* */ comments, "..." and '...' with escapes, R"d(...)d" raw strings."""
    lines = text.split("\n")
    out = []
    in_block = False
    raw_end = None
    for line in lines:
        code = []
        strings = []
        i = 0
        n = len(line)
        while i < n:
            if raw_end is not None:
                j = line.find(raw_end, i)
                if j < 0:
                    i = n
                    break
                i = j + len(raw_end)
                raw_end = None
                continue
            if in_block:
                j = line.find("*/", i)
                if j < 0:
                    i = n
                    break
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
            m = re.match(r'(?:u8|u|U|L)?R"([^ ()\\\t]{0,16})\(', line[i:])
            if m and (i == 0 or not (line[i - 1].isalnum() or line[i - 1] == "_")):
                end = ")" + m.group(1) + '"'
                j = line.find(end, i + m.end())
                if j >= 0: # a raw string on one line: its text counts as a literal
                    add_literal(code, strings, line[i + m.end():j])
                    code.append('""')
                    i = j + len(end)
                    continue
                raw_end = end
                i += m.end()
                code.append('""')
                continue
            if c == "'" and i > 0:
                k = i
                while k > 0 and (line[k - 1].isalnum() or line[k - 1] in "_'"):
                    k -= 1
                if k < i and line[k].isdigit(): # a digit separator inside a number (4'995)
                    code.append(c)
                    i += 1
                    continue
            if c == '"' or c == "'":
                q = c
                j = i + 1
                buf = []
                while j < n and line[j] != q:
                    if line[j] == "\\" and j + 1 < n:
                        buf.append(line[j:j + 2])
                        j += 2
                        continue
                    buf.append(line[j])
                    j += 1
                if q == '"':
                    add_literal(code, strings, "".join(buf))
                code.append(q + q)
                i = j + 1
                continue
            code.append(c)
            i += 1
        out.append(("".join(code), strings))
    return out


def spliced_code(lexed):
    """Per line: its code joined with the lines a trailing backslash continues it into (the
    compiler splices them before it reads tokens: 'disable: 49\\' + '95)' is 4995)."""
    out = []
    for i in range(len(lexed)):
        s = lexed[i][0]
        j = i
        while s.rstrip("\r").endswith("\\") and j + 1 < len(lexed):
            j += 1
            s = s.rstrip("\r")[:-1] + lexed[j][0]
        out.append(s)
    return out


def scan_text(rel, text, forms, is_header=False):
    """Findings of one source file: list of (rel, line number, message)."""
    findings = []
    lines = text.split("\n")
    lexed = code_and_strings(text)
    form_re = re.compile(r"\b(" + "|".join(sorted((re.escape(f) for f in forms), key=len, reverse=True)) + r")\b")
    # GetProcAddress needs the export's own name: the 'A' names (an un-suffixed text such as
    # "CreateFile" in a trace or a table of the handle tracker is no export)
    literal_forms = set(f for f in forms if f.endswith("A") and f[:-1] in forms)
    # a listed export without an 'A' (OpenFile, _lopen, WinExec, ...) only when it is given to
    # GetProcAddress on that line (as a name in a table it is no call)
    legacy_forms = set(f for f in forms if not f.endswith("A") and f + "A" not in forms)
    spliced = spliced_code(lexed)
    marked_next = set()
    for idx, raw in enumerate(lines):
        m = MARK_RE.match(raw)
        if m and not MARK_CODE_RE.match(lexed[idx][0]):
            m = None # the mark's text inside a comment or a string: no mark
        if m:
            reason = m.group(1)
            if len(re.findall(r"[A-Za-z][A-Za-z'-]*", reason)) < 3:
                findings.append((rel, idx + 1, "a code-page call mark needs a reason of at least three words"))
            nxt = lines[idx + 1] if idx + 1 < len(lines) else ""
            nxt_code = lexed[idx + 1][0] if idx + 1 < len(lexed) else ""
            nxt_strings = lexed[idx + 1][1] if idx + 1 < len(lexed) else []
            guards = (form_re.search(nxt_code) is not None or FLAG_RE.search(nxt_code) is not None or
                      SHLWAPI_RE.search(nxt_code) is not None or any(s in literal_forms for s in nxt_strings))
            if not guards:
                findings.append((rel, idx + 1, "stale mark: the next line calls no listed function: " + nxt.strip()[:80]))
            marked_next.add(idx + 1)
            continue
        if TOKEN_4995_RE.search(spliced[idx]) or (
                "_Pragma" in spliced[idx] and any(TOKEN_4995_RE.search(s) for s in lexed[idx][1])):
            if is_header and raw.strip() == HEADER_ERROR_LINE:
                continue
            findings.append((rel, idx + 1, "C4995 may only be suppressed by a marked line: " + raw.strip()[:80]))
            continue
        if re.search(r"/w[d1-4]\s*4995\b", lexed[idx][0]):
            findings.append((rel, idx + 1, "/wd4995 or /w<n>4995 switches the guard off"))
        if idx in marked_next:
            continue
        code, strings = lexed[idx]
        f = FLAG_RE.search(code)
        if f:
            findings.append((rel, idx + 1, "code-page flag %s: use the W form (SHCNF_PATHW, SHARD_PATHW) or mark it" % f.group(1)))
        s = SHLWAPI_RE.search(code)
        if s:
            findings.append((rel, idx + 1, "shlwapi code-page path function %s: use the W form or mark it" % s.group(1)))
        for lit in strings:
            if lit in literal_forms or (lit in legacy_forms and "GetProcAddress" in code):
                findings.append((rel, idx + 1, "listed name \"%s\" in a string literal (GetProcAddress?): use the W export or mark it" % lit))
    return findings


def scan_files(root):
    files = []
    for pat in ("src/*.cpp", "src/*.h", "src/*.c", "src/common/*.cpp", "src/common/*.h",
                "src/reglib/src/*.cpp", "src/reglib/src/*.h"):
        files += glob.glob(os.path.join(root, pat))
    return sorted(set(files))


def run_scan(root, quiet=False):
    header = os.path.join(root, HEADER_REL)
    if not os.path.exists(header):
        print("check_cp_calls: FAILED - %s is missing" % HEADER_REL)
        return 1, []
    header_text = read_text(header)
    names = listed_names(header_text)
    if len(names) < 50 or HEADER_ERROR_LINE not in header_text:
        print("check_cp_calls: FAILED - %s lists %d names / does not make C4995 an error" % (HEADER_REL, len(names)))
        return 1, []
    precomp = read_text(os.path.join(root, "src", "precomp.h"))
    incl = [l.strip() for l in precomp.split("\n") if re.match(r"\s*#\s*include\b", l)]
    if not incl or incl[-1] != '#include "salnocpcalls.h"':
        print("check_cp_calls: FAILED - src/precomp.h must include salnocpcalls.h last")
        return 1, []
    forms = name_forms(names)
    findings = []
    marks = []
    for path in scan_files(root):
        rel = os.path.relpath(path, root).replace("\\", "/")
        text = read_text(path)
        findings += scan_text(rel, text, forms, is_header=(rel == HEADER_REL.replace("\\", "/")))
        lines = text.split("\n")
        for i, l in enumerate(lines):
            m = MARK_RE.match(l)
            if m:
                marks.append((rel, i + 1, m.group(1), lines[i + 1].strip() if i + 1 < len(lines) else ""))
    for pat in PROJECT_FILES:
        for path in glob.glob(os.path.join(root, pat)):
            text = read_text(path)
            rel = os.path.relpath(path, root).replace("\\", "/")
            for i, l in enumerate(text.split("\n")):
                if PROJECT_OFF_RE.search(l):
                    findings.append((rel, i + 1, "the project switches C4995 off"))
    for pat in PRAGMA_ONLY_FILES:
        for path in glob.glob(os.path.join(root, pat), recursive=True):
            rel = os.path.relpath(path, root).replace("\\", "/")
            text = read_text(path)
            lexed = code_and_strings(text)
            # a vendored header may switch it off inside its own push / pop (WIL does): that ends
            # before the core's code; anything outside such a pair, or a pair left open, is refused
            depth = 0
            pending = []
            for i, code in enumerate(spliced_code(lexed)):
                if re.match(r"\s*#\s*pragma\s+warning\s*\(\s*push\b", code):
                    depth += 1
                elif re.match(r"\s*#\s*pragma\s+warning\s*\(\s*pop\b", code):
                    depth = max(0, depth - 1)
                    if depth == 0:
                        pending = []
                if TOKEN_4995_RE.search(code) or ("_Pragma" in code and any(TOKEN_4995_RE.search(s) for s in lexed[i][1])):
                    if depth == 0:
                        findings.append((rel, i + 1, "C4995 may not be touched in a header the core includes"))
                    else:
                        pending.append(i + 1)
            for ln in pending:
                findings.append((rel, ln, "C4995 switched off in a push the header never pops"))
    findings += check_core_project(root)
    if findings:
        for rel, ln, msg in findings:
            print("%s:%d: %s" % (rel, ln, msg))
        print("check_cp_calls: FAILED - %d finding(s); a code-page Windows file call in the core names another file (feature 520)" % len(findings))
        return 1, marks
    if not quiet:
        print("check_cp_calls: OK (%d names listed, %d marked exception(s))" % (len(names), len(marks)))
    return 0, marks


def check_core_project(root):
    """Every source of the core project sees the header: a .cpp never opts out of the precompiled
    header, and a .c file (no precompiled header) is a vendored one under common\\dep or the
    known shexreg.c (review 2)."""
    path = os.path.join(root, "src", "vcxproj", "salamand.vcxproj")
    if not os.path.exists(path):
        return []
    text = read_text(path)
    rel = "src/vcxproj/salamand.vcxproj"
    findings = []
    for m in re.finditer(r"<ClCompile\s+Include=\"([^\"]+)\"\s*(/>|>(.*?)</ClCompile>)", text, re.S):
        name = m.group(1).replace("/", "\\")
        body = m.group(3) or ""
        line = text.count("\n", 0, m.start()) + 1
        vendored = name.lower().startswith("..\\common\\dep\\") or name.lower() == "..\\shexreg.c"
        if name.lower().endswith(".c") and not vendored:
            findings.append((rel, line, "a C source of the core does not see salnocpcalls.h (no precompiled header): " + name))
        if name.lower().endswith(".cpp"):
            for pm in re.finditer(r"<PrecompiledHeader[^>]*>\s*([^<]*)</PrecompiledHeader>", body):
                if pm.group(1).strip() not in ("Use", "Create"):
                    findings.append((rel, line, "a core .cpp opts out of the precompiled header (and salnocpcalls.h): " + name))
    return findings


def run_list(root):
    code, marks = run_scan(root, quiet=True)
    header_text = read_text(os.path.join(root, HEADER_REL))
    form_re = re.compile(r"\b(" + "|".join(sorted((re.escape(f) for f in name_forms(listed_names(header_text))), key=len, reverse=True)) + r")\b")
    by_item = {}
    for rel, ln, reason, nxt in marks:
        called = sorted(set(form_re.findall(nxt))) or sorted(set(FLAG_RE.findall(nxt)))
        print("%s:%d: %s - %s" % (rel, ln + 1, ", ".join(called) or "?", reason))
        m = SLUG_RE.search(reason)
        by_item.setdefault(m.group(1) if m else "(no backlog item)", []).append(rel)
    print("")
    print("%d marked exception(s):" % len(marks))
    for item in sorted(by_item):
        print("  %3d  %s" % (len(by_item[item]), item))
    return code


# ---------------------------------------------------------------------------------------------
# self-test

SELF_TESTS = [
    # (name, source text, expected number of findings, substring of the first finding or None)
    ("plain wide call", "void f(){ CreateFileW(L\"x\",0,0,0,0,0,0); }\n", 0, None),
    ("marked call", "#pragma warning(suppress : 4995) // code-page call: an older plug-in hands it over\nCreateFile(p,0,0,0,0,0,0);\n", 0, None),
    ("mark without reason", "#pragma warning(suppress : 4995) // code-page call: legacy\nCreateFile(p,0,0,0,0,0,0);\n", 1, "reason"),
    ("mark with no comment", "#pragma warning(suppress : 4995)\nCreateFile(p,0,0,0,0,0,0);\n", 1, "marked line"),
    ("stale mark", "#pragma warning(suppress : 4995) // code-page call: nothing is called here\nSalCreateFile(p,0,0,0,0,0,0);\n", 1, "stale"),
    ("disable", "#pragma warning(disable : 4995)\n", 1, "marked line"),
    ("push disable", "#pragma warning(push)\n#pragma warning(disable : 4995 4996)\n#pragma warning(pop)\n", 1, "marked line"),
    ("level", "#pragma warning(4 : 4995)\n", 1, "marked line"),
    ("flag", "SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATH, p, NULL);\n", 1, "SHCNF_PATH"),
    ("flag W", "SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, w, NULL);\n", 0, None),
    ("flag marked", "#pragma warning(suppress : 4995) // code-page call: the copy hook gives code-page text\nSHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATH, p, NULL);\n", 0, None),
    ("recent docs", "SHAddToRecentDocs(SHARD_PATHA, p);\n", 1, "SHARD_PATHA"),
    ("flag in comment", "// SHCNF_PATH was used here\n/* SHARD_PATH */\n", 0, None),
    ("literal", "GetProcAddress(h, \"CreateFileA\");\n", 1, "string literal"),
    ("literal W", "GetProcAddress(h, \"CreateFileW\");\n", 0, None),
    ("literal in trace", "TRACE_E(\"CreateFileA failed\");\n", 0, None),
    ("un-suffixed literal", "AddType(\"CreateFile\", \"OpenFile\");\n", 0, None),
    ("shlwapi", "if (PathFileExists(p)) {}\n", 1, "PathFileExists"),
    ("shlwapi A", "if (PathIsDirectoryA(p)) {}\n", 1, "PathIsDirectory"),
    ("shlwapi W", "if (PathFileExistsW(w)) {}\n", 0, None),
    ("shlwapi comment", "// PathCompactPath() works better\n", 0, None),
    ("wd in code", "const char* opts = \"x\"; // /wd4995\n", 0, None),
    # review 1 of feature 520 (codex): ways around the scan
    ("__pragma", "__pragma(warning(disable:4995)) CreateFileA(p,0,0,0,0,0,0);\n", 1, "marked line"),
    ("_Pragma", "_Pragma(\"warning(disable:4995)\")\n", 1, "marked line"),
    ("pragma with a comment", "#pragma /* x */ warning(disable:4995)\n", 1, "marked line"),
    ("pragma continued", "#pragma warning(disable: \\\n4995)\n", 2, "marked line"),
    ("pragma number split", "#pragma warning(disable: 49\\\n95)\n", 1, "marked line"),
    ("mark in a block comment", "/*\n#pragma warning(suppress : 4995) // code-page call: an older plug-in hands it over\n*/ SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATH, p, NULL);\n", 1, "SHCNF_PATH"),
    ("shlwapi address", "auto exists = &PathFileExistsA;\n", 1, "PathFileExists"),
    ("shlwapi split call", "if (PathFileExistsA\n    (p)) {}\n", 1, "PathFileExists"),
    ("shlwapi string function", "PathCombineA(buf, dir, name);\n", 1, "PathCombine"),
    ("shlwapi member", "CSalamanderGeneral::PathIsPrefix(a, b); obj.PathAppend(x); p->PathCombine(y);\n", 0, None),
    ("raw literal", "GetProcAddress(h, R\"(CreateFileA)\");\n", 1, "string literal"),
    ("joined literal", "GetProcAddress(h, \"CreateFile\" \"A\");\n", 1, "string literal"),
    ("legacy export", "GetProcAddress(h, \"OpenFile\");\n", 1, "string literal"),
    ("number 4995 elsewhere", "int x = 14995; double y = 4995.5;\n", 0, None),
    ("w1 in code", "#pragma comment(linker, \"x\") // \n const char* o = \"/w14995\";\n", 0, None),
    # review 2 of feature 520: the number in another spelling
    ("hex", "#pragma warning(disable : 0x1383)\n", 1, "marked line"),
    ("suffix", "#pragma warning(disable : 4995L)\n", 1, "marked line"),
    ("octal", "#pragma warning(disable : 011603)\n", 1, "marked line"),
    ("separator", "#pragma warning(disable : 4'995)\n", 1, "marked line"),
    ("other numbers", "int a = 0x1384, b = 04995, c = 49950;\n", 0, None),
]


def run_self_test():
    forms = name_forms(["CreateFileA", "FindFirstFileA", "OpenFile"])
    failed = 0
    for name, text, count, needle in SELF_TESTS:
        got = scan_text("t.cpp", text, forms)
        ok = len(got) == count and (needle is None or needle in got[0][2])
        if not ok:
            failed += 1
            print("FAIL %s: expected %d finding(s)%s, got %r" % (name, count, " with '%s'" % needle if needle else "", got))
    header = "#pragma deprecated(CreateFileA, OpenFile)\n#pragma warning(error : 4995)\n"
    if listed_names(header) != ["CreateFileA", "OpenFile"]:
        failed += 1
        print("FAIL header names: %r" % listed_names(header))
    if scan_text(HEADER_REL, header, forms, is_header=True):
        failed += 1
        print("FAIL the header's own error line was reported")
    if not scan_text("other.h", header, forms):
        failed += 1
        print("FAIL the error line outside the header was not reported")
    total = len(SELF_TESTS) + 3
    print("check_cp_calls self-test: %d checks, %d failed" % (total, failed))
    return 1 if failed else 0


# ---------------------------------------------------------------------------------------------
# negative control

NEG_SOURCE = """#include "precomp.h"
// feature 520 negative control: one code-page call added to the core must not compile
void TcNegativeControl520(const char* path)
{
    HANDLE h = CreateFile(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    (void)h;
}
"""
NEG_SOURCE_DIRECT = """#include "precomp.h"
// feature 520 negative control: the A function called by its own name
UINT TcNegativeControl520(const char* root)
{
    return ::GetDriveTypeA(root);
}
"""
POS_SOURCE = """#include "precomp.h"
// feature 520 positive control: the same call, marked, compiles
void TcNegativeControl520(const char* path)
{
#pragma warning(suppress : 4995) // code-page call: the positive control of the check
    HANDLE h = CreateFile(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    (void)h;
}
"""


def find_tlog(build_dir, config, portable):
    folder = "%s_x64%s" % (config, "_portable" if portable else "")
    cands = glob.glob(os.path.join(build_dir, "**", folder, "Intermediate", "salamand.tlog", "CL.command.1.tlog"), recursive=True)
    if not cands:
        return None
    return max(cands, key=os.path.getmtime)


def recorded_options(tlog):
    data = open(tlog, "rb").read()
    text = data.decode("utf-16-le", errors="replace") if data[:2] == b"\xff\xfe" else data.decode("utf-8", errors="replace")
    text = text.lstrip("\ufeff")
    lines = text.splitlines()
    for i, l in enumerate(lines):
        if l.startswith("^") and l.upper().endswith("\\SRC\\SALAMDR1.CPP") and i + 1 < len(lines):
            cmd = lines[i + 1]
            src = l[1:]
            if cmd.upper().rstrip().endswith(src.upper()):
                cmd = cmd.rstrip()[: -len(src)]
            return cmd
    return None


def strip_options(cmd):
    """The recorded command, syntax check only (/Zs: no object file, nothing written into the
    build's folders or its PDB); the debug-information switches stay - the precompiled header
    accepts only the options it was made with (C2855)."""
    out = []
    for tok in re.findall(r'(?:"[^"]*"|[^\s"])+', cmd):
        up = tok.upper()
        if up.startswith(("/FO", "/FR", "/FA")) or up == "/C":
            continue
        out.append(tok)
    return out + ["/Zs"]


def recorded_host(tlog):
    """The compiler host the build used (its precompiled header only fits that compiler):
    'Native32Bit' (the x86-hosted x64 compiler, MSBuild's default) or 'Native64Bit'."""
    state = os.path.join(os.path.dirname(tlog), "salamand.lastbuildstate")
    try:
        m = re.search(r"VCToolArchitecture=(\w+)", read_text(state))
        if m:
            return m.group(1)
    except OSError:
        pass
    return "Native32Bit"


def find_vcvars(host="Native32Bit"):
    vswhere = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"),
                           "Microsoft Visual Studio", "Installer", "vswhere.exe")
    if os.path.exists(vswhere):
        try:
            inst = subprocess.run([vswhere, "-latest", "-products", "*", "-requires",
                                   "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                   "-property", "installationPath"],
                                  capture_output=True, text=True, timeout=60).stdout.strip().splitlines()
            for p in inst:
                bat = "vcvars64.bat" if host == "Native64Bit" else "vcvarsx86_amd64.bat"
                v = os.path.join(p, "VC", "Auxiliary", "Build", bat)
                if os.path.exists(v):
                    return v
        except (OSError, subprocess.SubprocessError):
            pass
    return None


def private_copies(options, scratch):
    """The options with the precompiled header (/Fp) and its PDB (/Fd) replaced by copies in the
    scratch folder: even a syntax check writes into the PDB of a /ZI build."""
    out = []
    for tok in options:
        for sw in ("/Fp", "/Fd"):  # case matters: /fp:precise is another switch
            if tok.startswith(sw):
                path = tok[len(sw):].strip('"')
                if sw == "/Fd" and (path.endswith("\\") or os.path.isdir(path)):
                    path = os.path.join(path, "vc143.pdb")
                if not os.path.exists(path):
                    return None, "%s names a missing file: %s" % (sw, path)
                copy = os.path.join(scratch, os.path.basename(path))
                shutil.copy2(path, copy)
                if sw == "/Fd":
                    idb = os.path.splitext(path)[0] + ".idb"
                    if os.path.exists(idb):
                        shutil.copy2(idb, os.path.splitext(copy)[0] + ".idb")
                tok = tok[: len(sw)] + '"%s"' % copy
                break
        out.append(tok)
    return out, None


def compile_scratch(project_dir, options, source_text, scratch, host):
    src = os.path.join(scratch, "tc520_control.cpp")
    with open(src, "w", encoding="utf-8-sig", newline="\r\n") as f:
        f.write(source_text)
    rsp = os.path.join(scratch, "tc520_control.rsp")
    with open(rsp, "w", encoding="utf-8") as f:
        f.write(" ".join(options + ['"%s"' % src]))
    # always the compiler the build used (an x64-hosted cl on PATH cannot read the precompiled
    # header of the x86-hosted one: fatal error C1853)
    vcvars = find_vcvars(host)
    if vcvars is None:
        return None, "the Visual C++ compiler (vcvars for %s) was not found" % host
    cmd = 'call "%s" >nul 2>&1 && cl @"%s"' % (vcvars, rsp)
    proc = subprocess.run("cmd /d /c \"%s\"" % cmd, cwd=project_dir, capture_output=True, text=True,
                          errors="replace", timeout=600, shell=False)
    return proc.returncode, proc.stdout + proc.stderr


def run_negative_control(root, config, portable, build_dir):
    if build_dir is None:
        build_dir = os.environ.get("OPENSAL_BUILD_DIR") or os.path.join(root, "build")
    tlog = find_tlog(build_dir, config, portable)
    if tlog is None:
        print("check_cp_calls negative control: FAILED - no recorded compile of the core for %s%s under %s (build it first)"
              % (config, " portable" if portable else "", build_dir))
        return 1
    cmd = recorded_options(tlog)
    if cmd is None or "/YU" not in cmd.upper():
        print("check_cp_calls negative control: FAILED - %s holds no precompiled-header compile of src\\salamdr1.cpp" % tlog)
        return 1
    options = strip_options(cmd)
    host = recorded_host(tlog)
    project_dir = os.path.join(root, "src", "vcxproj")
    scratch = tempfile.mkdtemp(prefix="tc520nc_")
    failed = 0
    try:
        options, err = private_copies(options, scratch)
        if options is None:
            print("check_cp_calls negative control: FAILED - " + err)
            return 1
        for name, text, must_fail in (("added CreateFile", NEG_SOURCE, True),
                                      ("added ::GetDriveTypeA", NEG_SOURCE_DIRECT, True),
                                      ("marked CreateFile", POS_SOURCE, False)):
            code, out = compile_scratch(project_dir, options, text, scratch, host)
            if code is None:
                print("check_cp_calls negative control: FAILED - " + out)
                return 1
            has_4995 = re.search(r"error C4995", out) is not None
            if must_fail:
                ok = code != 0 and has_4995
            else:
                ok = code == 0 and "C4995" not in out
            print("  %-22s exit %d, error C4995 %s - %s" % (name, code, "yes" if has_4995 else "no", "PASS" if ok else "FAIL"))
            if not ok:
                failed += 1
                print("\n".join("    " + l for l in out.strip().splitlines()[-12:]))
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    if failed:
        print("check_cp_calls negative control: FAILED (%s%s) - the compiler does not refuse code-page calls" % (config, " portable" if portable else ""))
        return 1
    print("check_cp_calls negative control: OK (%s%s: an added call fails, a marked one compiles)" % (config, " portable" if portable else ""))
    return 0


def main(argv):
    args = argv[1:]
    if any(a in ("--help", "-h", "/?") for a in args):
        print(__doc__.strip())
        return 0
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    if "--root" in args:
        i = args.index("--root")
        root = os.path.abspath(args[i + 1])
        del args[i:i + 2]
    if "--self-test" in args:
        return run_self_test()
    if "--list" in args:
        return run_list(root)
    if "--negative-control" in args:
        config = "Debug"
        if "--config" in args:
            config = args[args.index("--config") + 1]
            if config.lower() not in ("debug", "release"):
                print("check_cp_calls: --config is Debug or Release")
                return 2
            config = config.capitalize()
        build_dir = None
        if "--build-dir" in args:
            build_dir = args[args.index("--build-dir") + 1]
        return run_negative_control(root, config, "--portable" in args, build_dir)
    if args:
        print("check_cp_calls: unknown argument(s): %s (see --help)" % " ".join(args))
        return 2
    code, _ = run_scan(root)
    return code


if __name__ == "__main__":
    sys.exit(main(sys.argv))
