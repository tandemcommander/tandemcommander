#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Pavel Stupka
# SPDX-License-Identifier: GPL-2.0-or-later
r"""Feature 525: the number of fixed path-sized buffers in the core can only fall.

A character array of MAX_PATH (or a size derived from it) that a user's path flows through is a limit
of 259 bytes Windows does not have, or a cut path; one of SAL_MAX_PATH_UTF8 (98,302 bytes) on the
stack can end the program in nested calls. Paths belong on the heap: CSalHeapArray
(src/common/salpathbuf.h) for a buffer some function fills, CSalPathBuf (salpath.h) or
CSalHeapString (salheapstr.h) for a path that is built.

Every array that is left is listed in tools/path_buffers.tsv, one line each:
    file <TAB> scope <TAB> name <TAB> size <TAB> count <TAB> class <TAB> reason
    scope   the enclosing function, or the structure (struct:Name), or - for a global
    class   path      a user's path flows through it - the reason names the contract or limit of
                      Windows that keeps it
            name      one name (a component, at most 255 units), never a path
            root      a drive or share root, a volume name, a mount point's volume
            system    a folder or file of Windows or of this program, not chosen by the user
            text      a message, registry key, mask or another text that is no path
The build fails (exit 1) when
  * an array is not listed or its count grew (new code uses a heap type instead),
  * a listed one is gone or its count fell (shorten the list - the number can only fall),
  * an array of the long-path size (SAL_MAX_PATH_UTF8, SAL_MAX_PATH_W) is on the stack - never listed,
  * a class is unknown or a reason is missing,
  * a heap buffer (CSalMaxPathBuffer, CSalHeapArray) of a function is never compared with NULL (itself
    or the pointer it is assigned to): low memory is an error, not an empty path,
  * sizeof() or _countof() is taken of such a buffer (the size of a pointer) - use Size(),
  * a structure that holds an array of the long-path size is a local object, or a path size is hidden in a
    typedef of an array, std::array or _alloca.
Not seen: sizeof() of a pointer to a heap buffer, a CSalHeapString whose failed Copy()/Printf() is ignored,
a structure inside another structure, other literal sizes (512, 1024, 4096).
A single exception to add an entry is a buffer that is no path: list it with its class and reason in
the same change.

Scope: src\*.cpp|*.h and src\common\*.cpp|*.h (not common\dep\, common\webhost\). An array counts when
its size names MAX_PATH / _MAX_PATH, a macro or constant defined through them, or is a literal 259-261,
519-521, 1040 or 32000 and more.

Usage:
  python tools/check_path_buffers.py               check; exit 1 on a finding
  python tools/check_path_buffers.py --summary     the numbers by class
  python tools/check_path_buffers.py --list        every array found, with its line (file:line)
  python tools/check_path_buffers.py --drop-stale  remove the entries that are gone, lower fallen counts
  python tools/check_path_buffers.py --self-test   the scanner's own fixtures
"""

import glob
import os
import re
import sys
from collections import OrderedDict, namedtuple

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
LIST_REL = "tools/path_buffers.tsv"
CLASSES = ("path", "name", "root", "system", "text")
BASE_TOKENS = {"MAX_PATH", "_MAX_PATH", "SAL_MAX_PATH_UTF8", "SAL_MAX_PATH_W"}
LONG_TOKENS = {"SAL_MAX_PATH_UTF8", "SAL_MAX_PATH_W"}
TYPES = r"(?:char|WCHAR|TCHAR|CHAR|wchar_t|OLECHAR|unsigned\s+char|BYTE|char8_t|char16_t)"

Found = namedtuple("Found", "file line scope kind name size long")


