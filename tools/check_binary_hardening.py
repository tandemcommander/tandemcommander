#!/usr/bin/env python3
r"""Binary hardening check (feature 560): every shipped binary has the protections it is built with.

Reads the PE headers of every *.exe, *.dll, *.spl and *.slg of a Release tree and fails when one lacks

  aslr      loaded at a random address (DYNAMIC_BASE)
  high-va   ... anywhere in the 64-bit address space (HIGH_ENTROPY_VA)
  dep       data is not executed (NX_COMPAT)
  cfg       Control Flow Guard: the flag, and a load configuration with a function table
  cet       may run with the processor's shadow stack (/CETCOMPAT)
  cookie    a security cookie in the load configuration. The C runtime brings one even when the code was compiled
            without /GS, so the project files of shipped binaries are searched for a switched-off protection too
  system32  the static imports come from System32 (/DEPENDENTLOADFLAG:0x800)

The runtime libraries of Microsoft beside the program are taken as Microsoft built them: all but the last two.
A language file (.slg) holds resources only: the first three. The switches are in src\Directory.Build.targets.
/Qspectre leaves no trace in the headers: only a project that switches it off is found.

Usage: python tools/check_binary_hardening.py <Release tree> [--list]
Exit:  0 = nothing found, 1 = a binary lacks a protection, 2 = no tree or no binary
Tests: python tools/test_check_binary_hardening.py
"""
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_runtime_deps import DEFAULT_PATTERN, PE_EXTENSIONS  # noqa: E402

ALL = ("aslr", "high-va", "dep", "cfg", "cet", "cookie", "system32")
AMD64 = 0x8664
NOT_SHIPPED = tuple("src/" + p for p in ("vcxproj/sfx7zip/", "vcxproj/shellext/", "vcxproj/salopen/", "vcxproj/tserver/", "vcxproj/translator/",
                                         "vcxproj/saltests/", "vcxproj/setup/", "setup/", "plugins/zip/vcxproj/selfextr/",
                                         "plugins/pictview/vcxproj/salpvenv"))
OFF = re.compile(r"<(?:BufferSecurityCheck|CETCompat|ControlFlowGuard)\b[^>]*>\s*false\s*<|(?<![^\s>;])[/-](?:GS-|guard:cf-|Qspectre-|CETCOMPAT:NO|NXCOMPAT:NO|DYNAMICBASE:NO)", re.I)


class NotPE(Exception):
    pass


def protections(data):
    """the protections of a 64-bit PE image as a set of names of ALL"""
    try:
        if data[:2] != b"MZ":
            raise NotPE("no MZ header")
        pe, = struct.unpack_from("<I", data, 60)
        if data[pe:pe + 4] != b"PE\0\0":
            raise NotPE("no PE signature")
        machine, sections = struct.unpack_from("<HH", data, pe + 4)
        opt_size, = struct.unpack_from("<H", data, pe + 20)
        opt = pe + 24
        magic, = struct.unpack_from("<H", data, opt)
        if machine != AMD64 or magic != 0x20B:
            raise NotPE("not a 64-bit x64 image (machine 0x%X)" % machine)
        flags, = struct.unpack_from("<H", data, opt + 70)
        count, = struct.unpack_from("<I", data, opt + 108)
        table = [struct.unpack_from("<IIII", data, opt + opt_size + i * 40 + 8) for i in range(sections)]

        def offset(rva):
            for vsize, va, rsize, raw in table:
                if va <= rva < va + min(vsize or rsize, rsize):
                    return raw + rva - va
            raise NotPE("address 0x%X outside the sections" % rva)

        def directory(i):
            return struct.unpack_from("<II", data, opt + 112 + i * 8) if i < count else (0, 0)

        found = {name for name, bit in (("aslr", 0x40), ("high-va", 0x20), ("dep", 0x100)) if flags & bit}
        rva, size = directory(10)  # the load configuration
        if rva and size:
            at = offset(rva)
            length, = struct.unpack_from("<I", data, at)
            if length >= 80 and struct.unpack_from("<H", data, at + 78)[0] == 0x800:
                found.add("system32")
            if length >= 96 and struct.unpack_from("<Q", data, at + 88)[0]:
                found.add("cookie")
            # GuardFlags: 0x100 = instrumented, 0x400 = has a function table
            if length >= 148 and flags & 0x4000 and struct.unpack_from("<I", data, at + 144)[0] & 0x500 == 0x500:
                found.add("cfg")
        rva, size = directory(6)  # the debug directory; type 20 = EX_DLLCHARACTERISTICS
        for i in range(size // 28 if rva else 0):
            entry = offset(rva) + i * 28
            kind, length, _, raw = struct.unpack_from("<IIII", data, entry + 12)
            if kind == 20 and length >= 4 and raw and struct.unpack_from("<I", data, raw)[0] & 1:
                found.add("cet")
        return found
    except struct.error:
        raise NotPE("the file is cut")


def wanted(name):
    name = name.lower()
    if name.endswith(".slg"):
        return ALL[:3]
    return ALL[:5] if re.match(DEFAULT_PATTERN, name) else ALL


def check(tree, show=False):
    count = bad = 0
    for path in sorted(p for p in tree.rglob("*") if p.suffix.lower() in PE_EXTENSIONS and p.is_file()):
        rel = path.relative_to(tree)
        if "intermediate" in [x.lower() for x in rel.parts]:
            continue
        count += 1
        try:
            has = protections(path.read_bytes())
        except NotPE as e:
            print("%s: cannot be read as a binary: %s" % (rel, e))
            bad += 1
            continue
        missing = [p for p in wanted(path.name) if p not in has]
        bad += bool(missing)
        if missing:
            print("%s: lacks %s" % (rel, ", ".join(missing)))
        elif show:
            print("%s: %s" % (rel, " ".join(p for p in ALL if p in has)))
    return count, bad


def switched_off(root):
    """projects of shipped files that switch a protection off - with /GS- the runtime still brings its cookie into the file, so
    the file alone does not show it"""
    cfg = root / "plugins.cfg"
    off = tuple("src/plugins/%s/" % l.split("=")[0].strip().lower() for l in
                (cfg.read_text(encoding="utf-8-sig").splitlines() if cfg.exists() else ()) if re.search(r"=\s*off\b", l.split("#")[0], re.I))
    out = []
    for path in sorted(p for p in (root / "src").rglob("*") if p.suffix.lower() in (".vcxproj", ".props", ".targets")):
        rel = path.relative_to(root).as_posix()
        if rel.lower().startswith(NOT_SHIPPED + off):
            continue
        text = re.sub(r"<!--.*?-->", lambda m: re.sub(r"[^\n]", " ", m.group()), path.read_bytes().decode("utf-8-sig", "replace"), flags=re.S)
        out += ["%s(%d): a protection is switched off: %s" % (rel, text.count("\n", 0, m.start()) + 1, m.group()) for m in OFF.finditer(text)]
    return out


def main():
    args = [a for a in sys.argv[1:] if a != "--list"]
    if "--help" in args or "-h" in args:
        print(__doc__)
        return 0
    if len(args) != 1 or args[0].startswith("-"):
        print("give the Release tree; see --help")
        return 2
    tree = Path(args[0])
    if not tree.is_dir():
        print("no such folder: %s" % tree)
        return 2
    count, bad = check(tree, "--list" in sys.argv[1:])
    for what in switched_off(Path(__file__).resolve().parent.parent):
        print(what)
        bad += 1
    if not count:
        print("no binary below %s" % tree)
        return 2
    print("check_binary_hardening: %d binaries (feature 560)" % count)
    print("check_binary_hardening TOTAL: %d" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
