#!/usr/bin/env python3
r"""Library load check (feature 560): the program says where a library comes from.

LoadLibrary("x.dll") searches the program's folder and, asked by an older rule, the current folder and PATH:
whoever can write there puts a library of theirs into the program. Every call of a load function in the core
and in the shipped plug-ins therefore names the place:

  a library of Windows   LoadLibraryExW(L"x.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32)
                         (as data: LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_SEARCH_SYSTEM32)
  a library of ours      by its full path: SalLoadLibrary in the core, else LoadLibraryExW(path, NULL,
                         LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32)
  anything else          a mark on the line of the call or in the comment before it:
                         // dll load: <reason of at least three words>

LOAD_LIBRARY_SEARCH_DEFAULT_DIRS and _APPLICATION_DIR do not count: they search the program's folder.
A condition among the flags does not count either (one of its branches can name nothing), nor a bare name with DLL_LOAD_DIR only.
SetDllDirectory and SetDefaultDllDirectories change the rules of the whole process: the same holds for them (SetDllDirectoryW(L"") only takes a
folder away). Not seen: a call through a pointer or a macro of another name, and CLibrary::Load of the 7-Zip code (7zclient.cpp uses LoadEx).
A mark that guards nothing is a finding. The check also compares src\manifest_release.xml with
src\manifest.xml (the same but for the <file> entries) and those entries with the runtime files of
src\vcxproj\copy_vc_runtime.cmd: a runtime library beside the program that the manifest does not name is not
found by Windows (/DEPENDENTLOADFLAG:0x800, src\Directory.Build.targets) and the program does not start.

Left out: vendored code (7za, exif, ...), tools that are not shipped and plug-ins that are off in plugins.cfg.

Usage: python tools/check_dll_loads.py [--root DIR] [--list]    exit 0 = nothing found, 1 = findings
Tests: python tools/test_check_dll_loads.py
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_plugin_services import strip  # noqa: E402  (comments and literals become spaces)

CODE = {".cpp", ".h", ".c", ".cc", ".cxx", ".hpp", ".inc", ".inl"}
SKIP = ("common/dep/", "translator/", "tserver/", "salopen/", "setup/", "sfx7zip/", "reglib/src/tester.cpp", "saltests/",
        "plugins/7zip/7za/", "plugins/pictview/exif/", "plugins/pictview/pvenvelope.cpp", "plugins/zip/zip2sfx/",
        "plugins/zip/sfxmake/", "plugins/zip/selfextr/", "plugins/portables/wtl/",
        # the HANDLES wrappers: they pass on what the caller asked for
        "common/handles.", "plugins/shared/mhandles.")
CALL = re.compile(r"\b(?:Afx)?LoadLibrary(?:(?:Ex)?[AW]?|ExU8)\s*\(|\bLoadPackagedLibrary\s*\("
                  r"|\bSet(?:Default)?DllDirector(?:y[AW]?|ies)\s*\(")
EMPTY = re.compile(r"\bSetDllDirectory[AW]?\s*\(\s*(?:L|TEXT\(\s*|_T\(\s*)?\"\"\s*\)")  # it only takes a folder away
METHOD = re.compile(r"(?:\.|->)\s*$")
DECLARATION = re.compile(r"\b(?:HINSTANCE|HMODULE)\s+(?:WINAPI\s+)?(?:\w+::)?$")
FLAG = re.compile(r"\bLOAD_LIBRARY_SEARCH_(?:SYSTEM32|DLL_LOAD_DIR)\b|\bSAL_DLL_(?:LOAD_OWN|DEFAULT_DIRS)\b")
OPEN = re.compile(r"\bLOAD_LIBRARY_SEARCH_(?:DEFAULT_DIRS|APPLICATION_DIR)\b")  # they include the program's folder
DOUBT = re.compile(r"\?|\bLOAD_WITH_ALTERED_SEARCH_PATH\b")  # a condition can choose no flag; the old order searches PATH
MARK = re.compile(r"//.*?\bdll load:\s*(.*)")


def disabled(root):
    cfg = root / "plugins.cfg"
    lines = cfg.read_text(encoding="utf-8-sig").splitlines() if cfg.exists() else []
    return tuple("plugins/%s/" % l.split("=")[0].strip().lower() for l in lines
                 if re.search(r"=\s*off\b", l.split("#")[0], re.I))


def read(path):
    data = path.read_bytes()
    if data[:2] in (b"\xff\xfe", b"\xfe\xff"):
        return data.decode("utf-16", "replace")
    return data.decode("utf-8-sig", "replace")


def call_end(code, start):
    depth = 0
    for i in range(start, len(code)):
        depth += {"(": 1, ")": -1}.get(code[i], 0)
        if depth == 0:
            return i + 1
    return len(code)


def restricted(call, original):
    """does the call name its search rule? 'call' without comments and literals, 'original' with them"""
    if OPEN.search(call) or not FLAG.search(call):
        return False
    flags = call[FLAG.search(call).start() - len(call):]
    flags = call[max(call.rfind(",", 0, len(call) - len(flags)), 0):]
    if DOUBT.search(flags):
        return False
    literal = re.search(r"\(\s*(?:_T\(\s*|TEXT\(\s*|L)?\"([^\"]*)\"", original)  # a bare name needs System32
    return not (literal and not re.search(r"[\\/]", literal.group(1)) and "LOAD_LIBRARY_SEARCH_SYSTEM32" not in call)


def scan(text):
    """[(line from 1, the call, reason or None)] of the calls without a search flag, [(line, what)] of bad marks"""
    text = text.replace("\r\n", "\n")
    if "LoadLibrary" not in text and "LoadPackagedLibrary" not in text and "DllDirector" not in text and "dll load:" not in text:
        return [], []
    code, lines = strip(text), text.split("\n")
    stripped = code.split("\n")
    marks = {n: m.group(1).strip() for n, l in enumerate(lines) for m in [MARK.search(l)] if m}
    used, found, bad = set(), [], []
    for m in CALL.finditer(code):
        before = code[max(0, m.start() - 60):m.start()]
        if METHOD.search(before) or DECLARATION.search(before):
            continue
        end = call_end(code, m.end() - 1)
        if EMPTY.match(text, m.start()) or restricted(code[m.start():end], text[m.start():end]):
            continue
        n = code.count("\n", 0, m.start())
        k = n
        while k not in marks and k > 0 and k > n - 6 and (k == n or not stripped[k].strip()) and not stripped[k - 1].strip():
            k -= 1  # up through the comment before the call
        reason = marks.get(k)
        if reason is not None:
            used.add(k)
            if len(reason.split()) < 3:
                bad.append((k + 1, "the mark needs a reason of at least three words"))
        found.append((n + 1, " ".join(text[m.start():end].split())[:90], reason))
    bad += [(n + 1, "the mark guards nothing (no load without a search flag here)") for n in marks if n not in used]
    return found, sorted(bad)


def manifest_findings(root):
    src = root / "src"
    names = [src / "manifest.xml", src / "manifest_release.xml", src / "vcxproj" / "copy_vc_runtime.cmd"]
    missing = [n for n in names if not n.exists()]
    if missing:
        return ["%s is missing" % n for n in missing]
    plain, release, copy = (read(n).replace("\r\n", "\n") for n in names)
    no_comments = lambda t: re.sub(r"<!--.*?-->", "", t, flags=re.S)  # noqa: E731
    entry = re.compile(r"<file\b[^>]*?\bname\s*=\s*\"([^\"]+)\"[^>]*?(?:/>|>\s*</file>)")
    files = {f.lower() for f in entry.findall(no_comments(release))}
    m = re.search(r'RUNTIME_FILES=([^"\n]+)"', copy)
    copied = set(m.group(1).lower().split()) if m else set()
    out = []
    if not copied:
        out.append("src/vcxproj/copy_vc_runtime.cmd: RUNTIME_FILES not found")
    if files != copied:
        out.append("src/manifest_release.xml names %s, copy_vc_runtime.cmd ships %s - the program does not start without "
                   "a runtime library it imports" % (sorted(files), sorted(copied)))
    if entry.search(no_comments(plain)):
        out.append("src/manifest.xml has <file> entries - a Debug build has no runtime beside it, they belong to manifest_release.xml")
    squeeze = lambda t: "".join(entry.sub("", no_comments(t)).split())  # noqa: E731
    if squeeze(plain) != squeeze(release):
        out.append("src/manifest_release.xml differs from src/manifest.xml in more than the <file> entries")
    return out


def check(root, show=False):
    src, off = root / "src", disabled(root)
    findings = marked = count = 0
    for path in sorted(src.rglob("*")):
        rel = path.relative_to(src).as_posix()
        if path.suffix.lower() not in CODE or rel.lower().startswith(SKIP + off) or not path.is_file():
            continue
        count += 1
        found, bad = scan(read(path))
        for line, call, reason in found:
            if reason is None:
                findings += 1
                print("src/%s:%d: %s - say where the library comes from (LOAD_LIBRARY_SEARCH_...) or mark it "
                      "// dll load: <reason>" % (rel, line, call))
            else:
                marked += 1
                if show:
                    print("src/%s:%d: marked - %s (%s)" % (rel, line, call, reason))
        for line, what in bad:
            findings += 1
            print("src/%s:%d: %s" % (rel, line, what))
    for what in manifest_findings(root):
        findings += 1
        print(what)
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
    print("check_dll_loads: %d marked place(s) in %d files (feature 560)" % (marked, count))
    print("check_dll_loads TOTAL: %d" % findings)
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
