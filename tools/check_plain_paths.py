#!/usr/bin/env python3
r"""Plain path check (feature 545): no shipped plug-in gives Windows a path that Windows reads as another one.

Windows reads "twin." and "twin " as "twin" and "CON" as a device, also in the middle of a path: a delete, a
copy or an open of the plain path works on ANOTHER file. The exact form (\\?\...) is taken as it is written.
This check looks at every call of a listed Windows function (files, folders, shell, modules, programs) in the
sources of the shipped plug-ins, their helper programs, the shell extension and src\plugins\shared - the same
files as tools\check_cp_calls.py. The path argument of a file function passes when it is
  * NULL, a string literal or MAKEINTRESOURCE,
  * a call of a known converter to the exact form (CONVERTERS below), or a variable of a type that holds it,
  * a variable of the same function that only these fill.
Everything else needs a mark, on the line of the call, in its statement or on the line before it:
        // plain path: <reason of at least three words>
A function of the shell or one that starts a program (always_mark below) needs the mark always: there is no
exact form it would take, so the reason says what was checked before (SalPathWin32Alters) or why the path
cannot hold such a name. A mark without a reason, or one that guards nothing, is a finding.

How to put a finding right (specs/545-plugin-exact-names/contracts/plain-path-mark.md):
  a file function      give it SplU8ToWExtAlloc(path) / SalExactPathWAlloc(wide path)
  shell, a program     ask SalPathWin32Alters(path) first and refuse with a message (or use only the name)
  plain is right       the mark with the reason

Usage: python tools/check_plain_paths.py               check the tree; exit 0 = nothing found, 1 = findings
       python tools/check_plain_paths.py --list        every place with its judgement
       python tools/check_plain_paths.py --self-test   check the rules on built-in examples
       python tools/check_plain_paths.py --help        this text
"""
import multiprocessing
import os
import re
import sys

import check_cp_calls as cp

