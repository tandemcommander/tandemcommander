r"""Feature 441: negative controls of tools/check_licence_files.py.

Writes variants of setup/tandemcommander.iss into a temporary folder and runs the check on each:
  as-is   the script of the branch                       -> exit 0
  drop    the 7zip_license.txt entry removed             -> exit 1 (in the ZIP, not installed)
  extra   doc\plugin-vnext-migration.md also installed   -> exit 1 (installed, not in the ZIP)
  source  LICENSE.txt taken from setup\license.txt        -> exit 1 (another source)
  rename  the LGPL text installed under another name     -> exit 1 (both directions)
  order, tasks, ifdef, exclude, keep (review 2): an extra entry written DestDir first; the 7-Zip
          licence entry with Tasks, inside #ifdef SIGN, with uninsneveruninstall; the doc\license
          wildcard with Excludes                          -> exit 1 each
Every variant must change the script (asserted). Prints one line per variant and
"NEGATIVES: PASS" / "NEGATIVES: FAIL"; exit code 0 / 1.
Usage: python specs/441-installer-licence-texts/probe/check_negatives.py
"""

import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
ISS = os.path.join(ROOT, "setup", "tandemcommander.iss")
CHECK = os.path.join(ROOT, "tools", "check_licence_files.py")

SEVEN = r'Source: "..\src\plugins\7zip\7za\DOC\License.txt"; DestDir: "{app}\doc\license"; DestName: "7zip_license.txt"; Flags: ignoreversion' + "\n"
NOTICE = r'Source: "..\doc\third_party.txt"'
EXTRA = r'Source: "..\doc\plugin-vnext-migration.md"; DestDir: "{app}\doc"; Flags: ignoreversion' + "\n"
LICENSE = r'Source: "..\LICENSE"'
LGPL = r'DestName: "license_lgpl21.txt"'


def main():
    with open(ISS, encoding="utf-8-sig") as f:
        text = f.read()
    variants = [
        ("as-is", text, 0),
        ("drop", text.replace(SEVEN, ""), 1),
        ("extra", text.replace(NOTICE, EXTRA + NOTICE), 1),
        ("source", text.replace(LICENSE, r'Source: "license.txt"'), 1),
        ("rename", text.replace(LGPL, r'DestName: "lgpl.txt"'), 1),
        # review 2 (NOTE 1): entries the first version of the guard did not see or did not question
        ("order", text.replace(NOTICE, r'DestDir: "{app}\doc"; Source: "..\doc\plugin-vnext-migration.md"; Flags: ignoreversion' + "\n" + NOTICE), 1),
        ("tasks", text.replace(SEVEN, SEVEN.replace("; Flags: ignoreversion", "; Tasks: desktopicon; Flags: ignoreversion")), 1),
        ("ifdef", text.replace(SEVEN, "#ifdef SIGN\n" + SEVEN + "#endif\n"), 1),
        ("exclude", text.replace(r'Source: "..\doc\license\*.txt"; DestDir: "{app}\doc\license"; Flags: ignoreversion',
                                 r'Source: "..\doc\license\*.txt"; DestDir: "{app}\doc\license"; Excludes: "mit*"; Flags: ignoreversion'), 1),
        ("keep", text.replace(SEVEN, SEVEN.replace("Flags: ignoreversion", "Flags: ignoreversion uninsneveruninstall")), 1),
    ]
    ok = True
    with tempfile.TemporaryDirectory(prefix="tc441chk_") as tmp:
        for name, body, want in variants:
            if name != "as-is" and body == text:
                print("%-7s FAIL the variant did not change the script" % name)
                ok = False
                continue
            path = os.path.join(tmp, name + ".iss")
            with open(path, "w", encoding="utf-8-sig") as f:
                f.write(body)
            r = subprocess.run([sys.executable, CHECK, "--iss", path], capture_output=True, text=True)
            last = [l for l in r.stdout.splitlines() if "FAILED" not in l and "OK" not in l]
            good = r.returncode == want
            ok = ok and good
            print("%-7s %s exit %d (want %d) %s" % (name, "PASS" if good else "FAIL", r.returncode, want, "; ".join(last)[:160]))
    print("NEGATIVES: %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
