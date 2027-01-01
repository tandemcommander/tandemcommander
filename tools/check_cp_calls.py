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

Scope: src\*.cpp|*.h|*.c|*.rh|*.rh2, src\lang\*.rh, src\common\*.cpp|*.h (not dep\, webhost\), src\reglib\src\*, and
the core's project files for /wd4995.

Feature 521 - the plug-ins: the plug-ins that are on in plugins.cfg, their helper projects
(fcremote, tcgitaskpass) and the shell extension (salextx64: guarded and scanned, but not built by
build.cmd - reported) are "guarded projects" (from salamand.sln: a project under the plug-in's
folder built in an x64 configuration; the vendored 7za and exif are reported, not guarded). Their
sources (not common\dep\), every file those include (any extension: .rh2 resource headers too) and
every src\plugins\shared header get the full scan above; the vendored files they include (7za, exif,
wtl, openssl, common\dep) get the C4995 rule only. In addition:
  * the precompiled header of a guarded project includes salnocpcalls.h last, and a source compiled
    without it includes the guard itself or through its first local header (the setting is read as
    an element, an empty or self-closing element, or an attribute; anything but Use / Create counts
    as "not using"); a ClCompile item's wildcards are expanded, and an item that names no file is a
    finding, and so is a ClCompile item the check cannot read (Update, Remove, single quotes, an item
    in a sheet); an opt-out source includes the guard before its first line of code; the guard is
    never included inside a #pragma warning(push); no other file named salnocpcalls.h exists under src;
  * no project file of a guarded project switches C4995 off, and no Directory.Build.props /
    .targets of the repository root or src (MSBuild imports them into every project below);
  * reported, never failed: the off plug-ins (with a text count of call-shaped uses of listed names),
    the projects not built in the x64 configurations, the vendored projects.

Usage:
  python tools/check_cp_calls.py [--root DIR]          scan; exit 1 on a finding
  python tools/check_cp_calls.py --list [--root DIR]   list every marked exception
  python tools/check_cp_calls.py --self-test           the scanner's own fixtures
  python tools/check_cp_calls.py --negative-control [--config Debug|Release] [--portable]
        compiles a scratch file with the recorded compile command and precompiled header of the
        core and of the Checksum plug-in (from the last build's tlogs): one added code-page call
        must fail with C4995, the same call marked must compile. Needs a build of that
        configuration first.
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
# feature 546: the text functions and the text messages of the controls, included by the header above
TEXTS_HEADER_REL = os.path.join("src", "common", "salnocptexts.h")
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
# the A export named explicitly is always shlwapi's (the interface method is written PathIsPrefix)
SHLWAPI_A_ONLY_RE = re.compile(r"(?<![\w.])(?<!->)(?<!\w::)(?:::)?\b(PathIsPrefixA)\b")
# the shlwapi A exports as GetProcAddress names (review of 521)
SHLWAPI_A_LITERALS = set(n + "A" for n in SHLWAPI_NAMES) | {"PathIsPrefixA"}
SLUG_RE = re.compile(r";\s*([a-z0-9]+(?:-[a-z0-9]+){2,})\s*$")
PROJECT_FILES = ("src/vcxproj/*.vcxproj", "src/vcxproj/*.props", "src/reglib/*.vcxproj",
                 "src/plugins/shared/vcxproj/*.props")
DIRECTORY_BUILD_FILES = ("Directory.Build.props", "Directory.Build.targets",
                         "src/**/Directory.Build.props", "src/**/Directory.Build.targets")
# /wd4995 switches the warning off, /w14995../w44995 make it a plain warning again (review 1)
PROJECT_OFF_RE = re.compile(r"([/-]w[d1-4]\s*4995\b|DisableSpecificWarnings>[^<]*\b4995\b)")
# headers of other folders that core sources include: only the pragma rule applies there
# (src/plugins/shared headers get the full scan since feature 521: they belong to the plug-ins)
PRAGMA_ONLY_FILES = ("src/common/webhost/**/*.h", "src/common/dep/**/*.h",
                     # vendored code of the plug-ins, read after their guard (review 4 of 521)
                     "src/plugins/7zip/7za/**/*.h", "src/plugins/pictview/exif/**/*.h",
                     "src/plugins/portables/wtl/**/*.h", "src/plugins/ftp/openssl/**/*.h")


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
        names += [n.strip().strip('"') for n in m.group(1).split(",") if n.strip()] # a macro's name is in quotes
    return names


# macros of src/common/messages.h that call MessageBox of Windows (a mark may stand before them)
MESSAGE_MACROS = ("MESSAGE_E", "MESSAGE_I", "MESSAGE_W", "MESSAGE_T", "MESSAGE_C")


def all_listed_names(root):
    """The names of both headers of the guard."""
    names = listed_names(read_text(os.path.join(root, HEADER_REL)))
    texts = os.path.join(root, TEXTS_HEADER_REL)
    if os.path.exists(texts):
        names += listed_names(read_text(texts))
    return names


def is_guard_header(rel):
    return rel.replace("\\", "/") in (HEADER_REL.replace("\\", "/"), TEXTS_HEADER_REL.replace("\\", "/"))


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
                      SHLWAPI_RE.search(nxt_code) is not None or SHLWAPI_A_ONLY_RE.search(nxt_code) is not None or
                      any(s in literal_forms or s in SHLWAPI_A_LITERALS for s in nxt_strings) or
                      any(re.search(r"\b" + n + r"\s*\(", nxt_code) for n in MESSAGE_MACROS))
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
        s = SHLWAPI_RE.search(code) or SHLWAPI_A_ONLY_RE.search(code)
        if s:
            findings.append((rel, idx + 1, "shlwapi code-page path function %s: use the W form or mark it" % s.group(1)))
        for lit in strings if not is_header else ():
            if lit in literal_forms or lit in SHLWAPI_A_LITERALS or (lit in legacy_forms and "GetProcAddress" in code):
                findings.append((rel, idx + 1, "listed name \"%s\" in a string literal (GetProcAddress?): use the W export or mark it" % lit))
    return findings