# function (without A / W) -> the arguments that hold a path; None = always a mark (always_mark)
FUNCTIONS = {
    "CreateFile": (0,), "CreateFile2": (0,), "DeleteFile": (0,), "MoveFile": (0, 1), "MoveFileEx": (0, 1),
    "MoveFileWithProgress": (0, 1), "CopyFile": (0, 1), "CopyFileEx": (0, 1), "CopyFile2": (0, 1),
    "ReplaceFile": (0, 1, 2), "CreateDirectory": (0,), "CreateDirectoryEx": (0, 1), "RemoveDirectory": (0,),
    "GetFileAttributes": (0,), "GetFileAttributesEx": (0,), "SetFileAttributes": (0,), "FindFirstFile": (0,),
    "FindFirstFileEx": (0,), "FindFirstStream": (0,), "GetTempFileName": (0,), "CreateHardLink": (0, 1),
    "CreateSymbolicLink": (0,), "GetVolumeInformation": (0,), "GetDriveType": (0,), "GetDiskFreeSpace": (0,),
    "GetDiskFreeSpaceEx": (0,), "GetVolumePathName": (0,), "GetVolumeNameForVolumeMountPoint": (0,),
    "FindFirstChangeNotification": (0,), "GetFileSecurity": (0,), "SetFileSecurity": (0,),
    "GetNamedSecurityInfo": (0,), "SetNamedSecurityInfo": (0,), "TreeSetNamedSecurityInfo": (0,),
    "GetCompressedFileSize": (0,), "GetShortPathName": (0,), "GetLongPathName": (0,), "GetBinaryType": (0,),
    "GetFileVersionInfoSize": (0,), "GetFileVersionInfo": (0,), "GetFileVersionInfoSizeEx": (1,),
    "GetFileVersionInfoEx": (1,), "EncryptFile": (0,), "DecryptFile": (0,), "FileEncryptionStatus": (0,),
    "GetPrivateProfileString": (5,), "GetPrivateProfileInt": (3,), "GetPrivateProfileSection": (3,),
    "WritePrivateProfileString": (3,), "RegLoadKey": (2,), "RegSaveKey": (1,), "RegSaveKeyEx": (1,),
    "RegRestoreKey": (1,), "MapFileAndCheckSum": (0,), "AddFontResource": (0,), "AddFontResourceEx": (0,),
    "LoadCursorFromFile": (0,), "SHCreateStreamOnFile": (0,), "SHCreateStreamOnFileEx": (0,),
    "PathFileExists": (0,), "PathIsDirectory": (0,), "StgOpenStorage": (0,), "StgOpenStorageEx": (0,),
    "StgCreateDocfile": (0,), "StgIsStorageFile": (0,), "WinVerifyTrustFile": (0,), "CreateFileTransacted": (0,),
    "_wfopen": (0,), "_wfopen_s": (1,), "_wfsopen": (0,), "_wfreopen": (0,), "_wopen": (0,), "_wsopen": (0,),
    "_wsopen_s": (1,), "_wstat": (0,), "_wstat64": (0,), "_wstati64": (0,), "_wremove": (0,), "_wunlink": (0,),
    "_wrename": (0, 1), "_waccess": (0,), "_waccess_s": (0,), "_wmkdir": (0,), "_wrmdir": (0,),
    "_wfindfirst": (0,), "_wfindfirst64": (0,), "_wchmod": (0,), "CreateDecoderFromFilename": (0,),
    "InitializeFromFilename": (0,),
    # OWN: functions of the tree that give the path on as it is - the caller gives the exact form
    "SalReplaceWithTemp": (0, 1), "SalCreateTempNextTo": (0,), "SalGetFileIdentity": (0,), "SalPathIsGone": (0,),
    "SalReplaceTargetOfLink": (0,), "SalVolumeGuardForPaths": (0, 1), "BeginResourceUpdate": (0,),
    # always a mark: the shell, a program, a working folder, and what normalises a path itself
    "GetFullPathName": None, "SetCurrentDirectory": None, "LoadLibrary": None, "LoadLibraryEx": None,
    "ShellExecute": None, "ShellExecuteEx": None, "FindExecutable": None, "CreateProcess": None,
    "CreateProcessAsUser": None, "CreateProcessWithLogon": None, "CreateProcessWithToken": None, "WinExec": None,
    "SHFileOperation": None, "SHGetFileInfo": None, "SHParseDisplayName": None, "ParseDisplayName": None,
    "SHCreateItemFromParsingName": None, "SHCreateItemFromRelativeName": None, "ILCreateFromPath": None,
    "SHSimpleIDListFromPath": None, "SHObjectProperties": None, "SHOpenFolderAndSelectItems": None,
    "SHCreateDirectory": None, "SHCreateDirectoryEx": None,
    "ExtractIcon": None, "ExtractIconEx": None, "ExtractAssociatedIcon": None, "PrivateExtractIcons": None,
    "SHDefExtractIcon": None, "PlaySound": None, "HtmlHelp": None, "SearchPath": None, "URLDownloadToFile": None,
    "SetDllDirectory": None, "AddDllDirectory": None, "PathCanonicalize": None, "PathCchCanonicalize": None,
    "PathCchCanonicalizeEx": None, "_wsystem": None, "_wpopen": None, "_wchdir": None, "_wfullpath": None,
    "SetVirtualHostNameToFolderMapping": None, "CreateCoreWebView2EnvironmentWithOptions": None,
    "GetOpenFileName": None, "GetSaveFileName": None,
    "SetWorkingDirectory": None, "SHEmptyRecycleBin": None, "SHQueryRecycleBin": None,
}
# methods of COM objects: the only listed names looked at after '->' or '.'
METHODS = {"ParseDisplayName", "SetWorkingDirectory", "CreateDecoderFromFilename", "InitializeFromFilename",
           "SetVirtualHostNameToFolderMapping"}
# looked at only when the call says the name is a file
ONLY_WITH = {"LoadImage": ("LR_LOADFROMFILE", (1,)), "SHChangeNotify": ("SHCNF_PATH", None),
             "SHAddToRecentDocs": ("SHARD_PATH", None)}
# always a mark, but not for a name written in the code (a library of the system)
LITERAL_OK = {"LoadLibrary", "LoadLibraryEx"}
# the exact form of a path, or NULL
CONVERTERS = {"SplU8ToWExtAlloc", "SalExactPathWAlloc", "SalU8ToWExtAlloc", "GcExact",
              "LongW", "Full", "MakeExtPath",  # Portable Devices (and its test device), Markdown Viewer
              "CabPathToWExtAlloc", "WholeUnpackTargetW", "UndPathToWAlloc",  # UnCAB, UnISO, Undelete
              "ScanPathToW"}  # Disk Map
# a variable of these types holds the exact form
EXACT_TYPES = {"CLocalWidePath"}  # SFTP

