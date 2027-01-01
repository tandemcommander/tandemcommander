r"""Feature 441: the installer and the portable ZIP carry the same licence texts.

setup\tandemcommander.iss installs, besides the Release tree, the licence texts that the third-party
notice (doc\third_party.txt) promises - the GPL version 3 as LICENSE.txt, the notice itself, doc\license\*.txt, the LGPL
2.1 text and 7-Zip's licence. The portable ZIP takes the same set from
tools\portable\make_portable_zip.py licence_files(). The two lists are written in two languages; a
text added to only one of them would ship in one package and not in the other, and nothing else
would report it, so build.cmd runs this check on every build.

Every [Files] entry of the installer script whose Source is not under ..\build\ is read as a licence
entry (its fields in any order, ISPP line continuations joined): its installed name (DestDir below
{app}, plus DestName or the file name; a wildcard Source is expanded in the repository as Inno Setup
does - a file that only its 8.3 short name would match is reported) and its source file. The check
passes when those names and sources are exactly licence_files()'s and every source exists; it
refuses a licence entry that would not be in every installation or would stay at uninstall (inside
an ISPP #if, with Tasks / Components / Check / Languages / Excludes / Before- or AfterInstall /
MinVersion / OnlyBelowVersion, or with a flag such as uninsneveruninstall, sharedfile,
onlyifdoesntexist, skipifsourcedoesntexist). It does not follow #include / #emit (the script uses
neither).

Feature 571: the packages are offered under the GPL version 3 or later, our source files stay under
version 2 or later. So LICENSE.txt of both packages must be the version 3 text - not the repository's
LICENSE, which is version 2 - and both texts must be in doc\license (license_gpl.txt,
license_gpl3.txt).

Usage: python tools/check_licence_files.py [--iss <installer script>] [--help]
  --iss  check another copy of the script (a negative control); default setup\tandemcommander.iss
Exit code 0 when the two sets are equal and the GPL texts are right, 1 otherwise (each problem is
listed).
"""

import fnmatch
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SETUP = os.path.join(ROOT, "setup")
# fields and flags that make an entry conditional or keep it at uninstall - refused for a licence text
CONDITIONAL_KEYS = ("tasks", "components", "check", "languages", "excludes", "beforeinstall", "afterinstall",
                    "minversion", "onlybelowversion")
REFUSED_FLAGS = {"dontcopy", "external", "skipifsourcedoesntexist", "uninsneveruninstall", "onlyifdestfileexists",
                 "onlyifdoesntexist", "recursesubdirs", "deleteafterinstall", "sharedfile"}
# the GPL texts of both packages and the version each must be (feature 571)
GPL_TEXTS = {"license.txt": "3", "doc\\license\\license_gpl3.txt": "3", "doc\\license\\license_gpl.txt": "2"}
GPL_TITLE = re.compile(r"\s*GNU GENERAL PUBLIC LICENSE\s+Version (\d+), ")
PP_IF = re.compile(r"#\s*if", re.IGNORECASE)        # #if, #ifdef, #ifndef, "# ifdef" (ISPP allows the space)
PP_ENDIF = re.compile(r"#\s*endif", re.IGNORECASE)
CONTINUED = re.compile(r".[\x01- ]\\$")             # ISPP's line continuation, on the raw line (see logical_lines)
PP_BLANKS = "".join(chr(c) for c in range(1, 33))  # ISPP's blanks: every character #1-#32 (review 7)


def short_name(path):
    """The 8.3 short name of an existing file (Windows; '' when the volume keeps none)."""
    if os.name != "nt":
        return ""
    import ctypes
    buf = ctypes.create_unicode_buffer(1024)
    n = ctypes.windll.kernel32.GetShortPathNameW(path, buf, len(buf))
    return os.path.basename(buf.value) if 0 < n < len(buf) else ""