def pragma_only_findings(rel, text):
    """Vendored code read after the guard: only the C4995 rule. A vendored header may switch it off
    inside its own push / pop (WIL does): that ends before our code; anything outside such a pair,
    or a pair left open, is refused."""
    findings = []
    lexed = code_and_strings(text)
    depth = 0
    pending = []
    for i, code in enumerate(spliced_code(lexed)):
        if re.match(r"\s*#\s*pragma\s+warning\s*\(\s*push\b", code):
            depth += 1
        elif re.match(r"\s*#\s*pragma\s+warning\s*\(\s*pop\b", code):
            depth = max(0, depth - 1)
            if depth == 0:
                pending = []
        code = re.sub(r"\[\s*\d+\s*\]", "[]", code) # a subscript is no warning number (a table of OpenSSL, 572)
        if TOKEN_4995_RE.search(code) or ("_Pragma" in code and any(TOKEN_4995_RE.search(s) for s in lexed[i][1])):
            if depth == 0:
                findings.append((rel, i + 1, "C4995 may not be touched in a header the core includes"))
            else:
                pending.append(i + 1)
    for ln in pending:
        findings.append((rel, ln, "C4995 switched off in a push the header never pops"))
    return findings


def scan_files(root):
    files = []
    # the resource headers (.rh, .rh2) are read by C sources after the guard too (review 4 of 521)
    for pat in ("src/*.cpp", "src/*.h", "src/*.c", "src/*.rh", "src/*.rh2", "src/lang/*.rh",
                "src/common/*.cpp", "src/common/*.h", "src/reglib/src/*.cpp", "src/reglib/src/*.h"):
        files += glob.glob(os.path.join(root, pat))
    return sorted(set(files))


# ---------------------------------------------------------------------------------------------
# plug-ins (feature 521): the shipped plug-ins and their helpers see the same guard

PLUGINS_CFG = "plugins.cfg"
SLN_REL = "src/vcxproj/salamand.sln"
# projects of an on plug-in that are built from vendored code only: not ours, never guarded
VENDORED_PROJECTS = ("src/plugins/7zip/vcxproj/7ZA/7za.dll.vcxproj",
                     "src/plugins/pictview/vcxproj/exif/exif.vcxproj")
# vendored projects outside the plug-in folders, built for the plug-ins (sqlite.dll): reported, not
# guarded; their own source src/common/lstrfix.cpp gets the core's text scan (review 2 of 521)
VENDORED_SHARED_PROJECTS = ("src/vcxproj/sqlite/sqlite.vcxproj",)
# folders of vendored code inside a plug-in's folder (not scanned)
VENDORED_DIRS = ("src/plugins/7zip/7za/", "src/plugins/pictview/exif/", "src/plugins/portables/wtl/")
# guarded, but not built by build.cmd: scanned like the others and only reported as not built
SHELLEXT_PROJECT = "src/vcxproj/shellext/salextx64.vcxproj"


def rel_of(root, path):
    return os.path.relpath(path, root).replace("\\", "/")


def read_plugins_cfg(root):
    """[(name, on)] in the order of plugins.cfg, the name lower-cased. Read as the build reads it
    (src/vcxproj/gen_plugins_filter.ps1): names and on|off in any case, '-' in a name (feature 522: a
    line `dbviewer=ON` the build accepts must not drop the plug-in from the guarded set)."""
    out = []
    path = os.path.join(root, PLUGINS_CFG)
    if not os.path.exists(path):
        return out
    for line in read_text(path).split("\n"):
        m = re.match(r"\s*([A-Za-z0-9_][A-Za-z0-9_-]*)\s*=\s*(on|off)\s*(?:#.*)?$", line, re.I)
        if m:
            out.append((m.group(1).lower(), m.group(2).lower() == "on"))
    return out


def sln_projects(root):
    """[(name, rel path of the .vcxproj, built in an x64 configuration)] of salamand.sln."""
    path = os.path.join(root, SLN_REL)
    if not os.path.exists(path):
        return []
    text = read_text(path)
    out = []
    for name, p, guid in re.findall(r'Project\("\{[^}]+\}"\)\s*=\s*"([^"]+)",\s*"([^"]+)",\s*"\{([^}]+)\}"', text):
        if not p.lower().endswith(".vcxproj"):
            continue
        built = re.search(re.escape(guid) + r"\}\.(Debug|Release)\|x64\.Build\.0", text, re.I) is not None
        full = os.path.normpath(os.path.join(root, "src", "vcxproj", p))
        out.append((name, rel_of(root, full), built))
    return out


def project_files(root, plug_projects=()):
    """The project files checked for a switch of C4995: the core's, the plug-in property sheets,
    the guarded projects with their sheets, and every Directory.Build.props / .targets under the
    repository root and src (MSBuild imports them into every project below their folder, review 1
    of feature 521)."""
    paths = set()
    for pat in PROJECT_FILES:
        paths.update(rel_of(root, p) for p in glob.glob(os.path.join(root, pat)))
    for pat in DIRECTORY_BUILD_FILES:
        paths.update(rel_of(root, p) for p in glob.glob(os.path.join(root, pat), recursive=True))
    paths.update(plug_projects)
    return sorted(paths)


def project_imports(root, proj_rel):
    """The project file and the local property sheets it imports (one level, relative paths)."""
    files = [proj_rel]
    path = os.path.join(root, proj_rel)
    if not os.path.exists(path):
        return files
    for m in re.finditer(r'<Import\s+Project="([^"$]+)"', read_text(path)):
        p = rel_of(root, os.path.normpath(os.path.join(os.path.dirname(path), m.group(1))))
        if p not in files and os.path.exists(os.path.join(root, p)):
            files.append(p)
    return files


def project_include_dirs(root, proj_rel):
    """The project's include folders (absolute), from it and its local sheets; x64 or any."""
    dirs = []
    for f in project_imports(root, proj_rel):
        text = read_text(os.path.join(root, f))
        for m in re.finditer(r"<AdditionalIncludeDirectories[^>]*>([^<]*)</AdditionalIncludeDirectories>", text):
            for d in m.group(1).split(";"):
                d = d.strip()
                if d and "$(" not in d and "%(" not in d:
                    full = os.path.normpath(os.path.join(os.path.dirname(os.path.join(root, proj_rel)), d))
                    if full not in dirs:
                        dirs.append(full)
    return dirs