# functions that fill a buffer given to them as it stands: what it holds then is not seen
FILLERS = (r"(?:wcscpy|wcsncpy|wcscat|wcsncat|lstrcpy|lstrcpyn|lstrcat|StringC[cb]h\w+|swprintf|vswprintf|_snwprintf|_vsnwprintf|wsprintf|"
           r"wvsprintf|memcpy|memmove|wmemcpy|wmemmove|GetWindowText|GetDlgItemText|GetModuleFileName\w*|GetTempPath\w*|GetTempFileName|"
           r"GetCurrentDirectory|GetFullPathName|GetLongPathName|GetShortPathName|GetFinalPathNameByHandle|GetEnvironmentVariable|"
           r"ExpandEnvironmentStrings|SHGetFolderPath|SHGetPathFromIDList\w*|SHGetSpecialFolderPath|LoadString|DragQueryFile|"
           r"MultiByteToWideChar|PathC\w+|PathA\w+|PathR\w+|SendDlgItemMessage|SendMessage)[AW]?(?:_s)?")
# functions of the tree that only read a string given to them (const std::wstring&)
READERS = {"WasWritten", "NoteWritten"}  # Portable Devices
# files of the C++ library: they take the path as it is written, always a mark - also under another name (an alias of the
# namespace, 'using'), where the calls themselves are not seen
STREAM_RE = re.compile(r"(?:\bstd::|(?<![\w:.>]))(?:basic_)?w?(?:[io]?fstream|filebuf)\b|\bstd::filesystem\b(?!::path\b)|"
                       r"\bnamespace\s+filesystem\b|\bIFileOperation\b")
STRINGS = r"(?:std::)?wstring"

MARK_RE = re.compile(r"plain path:\s*(.*?)\s*$")
CALL_RE = re.compile(r"(?<![\w])(%s)([AW]?)\s*\(" %
                     "|".join(sorted([*FUNCTIONS, *ONLY_WITH], key=len, reverse=True)))
# a listed function that is not called here (its address, another name for it): the call behind it is not seen
ADDRESS_RE = re.compile(r"(?<![\w:.>])(?:%s)[AW]?\b(?!\s*\()" % "|".join(sorted(FUNCTIONS, key=len, reverse=True)))
DECL_WORDS = {"return", "else", "do", "case", "throw", "co_return", "new", "delete", "and", "or", "not", "goto"}
NULLS = {"NULL", "nullptr", "0"}


def split_args(code, start):
    """([argument texts], end) of the call whose '(' is just before 'start'; (None, start) = no end found"""
    depth = 0
    beg = start
    args = []
    for i in range(start, len(code)):
        c = code[i]
        if c in "([{":
            depth += 1
        elif c in ")]}":
            if depth == 0:
                args.append(code[beg:i].strip())
                return args, i
            depth -= 1
        elif c == "," and depth == 0:
            args.append(code[beg:i].strip())
            beg = i + 1
    return None, start


def strip_outer(e):
    """'e' without casts, '&' and the parentheses around it"""
    while True:
        e = e.strip()
        m = re.match(r"\(\s*(?:const\s+)?(?:LPC?WSTR|LPC?TSTR|W?CHAR|wchar_t|void|LPVOID|LPCVOID)\s*(?:const\s*)?\**\s*\)\s*(?=[\w(&:\"])", e)
        if m:
            e = e[m.end():]
            continue
        if e.startswith("(") and e.endswith(")"):
            a, end = split_args(e, 1)
            if a is not None and end == len(e) - 1 and len(a) == 1:
                e = e[1:-1]
                continue
        return e


def ternary(e):
    """(condition, yes, no) of a top-level 'a ? b : c', else None"""
    depth = 0
    q = -1
    nested = 0
    for i, c in enumerate(e):
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        elif depth == 0 and c == "?":
            if q < 0:
                q = i
            else:
                nested += 1
        elif depth == 0 and c == ":" and q >= 0 and e[i - 1] != ":" and e[i + 1:i + 2] != ":":
            if nested == 0:
                return e[:q], e[q + 1:i], e[i + 1:]
            nested -= 1
    return None


def scope_start(code, pos):
    """where the function around 'pos' begins: the last '{' at the start of a line whose block still holds
    'pos'; blocks of a class, a namespace or extern "C" are looked into"""
    start = 0
    for indent in ("", "    ", "        "):
        beg = -1
        for m in re.finditer(r"^%s\{" % indent, code[start:pos], re.M):
            beg = start + m.start()
        if beg < 0:
            return start
        close = re.search(r"^%s\}" % indent, code[beg:pos], re.M)
        if close:  # that block has ended: 'pos' is between two blocks (a member initializer, a macro)
            return beg + close.end()
        # the text before the '{': back to the end of the previous declaration
        head = code[:beg].rstrip()
        k = max(head.rfind(";"), head.rfind("}"), head.rfind("\n\n"))
        start = beg
        if not re.search(r"\b(class|struct|namespace|extern)\b", head[k + 1:]) or "(" in head[k + 1:]:
            return k + 1
    return start