BLANK_RE = re.compile(
    r"""//(?:[^\n\\]|\\\n|\\)*"""            # a line comment, also one continued by a backslash
    r"""|/\*.*?(?:\*/|\Z)"""
    r"""|(?<![A-KM-TV-Za-tv-z_])R"([^()\\\s]{0,16})\(.*?\)\1\""""
    r"""|"(?:\\.|[^"\\\n])*(?:"|(?=\n)|\Z)"""
    r"""|(?<![0-9])'(?:\\.|[^'\\\n])*(?:'|(?=\n)|\Z)""", re.S)


def blank(text):
    """comments and literals replaced (newlines kept), so offsets and lines stay"""
    return BLANK_RE.sub(lambda m: re.sub(r"[^\n]", " " if m.group(0)[0] == "/" else "_", m.group(0)), text)


def words(expr):
    return set(re.findall(r"[A-Za-z_]\w*", expr))


def derived_names(texts):
    """macros and integer constants whose value is defined through a path size; the long ones apart"""
    defs = {}
    for t in texts:
        joined = re.sub(r"\\\n", "  ", t)
        for m in re.finditer(r"^[ \t]*#[ \t]*define[ \t]+(\w+)[ \t]+(.+)$", joined, re.M):
            defs.setdefault(m.group(1), set()).update(words(m.group(2)))
        for m in re.finditer(r"\bconst(?:expr)?\s+(?:static\s+)?(?:int|DWORD|size_t|unsigned|UINT|long)\s+(\w+)\s*=\s*([^;{}]+);", joined):
            defs.setdefault(m.group(1), set()).update(words(m.group(2)))
        for m in re.finditer(r"\benum\b[^{;]*\{([^}]*)\}", joined):
            for e in re.finditer(r"(\w+)\s*=\s*([^,]+)", m.group(1)):
                defs.setdefault(e.group(1), set()).update(words(e.group(2)))
    sized, longs = set(BASE_TOKENS), set(LONG_TOKENS)
    grown = True
    while grown:
        grown = False
        for name, ws in defs.items():
            if name not in sized and ws & sized:
                sized.add(name)
                grown = True
            if name not in longs and ws & longs:
                longs.add(name)
                grown = True
    return sized, longs


def literal_sizes(expr):
    vals = []
    for m in re.finditer(r"(?<![\w.])(0[xX][0-9a-fA-F]+|\d+)[uUlL]*(?![\w.])", expr):
        vals.append(int(m.group(1), 0) if m.group(1)[:2] in ("0x", "0X") else int(m.group(1)))
    return vals


def size_kind(dims, sized, longs):
    """None (not a path size) / False (classic) / True (long)"""
    ws = words(dims)
    if ws & longs:
        return True
    lit = literal_sizes(dims)
    if any(v >= 32000 for v in lit):
        return True
    if ws & sized or any(v in (259, 260, 261, 519, 520, 521, 1040) for v in lit):
        return False
    return None


HEAP_RE = re.compile(r"(?:CSalMaxPathBuffer\b|CSalHeapArray\s*<[^;{}]*?>)\s*(\w+(?:\s*,\s*\w+)*)\s*;")


def heap_findings(rel, code, start, m, line_of):
    """the rules for a heap buffer declared in a function: 'code' from the declaration to the end of its block"""
    depth, end = 0, m.end()
    while end < len(code):
        if code[end] == "{":
            depth += 1
        elif code[end] == "}":
            depth -= 1
            if depth < 0:
                break
        end += 1
    body = code[m.end():end]
    out = []
    for name in re.split(r"\s*,\s*", m.group(1)):
        s = re.search(r"\b(sizeof|_countof|ARRAYSIZE)\s*\(\s*%s\s*\)" % name, body)
        if s:
            out.append("%s:%d: %s(%s): the size of a pointer - use %s.Size()" % (
                rel, line_of(m.end() + s.start()), s.group(1), name, name))
        aliases = {name} | set(re.findall(r"\b(\w+)\s*=\s*(?:\(char\*\)\s*)?%s(?:\.Get\(\))?\s*[;,]" % name, body))
        if not any(re.search(r"\b%s(?:\.Get\(\))?\s*[=!]=\s*(?:NULL|nullptr)\b|!\s*%s\b(?!\s*\[)" % (a, a), body) for a in aliases):
            out.append("%s:%d: '%s' is never compared with NULL - a failed allocation is an error of the operation" % (
                rel, line_of(start), name))
    return out