# a ClCompile item: Include, the attributes after it (metadata may be written as attributes), body
CLCOMPILE_ITEM_RE = re.compile(r"<ClCompile\s+Include=\"([^\"]+)\"([^>]*?)(/>|>(.*?)</ClCompile>)", re.S)
PCH_ELEMENT_RE = re.compile(r"<PrecompiledHeader(?=[\s>])[^>]*?(?<!/)>([^<]*)</PrecompiledHeader>")
PCH_SELF_CLOSING_RE = re.compile(r"<PrecompiledHeader(?=[\s/])[^>]*/>")
PCH_ATTR_RE = re.compile(r"\bPrecompiledHeader\s*=\s*\"([^\"]*)\"")


def pch_values(attrs, body):
    """The precompiled-header settings of an item or a definition (every configuration): element,
    self-closing element or attribute. An empty value (as Visual Studio writes it) and anything
    that is not Use / Create mean "not using precompiled headers" - the safe reading (review 2 and
    3 of feature 521)."""
    raw = PCH_ATTR_RE.findall(attrs or "") + PCH_ELEMENT_RE.findall(body or "")
    raw += ["" for _ in PCH_SELF_CLOSING_RE.findall(body or "")]
    return set(v.strip() if v.strip() in ("Use", "Create") else "NotUsing" for v in raw)


def expand_item(root, proj_dir, include):
    """The sources of a ClCompile Include: ';'-separated, with MSBuild's * ? ** wildcards expanded
    relative to the project (review 3: gitclient lists ..\\gc*.cpp). A part that names no file is
    returned as written (relative to the project), so the caller reports it."""
    out = []
    for part in include.split(";"):
        part = part.strip()
        if not part:
            continue
        if "*" in part or "?" in part:
            hits = sorted(p for p in glob.glob(os.path.join(proj_dir, part.replace("\\", "/")), recursive=True)
                          if os.path.isfile(p))
            if hits:
                out.extend(rel_of(root, os.path.normpath(p)) for p in hits)
                continue
        out.append(rel_of(root, os.path.normpath(os.path.join(proj_dir, part))))
    return out


def project_items(root, proj_rel):
    """[(Include as written, [rel sources], attrs, body, line)] of the project's ClCompile items."""
    path = os.path.join(root, proj_rel)
    if not os.path.exists(path):
        return []
    text = read_text(path)
    return [(m.group(1), expand_item(root, os.path.dirname(path), m.group(1)), m.group(2), m.group(4) or "",
             text.count("\n", 0, m.start()) + 1) for m in CLCOMPILE_ITEM_RE.finditer(text)]


def unreadable_items(root, proj_rel):
    """Findings for ClCompile items the check cannot read, so it fails closed (review 4 of 521):
    in the project, a start tag with attributes that is not <ClCompile Include="..."...> (Update,
    Remove, Condition first, single quotes); in an imported sheet, any ClCompile item at all."""
    findings = []
    for f in project_imports(root, proj_rel):
        path = os.path.join(root, f)
        if not os.path.exists(path):
            continue
        text = read_text(path)
        readable = set(m.start() for m in CLCOMPILE_ITEM_RE.finditer(text)) if f == proj_rel else set()
        for m in re.finditer(r"<ClCompile(\s[^>]*)>", text):
            attrs = m.group(1).strip().rstrip("/").strip()
            if attrs and m.start() not in readable:
                findings.append((f, text.count("\n", 0, m.start()) + 1,
                                 "a ClCompile item the check cannot read (write it as <ClCompile Include=\"...\"> "
                                 "in the project): " + m.group(0)[:80]))
    return findings


def project_sources(root, proj_rel):
    """[(rel source, pch)] of the project's ClCompile items; pch is 'Use', 'Create' or 'NotUsing'
    (an item's own setting wins over the project's default; a setting that is not Use in some
    configuration counts as NotUsing). A source that does not exist is listed too (the caller
    reports it)."""
    path = os.path.join(root, proj_rel)
    if not os.path.exists(path):
        return []
    defaults = set()
    for f in project_imports(root, proj_rel):
        for m in re.finditer(r"<ClCompile>(.*?)</ClCompile>", read_text(os.path.join(root, f)), re.S):
            defaults |= pch_values("", m.group(1))
    default = "Use" if defaults and defaults <= {"Use", "Create"} else "NotUsing"
    out = []
    for _, sources, attrs, body, _ in project_items(root, proj_rel):
        vals = pch_values(attrs, body)
        if "NotUsing" in vals:
            pch = "NotUsing"
        elif "Create" in vals:
            pch = "Create"
        elif "Use" in vals:
            pch = "Use"
        else:
            pch = default
        for src in sources:
            p = pch
            if p == "Use" and src.lower().endswith(".c") and default == "Use" and not vals:
                p = "NotUsing" # a C source cannot use the C++ precompiled header
            out.append((src, p))
    return out


def is_vendored(rel):
    low = rel.lower()
    return low.startswith("src/common/dep/") or any(low.startswith(d.lower()) for d in VENDORED_DIRS)


def resolve_include(root, src_rel, name, inc_dirs):
    for d in [os.path.dirname(os.path.join(root, src_rel))] + inc_dirs:
        p = os.path.normpath(os.path.join(d, name))
        if os.path.exists(p):
            return p
    return None


def active_includes(text):
    """[(name, quoted, depth)] of the #include lines the compiler reads: not in a comment (/* */ too),
    with the depth of #if / #ifdef / #ifndef around them (review of 521: a guard in a comment or in
    an '#if 0' block is no guard)."""
    out = []
    depth = 0
    for code, strings in code_and_strings(text):
        m = re.match(r"\s*#\s*(ifdef|ifndef|if|endif|include)\b(.*)$", code)
        if not m:
            continue
        kind = m.group(1)
        if kind in ("if", "ifdef", "ifndef"):
            depth += 1
        elif kind == "endif":
            depth = max(0, depth - 1)
        elif strings and m.group(2).strip().startswith('""'):
            out.append((strings[0].replace("\\\\", "/").replace("\\", "/"), True, depth))
        else:
            a = re.search(r"<([^>]+)>", m.group(2))
            out.append((a.group(1) if a else "", False, depth))
    return out