class Judge:
    """decides whether an expression is the exact form at one place of the code"""

    def __init__(self, code, pos):
        self.code = code[scope_start(code, pos):pos]

    def exact(self, e, seen=()):
        e = strip_outer(e)
        if e in NULLS:
            return "NULL"
        if re.match(r'^(?:L|u8|u|U|_T\(|TEXT\()?""', e):
            return "literal"
        if re.match(r"^MAKEINTRESOURCE[AW]?\s*\(", e):
            return "resource"
        t = ternary(e)
        if t:
            a, b = self.exact(t[1], seen), self.exact(t[2], seen)
            return (a if a not in ("NULL",) else b) if a and b else None
        # the exact form with something put behind it stays exact
        m = re.match(r"^\((.*)\)\s*\.\s*c_str\s*\(\s*\)$", e, re.S)
        if m and split_args(e, 1)[1] == e.rfind(")", 0, e.rfind(".")):
            e = m.group(1).strip()
        depth = 0
        for i, c in enumerate(e):
            depth += (c in "([{") - (c in ")]}")
            if c == "+" and depth == 0 and e[i + 1:i + 2] not in ("+", "=") and i > 0 and e[i - 1] != "+":
                # a pointer moved past the prefix is the plain path again
                left = strip_outer(e[:i])
                if re.match(r"\s*(?:\d|w?cslen\b|lstrlen|sizeof\b)", e[i + 1:]) or \
                   (re.fullmatch(r"\w+", left) and not self.is_string(left)):
                    return None
                return "exact" if self.exact(e[:i], seen) == "exact" else None
        m = re.match(r"^(?:\w+\(\)\s*(?:\.|->)\s*)?([\w:]+)\s*\(", e)
        if m and m.group(1).split("::")[-1] in CONVERTERS | EXACT_TYPES:
            args, end = split_args(e, m.end())
            if args is not None and re.fullmatch(r"(\s*\.\s*(c_str|get|Get|data)\s*\(\s*\))?\s*", e[end + 1:]):
                return "exact"
            return None
        m = re.match(r"^(\w+)(?:\s*(?:\.|->)\s*(?:c_str|get|Get|data)\s*\(\s*\))?$", e)
        if not m or m.group(1) in seen:
            return None
        return self.variable(m.group(1), seen + (m.group(1),))

    def is_string(self, name):
        """a std::wstring (or auto from GcExact and the like), not a pointer"""
        n = re.escape(name)
        return re.search(r"\b%s\s*&?\s*(?:\w+\s*(?:=[^;]*?)?,\s*)*%s\b|\bauto\s+%s\s*=\s*(?:GcExact|LongW|Full)\b" % (STRINGS, n, n), self.code)

    def variable(self, name, seen):
        n = re.escape(name)
        found = None
        # a parameter or the variable of a loop: what it holds comes from elsewhere
        if re.search(r"(?:\b(?:WCHAR|wchar_t|TCHAR)\s*(?:const\s*)?\*+\s*(?:const\s+)?|\bLPC?[WT]STR\s+|\b%s\s*&?\s+&?|\bauto\s*[&*]*\s*)"
                     r"%s\s*(?:\)|:(?!:))" % (STRINGS, n), self.code):
            return None
        # moved, or filled by a function that gets it as it stands
        if not self.is_string(name) and re.search(r"(?<![\w.])(?<!->)(?:%s\s*(?:\+\+|\+=)|\+\+\s*%s\b)" % (n, n), self.code):
            return None
        for m in re.finditer(r"(?<!\w)%s\s*\(" % FILLERS, self.code):
            args, _ = split_args(self.code, m.end())
            if args and re.match(r"Get(?:Short|Long|Full)Path|Expand", m.group(0)):
                args = [""] + args[1:]  # (the first one is only read)
            if args and any(re.fullmatch(r"(?:\([^()]*\)\s*)?%s(?:\.data\(\))?" % n, a) for a in args):
                # (copied from: the second argument of a copy is only read)
                if not (re.match(r"(?:wcs|lstr|memc|memm|wmem|StringC)", m.group(0)) and
                        not re.fullmatch(r"(?:\([^()]*\)\s*)?%s(?:\.data\(\))?" % n, args[0])):
                    return None
        if EXACT_TYPES:
            if re.search(r"\b(?:%s)\s+(?:\w+\s*(?:\([^;]*?\))?\s*,\s*)*%s\b" % ("|".join(sorted(EXACT_TYPES)), n), self.code):
                return "exact"
        for m in re.finditer(r"(?<![\w.])(?<!->)%s\s*=(?!=)" % n, self.code):
            # to the end of the statement, or of the declarator / condition
            depth = 0
            end = len(self.code)
            for i in range(m.end(), len(self.code)):
                c = self.code[i]
                if c in "([{":
                    depth += 1
                elif c in ")]}":
                    if depth == 0:
                        end = i
                        break
                    depth -= 1
                elif c in ";," and depth == 0:
                    end = i
                    break
            r = self.exact(self.code[m.end():end], seen)
            if r is None:
                return None
            found = r if found in (None, "NULL") else found
        for m in re.finditer(r"\b(?:std::wstring|auto|CSalHeapWString)\s+(?:const\s+)?%s\s*([({])" % n, self.code):
            args, _ = split_args(self.code, m.end())
            r = self.exact(args[0], seen) if args and len(args) == 1 else None
            if r is None:
                return None
            found = r if found in (None, "NULL") else found
        # a string given as it stands to a function that may change it (by reference)
        if self.is_string(name) and not re.search(r"\bconst\s+(?:%s|auto)\s*&?\s*%s\b" % (STRINGS, n), self.code):
            for m in re.finditer(r"(?<![\w])(\w+)\s*\((?=[^;{}]*?(?<![\w.>])%s\s*[,)])" % n, self.code):
                args, _ = split_args(self.code, m.end())
                if args and name in args and m.group(1) not in READERS and m.group(1) not in CONVERTERS and \
                   m.group(1) not in ("if", "while", "for", "switch", "return", "wstring"):
                    return None
        # the temporary file SalCreateTempNextToW made beside a path that is judged itself
        code = self.code
        temp = re.compile(r"(\bSalCreateTempNextToW\s*\([^;]*?)&\s*%s\b" % n)
        if temp.search(code):
            code = temp.sub(r"\1", code)
            found = "exact"
        # changed by a method of its own: what stands behind it is not seen (append only adds behind)
        if re.search(r"(?<![\w.])(?<!->)%s\s*\.\s*(?:assign|swap|replace|insert|erase|resize|pop_back)\s*\(" % n, self.code):
            return None
        if re.search(r"(?<![\w])(?:swap|exchange)\s*\([^;()]*?(?<![\w.>])%s\b" % n, code):
            return None
        # another name for the same variable: a change through it is not seen
        if re.search(r"(?<!const )\b(?:%s|auto)\s*&\s*\w+\s*=\s*%s\s*;" % (STRINGS, n), code):
            return None
        # filled through its address or a copy: the check cannot see what it holds
        if re.search(r"(?<!&)&\s*%s\b(?!\s*(?:\[|->|\.))" % n, code):
            return None
        return found