DECL_RE = re.compile(r"(?<![\w:])" + TYPES + r"\b(?!\s*[)>*]\s*[)>])")
ARRAY_RE = re.compile(r"\s*(?:const\s+)?(?:\*\s*)*(\w+(?:::\w+)*)\s*((?:\[[^\[\]]*(?:\[[^\[\]]*\][^\[\]]*)*\]\s*)*)")


# all scan() looks at: brackets, ';' and the first letter of a type it knows
TOKEN_RE = re.compile(r"[(){};]|(?<![\w:])(?:" + TYPES[3:-1] + r"|CSalMaxPathBuffer|CSalHeapArray)\b")


def scan(rel, text, sized, longs, heap=None):
    code = blank(text)
    # preprocessor lines are no code; #else restores the brace state of its #if
    lines = code.split("\n")
    marks = {}
    pos = 0
    cont = False
    for idx, ln in enumerate(lines):
        s = ln.lstrip()
        if cont or s.startswith("#"):
            m = re.match(r"#\s*(\w+)", s)
            if m and not cont:
                marks[pos] = m.group(1)
            cont = ln.rstrip().endswith("\\")
            lines[idx] = " " * len(ln)
        else:
            cont = False
        pos += len(ln) + 1
    code = "\n".join(lines)
    found = []
    stack = []       # (kind, name)
    saved = []
    stmt = 0         # start of the current statement
    paren = 0
    line_of = lambda p: code.count("\n", 0, p) + 1
    i, n = 0, len(code)
    mark_at = sorted(marks)
    while i < n:
        t = TOKEN_RE.search(code, i)
        nxt = t.start() if t else n
        while mark_at and mark_at[0] <= nxt:
            w = marks[mark_at.pop(0)]
            if w in ("if", "ifdef", "ifndef"):
                saved.append((list(stack), paren))
            elif w in ("else", "elif") and saved:
                stack, paren = list(saved[-1][0]), saved[-1][1]
            elif w == "endif" and saved:
                saved.pop()
        if t is None:
            break
        i = nxt
        c = code[i]
        if c == "(":
            paren += 1
        elif c == ")":
            paren = max(0, paren - 1)
        elif c == "{":
            head = code[stmt:i]
            m = re.search(r"\b(struct|class|union)\b(?:\s+(?:__declspec\([^)]*\)|alignas\([^)]*\)))?\s*(\w*)\s*(?:final\s*)?(?::[^:(){}][^(){}]*)?$", head)
            if m:
                stack.append(("struct", m.group(2) or "(unnamed)", paren))
            elif re.search(r"\bnamespace\b[^;(]*$|\bextern\s+_+\s*$|\benum\b[^;()]*$", head):
                stack.append(("ns", "", paren))
            else:
                if any(k == "func" for k, _, _ in stack):
                    stack.append(("block", "", paren))
                else:
                    f = re.search(r"([~\w]+(?:\s*::\s*[~\w]+)*)\s*\(", head)
                    stack.append(("func", re.sub(r"\s+", "", f.group(1)) if f else "(init)", paren))
            paren = 0
            stmt = i + 1
        elif c == "}":
            if stack:
                paren = stack.pop()[2]
            stmt = i + 1
        elif c == ";" and paren == 0:
            stmt = i + 1
        elif paren == 0 and (c.isalpha() or c == "_") and not (i and (code[i - 1].isalnum() or code[i - 1] in "_:")):
            h = HEAP_RE.match(code, i) if c == "C" and heap is not None else None
            if h and stack and stack[-1][0] != "struct":
                heap += heap_findings(rel, code, i, h, line_of)
            m = DECL_RE.match(code, i)
            if m:
                before = code[stmt:i]
                if re.search(r"\b(new|return|sizeof|typedef|extern|case)\b[^,;]*$", before):
                    i = m.end()
                    continue
                p = m.end()
                head = False
                while True:
                    a = ARRAY_RE.match(code, p)
                    if not a or not a.group(1):
                        break
                    dims = a.group(2).strip()
                    if dims:
                        k = size_kind(dims, sized, longs)
                        if k is not None:
                            funcs = [x for x in stack if x[0] == "func"]
                            inner = stack[-1][0] if stack else ""
                            structs = [x for x in stack if x[0] == "struct"]
                            if inner == "struct":
                                scope, kind = "struct:" + structs[-1][1], "member"
                            elif funcs:
                                name = funcs[-1][1]
                                if structs and "::" not in name:
                                    name = structs[-1][1] + "::" + name
                                scope = name
                                kind = "static" if re.search(r"\b(static|thread_local)\b", before) else "local"
                            else:
                                scope, kind = "-", "global"
                            found.append(Found(rel, line_of(a.start(1)), scope, kind, a.group(1),
                                               re.sub(r"\s+", "", dims), k))
                    p = a.end()
                    # skip an initialiser up to ',' or ';' of this declaration
                    # ("(" or "{" without "=" is the head of a function that returns a char* - its body is read on)
                    depth, equals, head = 0, False, False
                    while p < n:
                        ch = code[p]
                        if depth == 0 and ch == "=":
                            equals = True
                        if depth == 0 and ch in "({" and not equals:
                            head = True
                            break
                        if ch in "([{":
                            depth += 1
                        elif ch in ")]}":
                            if depth == 0:
                                break
                            depth -= 1
                        elif depth == 0 and ch in ",;":
                            break
                        elif depth == 0 and ch in "&|?<>" :
                            break
                        p += 1
                    if p < n and code[p] == "," and not head:
                        p += 1
                        continue
                    break
                if code[p:p + 1] == ";" and not head:
                    # the whole declaration is read
                    inner = code[m.end():p]
                    if inner.count("(") == inner.count(")") and inner.count("{") == inner.count("}") and not any(
                            q in marks for q in range(m.end(), p)):
                        i = p
                        continue
                i = m.end()
                continue
        i += 1
    return found