def is_guard_include(inc):
    name, quoted, depth = inc
    return quoted and depth == 0 and (name == "salnocpcalls.h" or name.endswith("/salnocpcalls.h"))


def includes_guard_last(text):
    """TRUE when the last #include of a header is the guard (salnocpcalls.h, any relative path),
    read by the compiler (not in a comment, not inside an #if), and not inside a warning push."""
    incl = active_includes(text)
    return bool(incl) and is_guard_include(incl[-1]) and guard_order(text)[2] == 0


def guard_order(text):
    """(line of the guard's include or None, line of the first code or None, the warning push depth
    at the guard, line of the first local include or None) - lines 0-based; code = a line that is
    not a preprocessor line, a continuation or empty (review 4 of 521)."""
    depth = push = guard_push = 0
    guard = first = local = None
    cont = False
    for i, (code, strings) in enumerate(code_and_strings(text)):
        c = code.strip()
        was_cont = cont
        cont = c.endswith("\\")
        if was_cont or not c:
            continue
        m = re.match(r"#\s*(ifdef|ifndef|if|endif|include|pragma)\b(.*)$", c)
        if m:
            kind, rest = m.group(1), m.group(2)
            if kind in ("if", "ifdef", "ifndef"):
                depth += 1
            elif kind == "endif":
                depth = max(0, depth - 1)
            elif kind == "include" and strings and rest.strip().startswith('""'):
                name = strings[0].replace("\\\\", "/").replace("\\", "/")
                if local is None:
                    local = i
                if guard is None and is_guard_include((name, True, depth)):
                    guard, guard_push = i, push
            elif kind == "pragma":
                if re.match(r"\s*warning\s*\(\s*push\b", rest):
                    push += 1
                elif re.match(r"\s*warning\s*\(\s*pop\b", rest):
                    push = max(0, push - 1)
            continue
        if c.startswith("#"):
            continue
        if first is None:
            first = i
    return guard, first, guard_push, local


def guard_read_before_code(text):
    """The file includes the guard before its first line of code and not inside a warning push
    (a pop after it would make C4995 a plain warning again)."""
    guard, first, push, _ = guard_order(text)
    return guard is not None and (first is None or guard < first) and push == 0


def source_sees_guard(root, src_rel, inc_dirs, depth=0):
    """A source compiled without the precompiled header sees the guard before its code: it
    includes it itself, or its first local include - before any code - is a header that includes
    it last (fcremote's precomp.h)."""
    text = read_text(os.path.join(root, src_rel))
    guard, first, push, local = guard_order(text)
    if guard is not None:
        return guard_read_before_code(text)
    for name, quoted, d in active_includes(text):
        if quoted:
            p = resolve_include(root, src_rel, name, inc_dirs)
            return (p is not None and d == 0 and depth == 0 and (first is None or local < first)
                    and includes_guard_last(read_text(p)))
    return False


def pch_header(root, proj_rel, sources, inc_dirs):
    """The header the project's precompiled header is made from: the first local include of its
    Create source."""
    for src, pch in sources:
        if pch == "Create":
            for name, quoted, _ in active_includes(read_text(os.path.join(root, src))):
                if quoted:
                    p = resolve_include(root, src, name, inc_dirs)
                    return rel_of(root, p) if p else None
    return None


def guarded_projects(root):
    """(guarded [(owner, rel vcxproj)], report lines, findings) - the on plug-ins, their helper
    projects and the shell extension; vendored projects, off plug-ins and unbuilt projects are
    reported."""
    cfg = read_plugins_cfg(root)
    on = set(n for n, o in cfg if o)
    projs = sln_projects(root)
    guarded = []
    report = []
    findings = []
    unbuilt = []
    for name, p, built in projs:
        m = re.match(r"src/plugins/([^/]+)/", p)
        owner = m.group(1) if m else None
        if os.path.basename(p).lower().startswith("lang_"):
            continue
        if p == SHELLEXT_PROJECT:
            guarded.append(("shellext", p))
            report.append("report: %s (the shell extension) is guarded and scanned, but not built by build.cmd "
                          "(a direct build of %s proves it compiles)" % (name, p))
            unbuilt.append(name)
            continue
        if not built:
            unbuilt.append(name)
            continue
        if p in VENDORED_SHARED_PROJECTS:
            report.append("report: %s (%s) is vendored code: not guarded (its src/common/lstrfix.cpp is "
                          "scanned with the core)" % (name, p))
            continue
        if owner is None or owner.lower() not in on:
            continue
        if p in VENDORED_PROJECTS:
            report.append("report: %s (%s) is vendored code: not guarded" % (name, p))
            continue
        guarded.append((owner, p))
    for n in sorted(on):
        if not any(o.lower() == n for o, _ in guarded):
            findings.append((PLUGINS_CFG, 1, "the on plug-in %s has no built project in %s" % (n, SLN_REL)))
    if unbuilt:
        report.append("report: not built in the x64 configurations (not shipped): %s" % ", ".join(sorted(unbuilt)))
    return guarded, report, findings, sorted(n for n, o in cfg if not o)