def scan(text):
    """[(line, function, judgement or None, text, mark line or None)] and [(line, problem)] of the marks"""
    raw = text.split("\n")
    lexed = cp.code_and_strings(text)
    code = "\n".join(c for c, _ in lexed)
    starts = [0]
    for c, _ in lexed:
        starts.append(starts[-1] + len(c) + 1)

    def line_of(pos):
        lo, hi = 0, len(starts) - 1
        while lo + 1 < hi:
            mid = (lo + hi) // 2
            if starts[mid] <= pos:
                lo = mid
            else:
                hi = mid
        return lo

    marks = {}
    problems = []
    for i, l in enumerate(raw):
        k = l.find("//")
        while k >= 0 and cp.code_and_strings(l[:k] + "//")[0][0] != cp.code_and_strings(l)[0][0]:
            k = l.find("//", k + 2)  # a '//' inside a literal
        if k < 0:
            continue
        m = MARK_RE.search(l[k:])
        if m:
            marks[i] = m.group(1)
            if len(m.group(1).split()) < 3:
                problems.append((i, "the mark needs a reason of at least three words"))
    used = set()
    found = []
    for m in CALL_RE.finditer(code):
        name = m.group(1)
        before = code[:m.start()].rstrip(" \t")
        line_text = code[code.rfind("\n", 0, m.start()) + 1:m.start()]
        if line_text.lstrip().startswith("#"):
            continue
        if before.endswith("->") or before.endswith(".") or re.search(r"\w::$", before):
            if name not in METHODS:
                continue
        if re.search(r"\b(WINAPI|APIENTRY|CALLBACK|STDAPICALLTYPE)$", before.rstrip()):
            continue  # a declaration
        prev = re.search(r"([\w>*&]+)$", before)
        if prev and prev.group(1) not in DECL_WORDS and not re.search(r"[-+&|]{2}$|^\W*>$", prev.group(1)):
            tail = prev.group(1)
            if tail[-1] not in "*&>" or re.search(r"\b(HANDLE|BOOL|DWORD|LPC?W?STR|WCHAR|void)\s*[*&]*$", before):
                if not (tail[-1] in "*&>"):
                    continue  # 'HANDLE CreateFileW(...': a declaration
                continue
        args, end = split_args(code, m.end())
        if args is None:
            continue
        if name in ONLY_WITH:
            word, idx = ONLY_WITH[name]
            if word not in code[m.end():end]:
                continue
        else:
            idx = FUNCTIONS[name]
        judged = None
        if idx is not None:
            judge = Judge(code, m.start())
            res = [judge.exact(args[a]) if a < len(args) else "NULL" for a in idx]
            if all(res):
                judged = next((r for r in res if r == "exact"), res[0])
        elif name in LITERAL_OK and re.fullmatch(r'(?:L|_T\(|TEXT\()?""\)?', args[0]):
            judged = "literal"
        k = max(before.rfind(";"), before.rfind("{"), before.rfind("}")) + 1
        while k < m.start() and code[k].isspace():
            k += 1
        first = line_of(k)
        line = line_of(m.start())
        first = min(first, line)
        mark = None
        for i in [*range(line_of(end), first - 1, -1), first - 1]:
            if i in marks:
                mark = i
                break
        if mark is None:  # a comment of several lines before the statement
            i = first - 1
            while i >= 0 and raw[i].strip().startswith("//"):
                if i in marks:
                    mark = i
                    break
                i -= 1
        if judged is None and mark is not None:
            used.add(mark)
        shown = args[idx[0]] if idx and idx[0] < len(args) else ", ".join(args)
        found.append((line, name, judged, " ".join(shown.split()), mark))
    for m in [*STREAM_RE.finditer(code), *ADDRESS_RE.finditer(code)]:
        line = line_of(m.start())
        if code[code.rfind("\n", 0, m.start()) + 1:m.start()].lstrip().startswith("#"):
            continue
        mark = next((i for i in (line, line - 1) if i in marks), None)
        if mark is not None:
            used.add(mark)
        found.append((line, m.group(0), None, " ".join(raw[line].split()), mark))
    for i in marks:
        if i not in used:
            problems.append((i, "the mark guards nothing (no call here needs it)"))
    return found, problems, marks