OTHER_RE = re.compile(r"\btypedef\s+(?:const\s+)?%s\s+\w+\s*\[([^\]]*)\]|\bstd::array\s*<\s*%s\s*,([^<>;]*)>|"
                      r"\b_?(?:malloca|alloca)\s*\(([^;]*)\)\s*;" % (TYPES, TYPES))


def other_findings(rel, text, sized, longs, big):
    """forms scan() does not list: they are refused (nobody uses them) - an array type, std::array and
    _alloca of a path size, and a structure that holds a long array as a local object"""
    code = blank(text)
    line_of = lambda p: code.count("\n", 0, p) + 1
    out = []
    for m in OTHER_RE.finditer(code):
        dims = next(g for g in m.groups() if g is not None)
        if size_kind(dims, sized, longs) is not None:
            out.append("%s:%d: '%s': a path-sized buffer in a form this check does not list - use a heap type or a "
                       "plain array" % (rel, line_of(m.start()), re.sub(r"\s+", " ", m.group(0))[:80]))
    if big:
        for m in re.finditer(r"(?:^[ \t]+|[;{}]\s*)(?:const\s+)?(%s)\s+(\w+)\s*(?:[;=,{\[]|\([^;]*\)\s*;)" % "|".join(sorted(big)), code, re.M):
            if not code[code.rfind("\n", 0, m.start(1)) + 1:][:1].isspace():
                continue  # no indent: a global object
            out.append("%s:%d: '%s %s': the structure holds an array of the long-path size, a local one is 98 KB or more "
                       "of stack - allocate it" % (rel, line_of(m.start(1)), m.group(1), m.group(2)))
    return out