def logical_lines(text):
    """The script's lines with ISPP line continuations joined, as ISPP does it (measured with ISCC 7
    and #expr SaveToFile in reviews 4-6, 34 cases): a physical line is continued when the raw line,
    leading blanks included, ends in a space or tab followed by a backslash with at least one character
    before that blank - so "; note \\", "x \\" and two spaces + "\\" continue, while "\\" alone, one
    blank + "\\", a path that ends in a backslash ("..\\doc\\") and a backslash followed by blanks do
    not. A continued line's leading blanks are dropped ("{app}\\s \\" + "    ub" is "{app}\\s ub").
    A "blank" is any character #1-#32 for ISPP, not only a space or tab (review 7: FF before the
    backslash continues the line). Lines end at LF only (the file is read with universal newlines, so CR LF and a lone CR end a line
    too); FF, VT, NEL, U+2028 are ordinary characters for ISCC (review 5), so no splitlines()."""
    out, cur = [], None
    for raw in text.split("\n"):
        line = raw.lstrip(PP_BLANKS)
        cur = line if cur is None else cur + line
        if CONTINUED.search(raw):
            cur = cur[:-1]
            continue
        out.append(cur)
        cur = None
    if cur is not None:
        out.append(cur)
    return out


def split_entry(line):
    """'Source: "a"; DestDir: "{app}"; Flags: x' -> {'source': 'a', 'destdir': '{app}', 'flags': 'x'}."""
    fields = {}
    part, quoted = "", False
    parts = []
    for ch in line:
        if ch == '"':
            quoted = not quoted
        if ch == ";" and not quoted:
            parts.append(part)
            part = ""
        else:
            part += ch
    parts.append(part)
    for p in parts:
        if ":" not in p:
            continue
        key, value = p.split(":", 1)
        value = value.strip()
        if len(value) >= 2 and value[0] == '"' and value[-1] == '"':
            value = value[1:-1]
        fields[key.strip().lower()] = value
    return fields


def installer_set(iss_path, problems, setup_dir=SETUP):
    """{installed name (lower case, backslashes): source path} of the licence entries of [Files]."""
    with open(iss_path, encoding="utf-8-sig") as f:
        lines = logical_lines(f.read())
    section, result, depth = "", {}, 0
    for line in lines:
        s = line.strip()
        # ISPP conditions (#if / #ifdef / #ifndef ... #endif): an entry inside one is not in every installer
        if PP_ENDIF.match(s):
            depth = max(0, depth - 1)
            continue
        if PP_IF.match(s):
            depth += 1
            continue
        if s.startswith("[") and s.endswith("]"):
            section = s[1:-1].lower()
            continue
        if section != "files" or not s or s.startswith(";") or s.startswith("#") or s.startswith("//"):
            continue
        e = split_entry(s)
        if "source" not in e:
            continue
        src = e["source"]
        # the Release tree (..\build\...); a path that climbs out of it again (..\build\..\doc\x) is not
        build = os.path.normcase(os.path.join(os.path.dirname(os.path.abspath(setup_dir)), "build")) + os.sep
        if os.path.normcase(os.path.normpath(os.path.join(os.path.abspath(setup_dir), src))).startswith(build):
            continue
        # a licence text must be in every installation and leave with it
        if depth:
            problems.append("licence entry inside an ISPP #if (not in every installer): %s" % s)
        for key in CONDITIONAL_KEYS:
            if key in e:
                problems.append("licence entry with %s (not in every installation): %s" % (key, s))
        flags = set(e.get("flags", "").lower().split())
        for flag in sorted(flags & REFUSED_FLAGS):
            problems.append("licence entry with the flag %s: %s" % (flag, s))
        dest = e.get("destdir", "")
        if not dest.lower().startswith("{app}"):
            problems.append("installer entry outside {app}: %s" % s)
            continue
        sub = dest[len("{app}"):].strip("\\")
        path = os.path.normpath(os.path.join(setup_dir, src))
        if any(c in src for c in "*?"):
            if "destname" in e:
                problems.append("installer entry with a wildcard and a DestName: %s" % s)
            # like Inno Setup (and the packer's os.listdir): every file whose name matches, also a
            # name that starts with a dot (glob would skip it)
            folder, pattern = os.path.split(path)
            files = [n for n in (os.listdir(folder) if os.path.isdir(folder) else []) if os.path.isfile(os.path.join(folder, n))]
            names = sorted(n for n in files if fnmatch.fnmatch(n.lower(), pattern.lower()))
            # Inno Setup matches the 8.3 short name too (LONGNA~1.TXT for longname.txtold): a file that
            # only its short name brings in would be installed but not packed
            for n in files:
                if n not in names:
                    sn = short_name(os.path.join(folder, n))
                    if sn and fnmatch.fnmatch(sn.lower(), pattern.lower()):
                        problems.append("installer wildcard %s also takes %s through its short name %s" % (src, n, sn))
            if not names:
                problems.append("installer wildcard matches nothing: %s" % src)
            pairs = [(n, os.path.join(folder, n)) for n in names]
        else:
            pairs = [(e.get("destname") or os.path.basename(path), path)]
        for name, p in pairs:
            rel = (sub + "\\" + name if sub else name).lower()
            if rel in result:
                problems.append("installer installs %s twice" % rel)
            result[rel] = os.path.normcase(os.path.abspath(p))
    return result