def sources(root):
    guarded, _, findings, _ = cp.guarded_projects(root)
    files = cp.plugin_scan_files(root, guarded)[0]
    return sorted(f for f in files if f.lower().endswith((".cpp", ".h", ".c", ".inc", ".hpp"))), findings


GOOD = [
    'void f()\n{\n    std::wstring w = GcExact(p);\n    DeleteFileW((w + L"\\\\" + name).c_str());\n}',
    "void f()\n{\n    WCHAR* w = SplU8ToWExtAlloc(p);\n    lstrcpynW(buf, w, 5);\n    DeleteFileW(w);\n}",
    "void f()\n{\n    CreateFileW(NULL, 0);\n}", 'void f()\n{\n    CreateFileW(L"\\\\\\\\.\\\\C:", 0);\n}',
    "void f()\n{\n    DeleteFileW(SplU8ToWExtAlloc(p));\n}",
    "void f()\n{\n    WCHAR* w = SplU8ToWExtAlloc(p);\n    if (w != NULL)\n        DeleteFileW(w);\n    free(w);\n}",
    "void f()\n{\n    WCHAR* w;\n    w = SplU8ToWExtAlloc(p);\n    HANDLE h = w != NULL ? CreateFileW(w, 0) : NULL;\n}",
    "void f()\n{\n    WCHAR* a = SplU8ToWExtAlloc(p);\n    WCHAR* b = a != NULL ? SplU8ToWExtAlloc(q) : NULL;\n    MoveFileExW(a, b, 0);\n}",
    "#include <fstream>\nvoid f()\n{\n    std::filesystem::path q(p);\n    x.DeleteFile = 1;\n}",
    "HANDLE CreateFileW(LPCWSTR name, DWORD a);", "void f()\n{\n    x->DeleteFileW(p);\n    CreateFileU8(p);\n}",
    "// DeleteFileW(p)\n/* CreateFileW(p) */", 'void f()\n{\n    s = "DeleteFileW(p)";\n}',
    "void f()\n{\n    // plain path: a name the program made itself\n    DeleteFileW(p);\n}",
    "void f()\n{\n    DeleteFileW(p); // plain path: a name the program made itself\n}",
    "void f()\n{\n    // feature 5; plain path: a name the program made itself\n    BOOL ok =\n        DeleteFileW(p);\n}",
    "void f()\n{\n    LoadImageW(h, MAKEINTRESOURCEW(5), IMAGE_ICON, 1, 1, 0);\n    LoadImageW(h, n, IMAGE_ICON, 1, 1, 0);\n}",
    "void f()\n{\n    WCHAR* t = SplU8ToWExtAlloc(p);\n    WCHAR* w = NULL;\n    if (!SalCreateTempNextToW(t, x, &w, &h, &e))\n"
    "        return;\n    DeleteFileW(w);\n}",
    'void f()\n{\n    FindFirstFileW((SplU8ToWExtAlloc(p) + L"\\\\*").c_str(), &fd);\n}',
    "void f()\n{\n    WCHAR* w = SplU8ToWExtAlloc(p);\n    if (a != NULL && w != NULL)\n        DeleteFileW(w);\n}",
    "HWND\n    WINAPI\n    HtmlHelpW(HWND h, LPCWSTR f);",
    "class A\n{\n    void f()\n    {\n        WCHAR* w = SplU8ToWExtAlloc(p);\n        DeleteFileW(w);\n    }\n};",
]
BAD = [
    "void f()\n{\n    WCHAR* w = SplU8ToWExtAlloc(p);\n    DeleteFileW(w + 4);\n}",
    "void f()\n{\n    WCHAR* w = SplU8ToWExtAlloc(p);\n    DeleteFileW(w + skip);\n}",
    "void f()\n{\n    DeleteFileW(SplU8ToWExtAlloc(p) + 4);\n}",
    "void f()\n{\n    WCHAR* w = SplU8ToWExtAlloc(p);\n    w += 4;\n    DeleteFileW(w);\n}",
    "void f()\n{\n    WCHAR* w = SplU8ToWExtAlloc(p);\n    GetWindowTextW(h, w, n);\n    DeleteFileW(w);\n}",
    "void f(WCHAR* w)\n{\n    if (x)\n        w = SplU8ToWExtAlloc(p);\n    DeleteFileW(w);\n}",
    "void f()\n{\n    {\n        std::wstring w = GcExact(p);\n    }\n    for (const std::wstring& w : all)\n        DeleteFileW(w.c_str());\n}",
    "void f()\n{\n    std::wstring w = GcExact(p);\n    Fill(w);\n    DeleteFileW(w.c_str());\n}",
    "void f()\n{\n    std::ofstream o(p);\n}", "void f()\n{\n    std::filesystem::remove(p);\n}",
    "namespace fs = std::filesystem;\nvoid f()\n{\n    fs::remove(p);\n}", "using namespace std;\nvoid f()\n{\n    ofstream o(p);\n}",
    "void f()\n{\n    std::wstring w = GcExact(p);\n    w.resize(3);\n    DeleteFileW(w.c_str());\n}",
    "void f()\n{\n    std::wstring w = GcExact(p);\n    std::wstring& r = w;\n    r = p;\n    DeleteFileW(w.c_str());\n}",
    "void f()\n{\n    WCHAR* w = SplU8ToWExtAlloc(p);\n    std::swap(w, q);\n    DeleteFileW(w);\n}",
    "void f()\n{\n    IFileOperation* o = NULL;\n    o->DeleteItem(i, NULL);\n}",
    "void f()\n{\n    BOOL(WINAPI * del)(LPCWSTR) = DeleteFileW;\n    del(p);\n}", "void f()\n{\n    auto m = &MoveFileExW;\n    m(p, q, 0);\n}",
    "void f()\n{\n    std::wstring w = GcExact(p);\n    w.assign(q);\n    DeleteFileW(w.c_str());\n}",
    "void f()\n{\n    if (GetOpenFileNameW(&ofn))\n        x();\n}",
    'void f()\n{\n    FindFirstFileW((p + L"\\\\*").c_str(), &fd);\n}',
    "void f()\n{\n    SalReplaceWithTempW(SplU8ToWExtAlloc(p), t, TRUE, FALSE, &err);\n}",
    "void f()\n{\n    DeleteFileW(p);\n}", "void f()\n{\n    DeleteFile(p);\n}", "void f()\n{\n    ::DeleteFileW(p.c_str());\n}",
    "void f(WCHAR* w)\n{\n    DeleteFileW(w);\n}", "void f()\n{\n    WCHAR* w = SplU8ToWAlloc(p);\n    DeleteFileW(w);\n}",
    "void f()\n{\n    WCHAR* w = SplU8ToWExtAlloc(p);\n    if (x)\n        w = q;\n    DeleteFileW(w);\n}",
    "void g()\n{\n    WCHAR* w = SplU8ToWExtAlloc(p);\n}\n\nvoid f(WCHAR* w)\n{\n    DeleteFileW(w);\n}",
    "void f()\n{\n    WCHAR* a = SplU8ToWExtAlloc(p);\n    MoveFileExW(a, b, 0);\n}",
    "void f()\n{\n    HANDLE h = HANDLES_Q(CreateFileW(p, 0));\n}", "void f()\n{\n    if (!DeleteFileW(p) && x)\n        y();\n}",
    "void f()\n{\n    return DeleteFileW(p);\n}", 'void f()\n{\n    ShellExecuteW(NULL, L"open", SplU8ToWExtAlloc(p), 0, 0, 0);\n}',
    "void f()\n{\n    SHFileOperationW(&fo);\n}", "void f()\n{\n    // plain path: short\n    DeleteFileW(p);\n}",
    "void f()\n{\n    // plain path: nothing is guarded here\n    int a = 5;\n}",
    "void f()\n{\n    WCHAR* w = SplU8ToWExtAlloc(p);\n    // plain path: this mark is not needed\n    DeleteFileW(w);\n}",
    "void f()\n{\n    WCHAR w[5];\n    lstrcpynW(w, SplU8ToWExtAlloc(p), 5);\n    DeleteFileW(w);\n}",
    "void f()\n{\n    // plain path: a name the program made itself\n    DeleteFileW(p);\n\n    DeleteFileW(q);\n}",
    "void f()\n{\n    LoadImageW(NULL, n, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE);\n}",
    "void f()\n{\n    folder->ParseDisplayName(h, NULL, p, &e, &id, &a);\n}",
    "class A\n{\n    void g()\n    {\n        WCHAR* w = SplU8ToWExtAlloc(p);\n    }\n    void f(WCHAR* w)\n    {\n        DeleteFileW(w);\n    }\n};",
    "void f()\n{\n    HANDLE h = c ? CreateFileW(p, 0) : NULL;\n}",
    "void f()\n{\n    WCHAR* w = SplU8ToWExtAlloc(p);\n    fill(&w);\n    DeleteFileW(w);\n}",
]