def core_files(root):
    out = []
    for d in ("src", "src/common"):
        for ext in ("*.cpp", "*.h"):
            out += glob.glob(os.path.join(root, d, ext))
    return sorted(os.path.relpath(p, root).replace("\\", "/") for p in out)


def read(root, rel):
    with open(os.path.join(root, rel), encoding="utf-8-sig", errors="replace", newline="") as f:
        return f.read().replace("\r\n", "\n")


def scan_tree(root, heap=None):
    texts = OrderedDict((rel, read(root, rel)) for rel in core_files(root))
    sized, longs = derived_names([blank(t) for t in texts.values()])
    out = []
    for rel, t in texts.items():
        out += scan(rel, t, sized, longs, heap)
    if heap is not None:
        big = {f.scope[7:] for f in out if f.long and f.kind == "member" and f.scope.startswith("struct:")}
        # a class of a header that holds such a structure is as big itself
        heads = [blank(t) for rel, t in texts.items() if rel.endswith(".h")]
        grown = True
        while grown and big:
            grown = False
            member = re.compile(r"^[ \t]+(?:%s)[ \t]+\w+(?:\[[^\]]*\])?;" % "|".join(sorted(big)), re.M)
            for code in heads:
                for m in member.finditer(code):
                    owner = None
                    for o in re.finditer(r"^(?:class|struct)\s+(\w+)[^;{]*\{", code[:m.start()], re.M):
                        owner = o.group(1)
                    if owner and owner not in big:
                        big.add(owner)
                        grown = True
        for rel, t in texts.items():
            # in a header it is a member (handled above), not a local object
            heap += other_findings(rel, t, sized, longs, big if rel.endswith(".cpp") else set())
    return out


def key(f):
    return (f.file, f.scope, f.name, f.size)


def load_list(root):
    rows, bad = OrderedDict(), []
    path = os.path.join(root, LIST_REL)
    if not os.path.isfile(path):
        return rows, ["%s: missing" % LIST_REL]
    with open(path, encoding="utf-8") as fh:
        for no, ln in enumerate(fh, 1):
            ln = ln.rstrip("\r\n")
            if not ln or ln.startswith("#"):
                continue
            c = ln.split("\t")
            if len(c) != 7 or not c[4].isdigit() or int(c[4]) < 1:
                bad.append("%s:%d: a line has 7 columns: file, scope, name, size, count, class, reason" % (LIST_REL, no))
                continue
            k = tuple(c[:4])
            if k in rows:
                bad.append("%s:%d: listed twice: %s" % (LIST_REL, no, " ".join(k)))
            if c[5] not in CLASSES:
                bad.append("%s:%d: unknown class '%s' (one of %s)" % (LIST_REL, no, c[5], ", ".join(CLASSES)))
            if len(c[6].split()) < 2:
                bad.append("%s:%d: the reason is missing" % (LIST_REL, no))
            rows[k] = [int(c[4]), c[5], c[6]]
    return rows, bad


def save_list(root, rows):
    path = os.path.join(root, LIST_REL)
    head = []
    if os.path.isfile(path):
        with open(path, encoding="utf-8") as fh:
            head = [l.rstrip("\r\n") for l in fh if l.startswith("#")]
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        for l in head:
            fh.write(l + "\n")
        for k in sorted(rows):
            r = rows[k]
            fh.write("\t".join(list(k) + [str(r[0]), r[1], r[2]]) + "\n")