def plugin_scan_files(root, guarded):
    """(sources and headers of the guarded projects (full scan), project files, project findings)"""
    files = set()
    proj_files = set()
    findings = []
    owners = set()
    seen_from = set()
    vendored = set()
    for owner, proj in guarded:
        owners.add(owner)
        inc_dirs = project_include_dirs(root, proj)
        sources = project_sources(root, proj)
        findings += unreadable_items(root, proj)
        for f in project_imports(root, proj):
            proj_files.add(f)
        pch_used = any(pch in ("Use", "Create") for _, pch in sources)
        hdr = pch_header(root, proj, sources, inc_dirs) if pch_used else None
        if pch_used:
            if hdr is None:
                findings.append((proj, 1, "the precompiled header of the project was not found"))
            elif not includes_guard_last(read_text(os.path.join(root, hdr))):
                findings.append((hdr, 1, "the precompiled header must include salnocpcalls.h last (feature 521)"))
        for src, pch in sources:
            if is_vendored(src):
                continue
            if not os.path.isfile(os.path.join(root, src)):
                findings.append((proj, 1, "a compiled item names no file the check can read: %s (review 3: a "
                                          "source the check cannot see is not checked)" % src))
                continue
            files.add(src)
            if pch == "NotUsing" and not source_sees_guard(root, src, inc_dirs):
                findings.append((src, 1, "compiled without the precompiled header and does not include salnocpcalls.h (%s)" % proj))
        # the headers these sources include (quoted includes, followed through the headers)
        todo = [s for s in files if s not in seen_from]
        while todo:
            cur = todo.pop()
            if cur in seen_from:
                continue
            seen_from.add(cur)
            for l in read_text(os.path.join(root, cur)).split("\n"):
                m = re.match(r'^\s*#\s*include\s*"([^"]+)"', l)
                if not m:
                    continue
                p = resolve_include(root, cur, m.group(1), inc_dirs)
                if p is None:
                    continue
                rel = rel_of(root, p)
                if not rel.startswith("src/"):
                    continue
                # every file the compiler reads, whatever its extension (.rh2 resource headers, an
                # included .c / .cpp, review 4); vendored ones get the C4995 rule only
                if is_vendored(rel) or rel.startswith("src/common/dep/"):
                    if rel not in vendored:
                        vendored.add(rel)
                        todo.append(rel)
                elif rel not in files:
                    files.add(rel)
                    todo.append(rel)
    # every header of the shared plug-in code (the core includes some of them too)
    for path in glob.glob(os.path.join(root, "src", "plugins", "shared", "**", "*.h"), recursive=True):
        files.add(rel_of(root, path))
    plugin_scan_files.vendored = sorted(vendored)
    return sorted(files), sorted(proj_files), findings


def off_plugin_counts(root, off, forms):
    """Call-shaped uses of listed names in the sources of an off plug-in (a report, no failure)."""
    call_re = re.compile(r"\b(" + "|".join(sorted((re.escape(f) for f in forms), key=len, reverse=True)) + r")\s*\(")
    out = []
    for name in off:
        n = 0
        for ext in ("*.cpp", "*.h", "*.c"):
            for path in glob.glob(os.path.join(root, "src", "plugins", name, "**", ext), recursive=True):
                if is_vendored(rel_of(root, path)):
                    continue
                for code, _ in code_and_strings(read_text(path)):
                    n += len(call_re.findall(code))
        out.append((name, n))
    return out


def run_scan(root, quiet=False):
    header = os.path.join(root, HEADER_REL)
    if not os.path.exists(header):
        print("check_cp_calls: FAILED - %s is missing" % HEADER_REL)
        return 1, []
    header_text = read_text(header)
    names = all_listed_names(root)
    if len(names) < 50 or HEADER_ERROR_LINE not in header_text:
        print("check_cp_calls: FAILED - %s lists %d names / does not make C4995 an error" % (HEADER_REL, len(names)))
        return 1, []
    precomp = read_text(os.path.join(root, "src", "precomp.h"))
    incl = active_includes(precomp)
    if not incl or not is_guard_include(incl[-1]) or incl[-1][0] != "salnocpcalls.h":
        print("check_cp_calls: FAILED - src/precomp.h must include salnocpcalls.h last")
        return 1, []
    forms = name_forms(names)
    findings = []
    marks = []
    for path in scan_files(root):
        rel = os.path.relpath(path, root).replace("\\", "/")
        text = read_text(path)
        findings += scan_text(rel, text, forms, is_header=is_guard_header(rel))
        lines = text.split("\n")
        for i, l in enumerate(lines):
            m = MARK_RE.match(l)
            if m:
                marks.append((rel, i + 1, m.group(1), lines[i + 1].strip() if i + 1 < len(lines) else ""))
    # feature 521: the shipped plug-ins, their helpers and the shell extension
    guarded, report, pfind, off = guarded_projects(root)
    findings += pfind
    # an include of "salnocpcalls.h" is taken for the guard by its name: no other file of that name
    # may exist in the tree (review 3 of feature 521)
    for other in glob.glob(os.path.join(root, "src", "**", "salnocpcalls.h"), recursive=True):
        if rel_of(root, other) != HEADER_REL.replace("\\", "/"):
            findings.append((rel_of(root, other), 1, "another salnocpcalls.h would stand in for the guard"))
    core_files = set(rel_of(root, p) for p in scan_files(root))
    plug_files, plug_projects, pfind = plugin_scan_files(root, guarded)
    plug_vendored = plugin_scan_files.vendored
    findings += pfind
    for rel in plug_files:
        if rel in core_files:
            continue
        text = read_text(os.path.join(root, rel))
        findings += scan_text(rel, text, forms)
        lines = text.split("\n")
        for i, l in enumerate(lines):
            m = MARK_RE.match(l)
            if m:
                marks.append((rel, i + 1, m.group(1), lines[i + 1].strip() if i + 1 < len(lines) else ""))
    for rel in project_files(root, plug_projects):
        text = read_text(os.path.join(root, rel))
        for i, l in enumerate(text.split("\n")):
            if PROJECT_OFF_RE.search(l):
                findings.append((rel, i + 1, "the project switches C4995 off"))
    pragma_only = set()
    for pat in PRAGMA_ONLY_FILES:
        for path in glob.glob(os.path.join(root, pat), recursive=True):
            pragma_only.add(rel_of(root, path))
    # feature 521, review 4: vendored files a guarded plug-in source reads after the guard
    pragma_only |= set(plug_vendored)
    for rel in sorted(pragma_only):
        findings += pragma_only_findings(rel, read_text(os.path.join(root, rel)))
    findings += check_core_project(root)
    if findings:
        for rel, ln, msg in findings:
            print("%s:%d: %s" % (rel, ln, msg))
        print("check_cp_calls: FAILED - %d finding(s); a code-page Windows file call in the core or a shipped plug-in names another file (features 520, 521)" % len(findings))
        return 1, marks
    if not quiet:
        for line in report:
            print(line)
        for name, n in off_plugin_counts(root, off, forms):
            print("report: plug-in %s is off (plugins.cfg): not guarded, %d call-shaped use(s) of listed names" % (name, n))
        print("check_cp_calls: OK (%d names listed, %d guarded plug-in project(s), %d marked exception(s))" % (len(names), len(guarded), len(marks)))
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
    findings = unreadable_items(root, rel)
    for include, sources, attrs, body, line in project_items(root, rel):
        vals = pch_values(attrs, body)
        for src in sources:
            name = src.lower()
            vendored = name.startswith("src/common/dep/")
            if not vendored and not os.path.isfile(os.path.join(root, src)):
                findings.append((rel, line, "a compiled item names no file the check can read: " + include))
                continue
            # feature 521: a C source of ours (shexreg.c) includes the guard itself
            if name.endswith(".c") and not vendored and not source_sees_guard(root, src, []):
                findings.append((rel, line, "a C source of the core does not see salnocpcalls.h (no precompiled header): " + src))
            if name.endswith(".cpp") and "NotUsing" in vals:
                findings.append((rel, line, "a core .cpp opts out of the precompiled header (and salnocpcalls.h): " + src))
    return findings