def findings_of(text):
    found, problems, _ = scan(text)
    return [(l, "%s: plain path '%s'" % (n, a)) for l, n, j, a, k in found if j is None and k is None] + problems


def self_test():
    bad = [("must pass", t, findings_of(t)) for t in GOOD if findings_of(t)]
    bad += [("must be refused", t, "") for t in BAD if not findings_of(t)]
    for x in bad:
        print("FAIL", *x, sep="\n  ")
    print("self-test: %d cases, %d failed" % (len(GOOD) + len(BAD), len(bad)))
    return 1 if bad else 0


def scan_file(path):
    return scan(cp.read_text(path))


def main():
    if "--help" in sys.argv or "-h" in sys.argv:
        print(__doc__)
        print("Known converters: %s" % ", ".join(sorted(CONVERTERS)))
        print("Types that hold the exact form: %s" % (", ".join(sorted(EXACT_TYPES)) or "-"))
        return 0
    if "--self-test" in sys.argv:
        return self_test()
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    listing = "--list" in sys.argv
    files, project_findings = sources(root)
    total = places = 0
    for rel, line, what in project_findings:
        print("%s:%d: %s" % (rel, line, what))
        total += 1
    with multiprocessing.Pool() as pool:
        results = pool.map(scan_file, [os.path.join(root, rel) for rel in files], chunksize=16)
    for rel, (found, problems, marks) in zip(files, results):
        places += len(found)
        for line, name, judged, arg, mark in found:
            if listing:
                print("%s:%d: %s(%s): %s" % (rel, line + 1, name, arg,
                                             judged or ("plain - " + marks[mark] if mark is not None else "NOT JUDGED")))
            elif judged is None and mark is None:
                print("%s:%d: %s gets the plain path '%s' - Windows reads a name ending with a dot or a space as "
                      "another one; use the exact form or refuse such a name" % (rel, line + 1, name, arg))
            if judged is None and mark is None:
                total += 1
        for line, what in sorted(problems):
            print("%s:%d: %s" % (rel, line + 1, what))
            total += 1
    if total and not listing:
        print("What to do: python tools/check_plain_paths.py --help (feature 545)")
    print("TOTAL: %d finding(s), %d places in %d files" % (total, places, len(files)))
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main())