def compare(found, rows):
    out = []
    groups = OrderedDict()
    for f in found:
        groups.setdefault(key(f), []).append(f)
    for k, fs in groups.items():
        for f in fs:
            if f.long and f.kind == "local":
                out.append("%s:%d: '%s%s' in %s: a buffer of the long-path size on the stack - use CSalHeapArray "
                           "(src/common/salpathbuf.h)" % (f.file, f.line, f.name, f.size, f.scope))
        if all(f.long and f.kind == "local" for f in fs):
            continue
        have = rows.get(k, [0])[0]
        if len(fs) > have:
            out.append("%s:%d: '%s%s' in %s: a new fixed path-sized buffer (%d, listed %d) - a path belongs on the heap "
                       "(CSalMaxPathBuffer, CSalHeapArray, CSalPathBuf, CSalHeapString); a buffer that is no path is added to %s with its "
                       "class and reason" % (fs[-1].file, fs[-1].line, k[2], k[3], k[1], len(fs), have, LIST_REL))
        elif len(fs) < have:
            out.append("%s: %s %s%s: listed %d, found %d - lower the count (--drop-stale)" % (LIST_REL, k[0], k[2], k[3], have, len(fs)))
    for k in rows:
        if k not in groups:
            out.append("%s: %s %s%s in %s is gone - remove the entry (--drop-stale)" % (LIST_REL, k[0], k[2], k[3], k[1]))
    return out


def self_test_other():
    text = ("struct CBig\n{\n    char P[SAL_MAX_PATH_UTF8];\n};\nvoid F()\n{\n    CBig one;\n    CBig* two = new CBig;\n"
            "    static CBig three;\n    typedef char T[MAX_PATH];\n    std::array<char, MAX_PATH> a;\n"
            "    char* p = (char*)_alloca(2 * MAX_PATH);\n    std::array<int, 4> b;\n    CBig f, g;\n"
            "    const CBig h;\n    CBig i[2];\n    if (x) { CBig j; }\n}\nCBig Global;\n")
    sized, longs = derived_names([text])
    return len(other_findings("t.cpp", text, sized, longs, {"CBig"})) == 8