def zip_set():
    sys.path.insert(0, os.path.join(ROOT, "tools", "portable"))
    import make_portable_zip  # noqa: E402 (the packer's own list)
    return {rel.replace("/", "\\").lower(): os.path.normcase(os.path.abspath(p))
            for rel, p in make_portable_zip.licence_files()}


def gpl_version(path):
    """'2' / '3' for a file that begins with the title of the GNU GPL, '' for anything else."""
    with open(path, encoding="utf-8-sig", errors="replace") as f:
        m = GPL_TITLE.match(f.read(400))
    return m.group(1) if m else ""


def check_gpl_texts(name, files, problems):
    for rel, want in sorted(GPL_TEXTS.items()):
        if rel not in files:
            problems.append("%s: %s is missing (it must be the GPL version %s)" % (name, rel, want))
        elif os.path.isfile(files[rel]):
            got = gpl_version(files[rel])
            if got != want:
                problems.append("%s: %s must be the GPL version %s, %s is %s" % (
                    name, rel, want, files[rel], "version " + got if got else "not a GPL text"))


def main(argv):
    if len(argv) > 1 and argv[1] in ("--help", "-h", "/?"):
        print(__doc__.strip())
        return 0
    iss = os.path.join(SETUP, "tandemcommander.iss")
    if len(argv) > 2 and argv[1] == "--iss":
        iss = os.path.abspath(argv[2])
    elif len(argv) > 1:
        print("check_licence_files: unknown argument %s (see --help)" % argv[1])
        return 1
    problems = []
    inst = installer_set(iss, problems)
    packed = zip_set()
    for rel in sorted(set(packed) - set(inst)):
        problems.append("in the portable ZIP, not installed: %s" % rel)
    for rel in sorted(set(inst) - set(packed)):
        problems.append("installed, not in the portable ZIP: %s" % rel)
    for rel in sorted(set(inst) & set(packed)):
        if inst[rel] != packed[rel]:
            problems.append("%s comes from %s in the installer, from %s in the ZIP" % (rel, inst[rel], packed[rel]))
    for rel, p in sorted(packed.items()):
        if not os.path.isfile(p):
            problems.append("source of %s is missing: %s" % (rel, p))
    check_gpl_texts("installer", inst, problems)
    check_gpl_texts("portable ZIP", packed, problems)
    if problems:
        for p in problems:
            print("check_licence_files: " + p)
        print("check_licence_files: FAILED - the installer (%s) and the portable ZIP must carry the same licence texts, LICENSE.txt the GPL version 3" % iss)
        return 1
    print("check_licence_files: OK - %d licence files, the same in the installer and the portable ZIP; LICENSE.txt is the GPL version 3" % len(inst))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
