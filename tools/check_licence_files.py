r"""Feature 441: the installer and the portable ZIP carry the same licence texts.

setup\tandemcommander.iss installs, besides the Release tree, the licence texts that the third-party
notice (doc\third_party.txt) promises - the GPL text, the notice itself, doc\license\*.txt, the LGPL
2.1 text and 7-Zip's licence. The portable ZIP takes the same set from
tools\portable\make_portable_zip.py licence_files(). The two lists are written in two languages; a
text added to only one of them would ship in one package and not in the other, and nothing else
would report it, so build.cmd runs this check on every build.

Every [Files] entry of the installer script whose Source is not under ..\build\ is read as a licence
entry: its installed name (DestDir below {app}, plus DestName or the file name; a wildcard Source is
expanded in the repository) and its source file. The check passes when those names and sources are
exactly licence_files()'s, and every source exists.

Usage: python tools/check_licence_files.py [--iss <installer script>] [--help]
  --iss  check another copy of the script (a negative control); default setup\tandemcommander.iss
Exit code 0 when the two sets are equal, 1 when they differ (each difference is listed).
"""

import glob
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SETUP = os.path.join(ROOT, "setup")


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


def installer_set(iss_path, problems):
    """{installed name (lower case, backslashes): source path} of the licence entries of [Files]."""
    with open(iss_path, encoding="utf-8-sig") as f:
        lines = f.read().splitlines()
    section, result = "", {}
    for line in lines:
        s = line.strip()
        if s.startswith("[") and s.endswith("]"):
            section = s[1:-1].lower()
            continue
        if section != "files" or not s.lower().startswith("source:"):
            continue
        e = split_entry(s)
        src = e.get("source", "")
        if src.lower().startswith("..\\build\\"):
            continue
        dest = e.get("destdir", "")
        if not dest.lower().startswith("{app}"):
            problems.append("installer entry outside {app}: %s" % s)
            continue
        sub = dest[len("{app}"):].strip("\\")
        path = os.path.normpath(os.path.join(SETUP, src))
        if any(c in src for c in "*?"):
            if "destname" in e:
                problems.append("installer entry with a wildcard and a DestName: %s" % s)
            matches = sorted(glob.glob(path))
            if not matches:
                problems.append("installer wildcard matches nothing: %s" % src)
            pairs = [(os.path.basename(m), m) for m in matches]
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
    if problems:
        for p in problems:
            print("check_licence_files: " + p)
        print("check_licence_files: FAILED - the installer (%s) and the portable ZIP must carry the same licence texts" % iss)
        return 1
    print("check_licence_files: OK - %d licence files, the same in the installer and the portable ZIP" % len(inst))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