def self_test():
    src = r'''
#define MY_LEN (2 * MAX_PATH)
#define MY_LONG (SAL_MAX_PATH_UTF8 + 4)
extern char Ext[MAX_PATH];
char Glob[MAX_PATH] = "";
struct CItem { int A; char Path[MY_LEN]; };
class CThing : public CBase
{
    char M[3 * MAX_PATH + 1];
    void Inl() { WCHAR inl[MAX_PATH]; }
};
void Param(char p[MAX_PATH], int x);
BOOL CThing::Run(const char* a)
{
    // char comment[MAX_PATH];
    const char* s = "char str[MAX_PATH];";
    char a1[MAX_PATH], a2[MAX_PATH + 5], ok[20];
    static char st[MAX_PATH];
    for (int i = 0; i < 3; i++) { char deep[MY_LONG]; WCHAR two['Z' - 'A'][MAX_PATH]; }
    char* h = new char[MAX_PATH];
    char lit[260] = {0}; char other[500];
#ifdef X
    if (a) {
#else
    if (s) {
#endif
        wchar_t spl[MAX_PATH]
            = L"";
    }
    return sizeof(a1) > MAX_PATH;
}
void After() { char z[32767]; }
const char* WINAPI Ret(HWND w) { char r1[MAX_PATH]; return NULL; }
WCHAR* CThing::Ret2()
{
    char r2[MAX_PATH] = "", *q = NULL, r3[MAX_PATH];
}
'''
    sized, longs = derived_names([blank(src)])
    got = [(f.scope, f.kind, f.name, f.long) for f in scan("t.cpp", src, sized, longs)]
    want = [("-", "global", "Glob", False), ("struct:CItem", "member", "Path", False),
            ("struct:CThing", "member", "M", False), ("CThing::Inl", "local", "inl", False),
            ("CThing::Run", "local", "a1", False), ("CThing::Run", "local", "a2", False),
            ("CThing::Run", "static", "st", False), ("CThing::Run", "local", "deep", True),
            ("CThing::Run", "local", "two", False), ("CThing::Run", "local", "lit", False),
            ("CThing::Run", "local", "spl", False), ("After", "local", "z", True),
            ("Ret", "local", "r1", False), ("CThing::Ret2", "local", "r2", False), ("CThing::Ret2", "local", "r3", False)]
    fails = 0
    if got != want:
        fails += 1
        print("self-test FAILED\n got  %s\n want %s" % (got, want))
    f = [Found("t.cpp", 1, "F", "local", "a", "[MAX_PATH]", False)]
    k = key(f[0])
    cases = [(f, {k: [1, "path", "x y"]}, 0), (f, {}, 1), (f * 2, {k: [1, "path", "x y"]}, 1),
             (f, {k: [2, "path", "x y"]}, 1), ([], {k: [1, "path", "x y"]}, 1),
             ([f[0]._replace(long=True)], {k: [1, "path", "x y"]}, 1)]
    for no, (fs, rows, n) in enumerate(cases):
        if len(compare(fs, rows)) != n:
            fails += 1
            print("self-test FAILED: case %d gives %s" % (no, compare(fs, rows)))
    hs = '''
void A() { CSalMaxPathBuffer p; if (p == NULL) return; Use(p, p.Size()); }
void B() { CSalMaxPathBuffer b1, b2; char* q = b1; if (q == NULL || b2.Get() == NULL) return; }
void C() { CSalMaxPathBuffer n; Use(n); }
void D() { CSalHeapArray<char, SAL_MAX_PATH_UTF8 + 4> s; if (!s) return; Use(s, sizeof(s)); }
class E { CSalMaxPathBuffer Member; };
'''
    heap = []
    scan("h.cpp", hs, sized, longs, heap)
    if len(heap) != 2 or "'n'" not in heap[0] or "sizeof(s)" not in heap[1]:
        fails += 1
        print("self-test FAILED: heap rules give %s" % heap)
    cases.append(None)
    if not self_test_other():
        fails += 1
        print("self-test FAILED: the other forms (typedef, std::array, _alloca, a structure with a long array)")
    cases.append(None)
    print("self-test: %d checks, %d failed" % (1 + len(cases), fails))
    return 1 if fails else 0


def main(argv):
    if "--help" in argv or "-h" in argv:
        print(__doc__)
        return 0
    if "--self-test" in argv:
        return self_test()
    root = ROOT
    if "--root" in argv:
        root = argv[argv.index("--root") + 1]
    heap = []
    found = scan_tree(root, heap)
    if "--heap" in argv:  # only the rules for heap buffers (while the list is made)
        print("\n".join(heap))
        return 1 if heap else 0
    if "--list" in argv:
        for f in found:
            print("%s:%d\t%s\t%s\t%s\t%s\t%s" % (f.file, f.line, f.scope, f.kind, f.name, f.size, "LONG" if f.long else ""))
        return 0
    rows, bad = load_list(root)
    if "--drop-stale" in argv:
        count = {}
        for f in found:
            count[key(f)] = count.get(key(f), 0) + 1
        for k in list(rows):
            if k not in count:
                del rows[k]
            else:
                rows[k][0] = min(rows[k][0], count[k])
        save_list(root, rows)
        print("%s: %d entries" % (LIST_REL, len(rows)))
        return 0
    if "--summary" in argv:
        by = {}
        for r in rows.values():
            by[r[1]] = by.get(r[1], 0) + r[0]
        print("%d fixed path-sized buffers in the core: %s" % (len(found), ", ".join("%s %d" % (c, by.get(c, 0)) for c in CLASSES)))
        print("on the stack with the long-path size: %d" % sum(1 for f in found if f.long and f.kind == "local"))
        return 0
    problems = bad + compare(found, rows) + heap
    for p in problems:
        print(p)
    print("path buffers (feature 525): %d fixed, %d listed, %d finding(s)" % (
        len(found), sum(r[0] for r in rows.values()), len(problems)))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