def run_list(root):
    code, marks = run_scan(root, quiet=True)
    form_re = re.compile(r"\b(" + "|".join(sorted((re.escape(f) for f in name_forms(all_listed_names(root))), key=len, reverse=True)) + r")\b")
    by_item = {}
    for rel, ln, reason, nxt in marks:
        called = (sorted(set(form_re.findall(nxt))) or sorted(set(FLAG_RE.findall(nxt))) or
                  sorted(set(SHLWAPI_RE.findall(nxt))))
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
    # review of feature 521 (codex): shlwapi named in other ways
    ("shlwapi PathIsPrefixA", "if (::PathIsPrefixA(a, b)) {}\n", 1, "PathIsPrefixA"),
    ("interface PathIsPrefix", "if (SG->PathIsPrefix(a, b) || PathIsPrefix(a, b)) {}\n", 0, None),
    ("shlwapi literal", "GetProcAddress(h, \"PathFileExistsA\");\n", 1, "string literal"),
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
    plug_failed, plug_count = plugin_self_test()
    failed += plug_failed
    total = len(SELF_TESTS) + 3 + plug_count
    print("check_cp_calls self-test: %d checks, %d failed" % (total, failed))
    return 1 if failed else 0


def plugin_self_test():
    """Feature 521: the project rules on a small tree in a scratch folder; (failed, checks run)."""
    failed = 0
    count = 0

    def check(name, ok, detail=""):
        nonlocal failed, count
        count += 1
        if not ok:
            failed += 1
            print("FAIL %s %s" % (name, detail))

    check("guard last", includes_guard_last('#include <windows.h>\n#include "../../common/salnocpcalls.h"\n'))
    check("guard not last", not includes_guard_last('#include "../../common/salnocpcalls.h"\n#include <atlbase.h>\n'))
    check("guard in a block comment", not includes_guard_last('#include <windows.h>\n/*\n#include "salnocpcalls.h"\n*/\n'))
    check("guard inside #if 0", not includes_guard_last('#include <windows.h>\n#if 0\n#include "salnocpcalls.h"\n#endif\n'))
    check("guard inside an include guard #ifndef",
          not includes_guard_last('#ifndef P_H\n#define P_H\n#include <windows.h>\n#include "salnocpcalls.h"\n#endif\n'))
    tmp = tempfile.mkdtemp(prefix="tc521st_")
    try:
        def put(rel, text):
            path = os.path.join(tmp, rel)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8") as f:
                f.write(text)

        put("plugins.cfg", "Aa=ON\nbb=off\ncc=On\n")
        check("plugins.cfg read in any case, as the build reads it (522)",
              read_plugins_cfg(tmp) == [("aa", True), ("bb", False), ("cc", True)], repr(read_plugins_cfg(tmp)))
        put("src/vcxproj/salamand.sln",
            'Project("{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}") = "aa", "..\\plugins\\aa\\vcxproj\\aa.vcxproj", "{11111111-1111-1111-1111-111111111111}"\n'
            "EndProject\n"
            "\t\t{11111111-1111-1111-1111-111111111111}.Debug|x64.Build.0 = Debug|x64\n")
        put("src/plugins/aa/vcxproj/aa.vcxproj",
            "<ItemDefinitionGroup><ClCompile><PrecompiledHeader>Use</PrecompiledHeader></ClCompile></ItemDefinitionGroup>\n"
            '<ClCompile Include="..\\precomp.cpp"><PrecompiledHeader>Create</PrecompiledHeader></ClCompile>\n'
            '<ClCompile Include="..\\aa.cpp" />\n'
            '<ClCompile Include="..\\loose.cpp"><PrecompiledHeader>NotUsing</PrecompiledHeader></ClCompile>\n'
            '<ClCompile Include="..\\viaheader.cpp"><PrecompiledHeader>NotUsing</PrecompiledHeader></ClCompile>\n'
            '<ClCompile Include="..\\empty.cpp">\n  <PrecompiledHeader Condition="x64">\n  </PrecompiledHeader>\n</ClCompile>\n'
            '<ClCompile Include="..\\w*.cpp" />\n'
            '<ClCompile Include="..\\attr.cpp" PrecompiledHeader="NotUsing" />\n'
            '<ClCompile Include="..\\selfclose.cpp">\n  <PrecompiledHeader Condition="x64" />\n</ClCompile>\n'
            '<ClCompile Include="..\\gone.cpp;..\\none*.cpp" />\n'
            '<ClCompile Include="..\\..\\..\\common\\dep\\v\\v.c"><PrecompiledHeader>NotUsing</PrecompiledHeader></ClCompile>\n')
        put("src/plugins/aa/precomp.cpp", '#include "precomp.h"\n')
        put("src/plugins/aa/precomp.h", "#include <windows.h>\n")
        put("src/plugins/aa/aa.cpp", '#include "precomp.h"\nvoid f() {}\n')
        put("src/plugins/aa/w1.cpp", '#include "precomp.h"\nvoid w() {}\n')
        put("src/plugins/aa/attr.cpp", "#include <windows.h>\nvoid a() {}\n")
        put("src/plugins/aa/selfclose.cpp", "#include <windows.h>\nvoid s() {}\n")
        put("src/plugins/aa/loose.cpp", "#include <windows.h>\nvoid g() {}\n")
        put("src/plugins/aa/own.h", '#include <windows.h>\n#include "../../common/salnocpcalls.h"\n')
        put("src/plugins/aa/viaheader.cpp", '#include "own.h"\nvoid h() {}\n')
        put("src/plugins/aa/empty.cpp", '#include <windows.h>\nvoid e() {}\n')
        put("src/common/dep/v/v.c", "void v(void) {}\n")
        put("src/plugins/bb/bb.cpp", "void b() { CreateFile(p,0,0,0,0,0,0); DeleteFileA(q); }\n")
        guarded, report, pfind, off = guarded_projects(tmp)
        files, projs, findings = plugin_scan_files(tmp, guarded)
        msgs = [m for _, _, m in pfind + findings]
        check("precomp without guard", any("include salnocpcalls.h last" in m for m in msgs), repr(msgs))
        check("opt-out without guard", any(r == "src/plugins/aa/loose.cpp" for r, _, _ in findings), repr(findings))
        check("empty PrecompiledHeader element is an opt-out", any(r == "src/plugins/aa/empty.cpp" for r, _, _ in findings), repr(findings))
        check("wildcard item expanded", "src/plugins/aa/w1.cpp" in files, repr(files))
        check("PrecompiledHeader as an attribute", any(r == "src/plugins/aa/attr.cpp" for r, _, _ in findings), repr(findings))
        check("self-closing PrecompiledHeader is an opt-out", any(r == "src/plugins/aa/selfclose.cpp" for r, _, _ in findings), repr(findings))
        check("item naming no file reported", sum("names no file" in m for _, _, m in findings) == 2, repr(findings))
        check("opt-out through its header", not any(r == "src/plugins/aa/viaheader.cpp" for r, _, _ in findings), repr(findings))
        counts = dict(off_plugin_counts(tmp, off, name_forms(["CreateFileA", "DeleteFileA"])))
        check("off plug-in reported", counts.get("bb") == 2, repr(counts))
        check("on plug-in without project", any("cc has no built project" in m for m in msgs), repr(msgs))
        check("vendored source skipped", "src/common/dep/v/v.c" not in files, repr(files))
        put("src/plugins/aa/precomp.h", '#include <windows.h>\n#include "../../common/salnocpcalls.h"\n')
        put("src/plugins/aa/loose.cpp", '#include <windows.h>\n#include "../../common/salnocpcalls.h"\nvoid g() {}\n')
        put("src/plugins/aa/empty.cpp", '#include <windows.h>\n#include "../../common/salnocpcalls.h"\nvoid e() {}\n')
        put("src/plugins/aa/attr.cpp", '#include <windows.h>\n#include "../../common/salnocpcalls.h"\nvoid a() {}\n')
        put("src/plugins/aa/selfclose.cpp", '#include <windows.h>\n#include "../../common/salnocpcalls.h"\nvoid s() {}\n')
        put("src/plugins/aa/gone.cpp", '#include "precomp.h"\n')
        put("src/plugins/aa/none1.cpp", '#include "precomp.h"\n')
        put("plugins.cfg", "aa=on\nbb=off\n")
        guarded, report, pfind, off = guarded_projects(tmp)
        files, projs, findings = plugin_scan_files(tmp, guarded)
        check("fixed tree clean", not pfind and not findings, repr(pfind + findings))
        put("src/Directory.Build.props",
            "<Project><ItemDefinitionGroup><ClCompile><DisableSpecificWarnings>4995</DisableSpecificWarnings>"
            "</ClCompile></ItemDefinitionGroup></Project>\n")
        put("src/plugins/aa/Directory.Build.targets", "<Project><ClCompile><AdditionalOptions>/wd4995</AdditionalOptions></ClCompile></Project>\n")
        put("Directory.Build.props", "<Project />\n")
        pf = project_files(tmp, [])
        for rel in ("src/Directory.Build.props", "src/plugins/aa/Directory.Build.targets", "Directory.Build.props"):
            check("Directory.Build file scanned: " + rel, rel in pf, repr(pf))
        offs = [rel for rel in pf if any(PROJECT_OFF_RE.search(l) for l in read_text(os.path.join(tmp, rel)).split("\n"))]
        check("Directory.Build switch found", offs == ["src/Directory.Build.props", "src/plugins/aa/Directory.Build.targets"], repr(offs))
        check("dash form of the switch", bool(PROJECT_OFF_RE.search("<AdditionalOptions>-wd4995</AdditionalOptions>")))
        # review 4: every file read after the guard is scanned; vendored ones get the C4995 rule
        put("src/plugins/aa/aa.cpp", '#include "precomp.h"\n#include "aa.rh2"\n#include "vend/v.h"\nvoid f() {}\n')
        put("src/plugins/aa/aa.rh2", "#define IDS_X 1\n")
        put("src/plugins/aa/vend/v.h", "#pragma warning(disable : 4995)\n")
        saved = VENDORED_DIRS
        try:
            globals()["VENDORED_DIRS"] = saved + ("src/plugins/aa/vend/",)
            files, projs, findings = plugin_scan_files(tmp, guarded)
            vend = plugin_scan_files.vendored
        finally:
            globals()["VENDORED_DIRS"] = saved
        check("resource header after the guard scanned", "src/plugins/aa/aa.rh2" in files, repr(files))
        check("vendored table: a subscript 4995 is no switch, one in a pragma is",
              not pragma_only_findings("v.h", "int* p = &so[4995];\n") and
              len(pragma_only_findings("v.h", "#pragma warning(disable : 4995)\n")) == 1)
        check("vendored header after the guard: C4995 rule", "src/plugins/aa/vend/v.h" in vend and "src/plugins/aa/vend/v.h" not in files
              and bool(pragma_only_findings("v.h", read_text(os.path.join(tmp, "src/plugins/aa/vend/v.h")))), repr(vend))
        # item forms the check cannot read fail closed
        put("src/plugins/aa/vcxproj/forms.vcxproj",
            '<Import Project="forms.props" />\n'
            '<ClCompile Include="..\\aa.cpp" />\n'
            '<ClCompile Update="..\\aa.cpp"><PrecompiledHeader>NotUsing</PrecompiledHeader></ClCompile>\n'
            "<ClCompile Include='..\\aa.cpp' />\n"
            '<ClCompile Condition="x" Include="..\\aa.cpp" />\n')
        put("src/plugins/aa/vcxproj/forms.props", '<ItemGroup><ClCompile Include="..\\aa.cpp" /></ItemGroup>\n'
            "<ItemDefinitionGroup><ClCompile><PrecompiledHeader>Use</PrecompiledHeader></ClCompile></ItemDefinitionGroup>\n")
        un = unreadable_items(tmp, "src/plugins/aa/vcxproj/forms.vcxproj")
        check("unreadable item forms fail closed", len(un) == 4, repr(un))
        # an opt-out source sees the guard before its code, outside a warning push
        check("guard before the code", guard_read_before_code('#include <windows.h>\n#include "salnocpcalls.h"\nvoid f() {}\n'))
        check("guard after the code", not guard_read_before_code('#include <windows.h>\nvoid f() {}\n#include "salnocpcalls.h"\n'))
        check("guard inside a warning push", not guard_read_before_code(
            '#pragma warning(push)\n#include "salnocpcalls.h"\n#pragma warning(pop)\nvoid f() {}\n'))
        check("precompiled header: guard inside a push", not includes_guard_last(
            '#include <windows.h>\n#pragma warning(push)\n#include "salnocpcalls.h"\n'))
        check("guard after a continued #define", guard_read_before_code(
            '#define A(x) \\\n    x\n#include "salnocpcalls.h"\nint a;\n'))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    return failed, count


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
NEG_SOURCE_TEXT = """#include "precomp.h"
// feature 546 negative control: a text shown through the code page
void TcNegativeControl546(HWND hWnd, const char* text)
{
    SetWindowText(hWnd, text);
}
"""
NEG_SOURCE_TEXT_MSG = """#include "precomp.h"
// feature 546 negative control: a text message of a common control in its code-page variant
void TcNegativeControl546(HWND list, LVITEMA* item)
{
    ListView_InsertItem(list, item);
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


# (what, the tlog below the configuration's folder, the recorded source, the project's folder)
NEG_TARGETS = (
    ("core", ("Intermediate", "salamand.tlog"), "\\SRC\\SALAMDR1.CPP", ("src", "vcxproj")),
    # feature 521: a shipped plug-in - small, compiled with its precompiled header
    ("Checksum plug-in", ("plugins", "checksum", "Intermediate", "checksum.tlog"),
     "\\SRC\\PLUGINS\\CHECKSUM\\CHECKSUM.CPP", ("src", "plugins", "checksum", "vcxproj")),
)


def find_tlog(build_dir, config, portable, tlog_parts=("Intermediate", "salamand.tlog")):
    folder = "%s_x64%s" % (config, "_portable" if portable else "")
    cands = glob.glob(os.path.join(build_dir, "**", folder, *tlog_parts, "CL.command.1.tlog"), recursive=True)
    if not cands:
        return None
    return max(cands, key=os.path.getmtime)


def recorded_options(tlog, source_suffix="\\SRC\\SALAMDR1.CPP"):
    data = open(tlog, "rb").read()
    text = data.decode("utf-16-le", errors="replace") if data[:2] == b"\xff\xfe" else data.decode("utf-8", errors="replace")
    text = text.lstrip("\ufeff")
    lines = text.splitlines()
    for i, l in enumerate(lines):
        if l.startswith("^") and l.upper().endswith(source_suffix) and i + 1 < len(lines):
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
    for state in glob.glob(os.path.join(os.path.dirname(tlog), "*.lastbuildstate")):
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
    failed = 0
    for what, tlog_parts, source_suffix, project_parts in NEG_TARGETS:
        code = negative_control_one(root, config, portable, build_dir, what, tlog_parts, source_suffix,
                                    os.path.join(root, *project_parts))
        failed += 1 if code else 0
    if failed:
        print("check_cp_calls negative control: FAILED (%s%s) - the compiler does not refuse code-page calls" % (config, " portable" if portable else ""))
        return 1
    print("check_cp_calls negative control: OK (%s%s: core and a shipped plug-in - an added call fails, a marked one compiles)"
          % (config, " portable" if portable else ""))
    return 0


def negative_control_one(root, config, portable, build_dir, what, tlog_parts, source_suffix, project_dir):
    tlog = find_tlog(build_dir, config, portable, tlog_parts)
    if tlog is None:
        print("check_cp_calls negative control: FAILED - no recorded compile of the %s for %s%s under %s (build it first)"
              % (what, config, " portable" if portable else "", build_dir))
        return 1
    cmd = recorded_options(tlog, source_suffix)
    if cmd is None or "/YU" not in cmd.upper():
        print("check_cp_calls negative control: FAILED - %s holds no precompiled-header compile of %s" % (tlog, source_suffix.lstrip("\\")))
        return 1
    options = strip_options(cmd)
    host = recorded_host(tlog)
    scratch = tempfile.mkdtemp(prefix="tc520nc_")
    failed = 0
    try:
        options, err = private_copies(options, scratch)
        if options is None:
            print("check_cp_calls negative control: FAILED - " + err)
            return 1
        print("  %s:" % what)
        for name, text, must_fail in (("added CreateFile", NEG_SOURCE, True),
                                      ("added ::GetDriveTypeA", NEG_SOURCE_DIRECT, True),
                                      ("added SetWindowText", NEG_SOURCE_TEXT, True),
                                      ("added LVM_INSERTITEM", NEG_SOURCE_TEXT_MSG, True),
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
            print("    %-22s exit %d, error C4995 %s - %s" % (name, code, "yes" if has_4995 else "no", "PASS" if ok else "FAIL"))
            if not ok:
                failed += 1
                print("\n".join("      " + l for l in out.strip().splitlines()[-12:]))
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    return 1 if failed else 0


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
