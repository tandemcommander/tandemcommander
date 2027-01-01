r"""Feature 441: negative controls of tools/check_licence_files.py.

Writes variants of setup/tandemcommander.iss into a temporary folder and runs the check on each:
  as-is   the script of the branch                       -> exit 0
  drop    the 7zip_license.txt entry removed             -> exit 1 (in the ZIP, not installed)
  extra   doc\plugin-vnext-migration.md also installed   -> exit 1 (installed, not in the ZIP)
  source  LICENSE.txt taken from setup\license.txt        -> exit 1 (another source)
  gpl2    LICENSE.txt taken from the repository's LICENSE (version 2, feature 571) -> exit 1
  both2   (feature 571) both lists naming the version 2 text, license_gpl.txt missing -> 3 problems
  rename  the LGPL text installed under another name     -> exit 1 (both directions)
  order, tasks, ifdef, exclude, keep (review 2): an extra entry written DestDir first; the 7-Zip
          licence entry with Tasks, inside #ifdef SIGN, with uninsneveruninstall; the doc\license
          wildcard with Excludes                          -> exit 1 each
  span, hashsp, onlybel, minver, shared (review 3): Tasks hidden on an ISPP continuation line,
          "# ifdef" with a space, OnlyBelowVersion, MinVersion, the flag sharedfile -> exit 1 each
  hidepath, hidesp (review 4): a comment ending in "..\doc\" or in "\   " before an extra entry ->
          exit 1 (ISPP does not continue such a line, so the extra entry is installed)
  pathok  (review 4): a comment ending in "..\doc\license\" before the doc\license entry -> exit 0
  tabend, vt (review 5): a line of only a tab and a backslash ends a continuation (the extra entry
          after it is seen); a VT before "; Tasks:" does not split the line -> exit 1 each
  slashes (review 5): a // comment that contains "; Source: ..." is not an entry -> exit 0
  lead    (review 5): logical_lines drops the leading blanks of a continued line, as ISPP does
  twosp, twotab (review 6): a continued comment, then a line of two spaces (two tabs) and a backslash:
          ISPP continues again and swallows the 7-Zip licence entry -> exit 1 each
  ff, climb (review 7): a comment ending in FF + backslash swallows the 7-Zip licence entry; an extra
          entry whose Source is ..\build\..\doc\... -> exit 1 each
  short   (review 3) a file that only its 8.3 short name matches the wildcard -> reported (NOT DRIVEN
          when %TEMP%'s volume keeps no short names)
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
LICENSE = r'Source: "..\doc\license\license_gpl3.txt"'
LGPL = r'DestName: "license_lgpl21.txt"'


def main():
    with open(ISS, encoding="utf-8-sig") as f:
        text = f.read()
    variants = [
        ("as-is", text, 0),
        ("drop", text.replace(SEVEN, ""), 1),
        ("extra", text.replace(NOTICE, EXTRA + NOTICE), 1),
        ("source", text.replace(LICENSE, r'Source: "license.txt"'), 1),
        ("gpl2", text.replace(LICENSE, r'Source: "..\LICENSE"'), 1),
        ("rename", text.replace(LGPL, r'DestName: "lgpl.txt"'), 1),
        # review 2 (NOTE 1): entries the first version of the guard did not see or did not question
        ("order", text.replace(NOTICE, r'DestDir: "{app}\doc"; Source: "..\doc\plugin-vnext-migration.md"; Flags: ignoreversion' + "\n" + NOTICE), 1),
        ("tasks", text.replace(SEVEN, SEVEN.replace("; Flags: ignoreversion", "; Tasks: desktopicon; Flags: ignoreversion")), 1),
        ("ifdef", text.replace(SEVEN, "#ifdef SIGN\n" + SEVEN + "#endif\n"), 1),
        ("exclude", text.replace(r'Source: "..\doc\license\*.txt"; DestDir: "{app}\doc\license"; Flags: ignoreversion',
                                 r'Source: "..\doc\license\*.txt"; DestDir: "{app}\doc\license"; Excludes: "mit*"; Flags: ignoreversion'), 1),
        ("keep", text.replace(SEVEN, SEVEN.replace("Flags: ignoreversion", "Flags: ignoreversion uninsneveruninstall")), 1),
        # review 3 (NOTEs 1-4): an ISPP line continuation hiding Tasks, "# ifdef" with a space, version limits,
        # sharedfile
        ("span", text.replace(LGPL + "; Flags: ignoreversion", LGPL + "; \\\n  Tasks: desktopicon; Flags: ignoreversion"), 1),
        ("hashsp", text.replace(SEVEN, "# ifdef SIGN\n" + SEVEN + "# endif\n"), 1),
        ("onlybel", text.replace(SEVEN, SEVEN.replace("; Flags:", "; OnlyBelowVersion: 10.0; Flags:")), 1),
        ("minver", text.replace(SEVEN, SEVEN.replace("; Flags:", "; MinVersion: 99.0; Flags:")), 1),
        ("shared", text.replace(SEVEN, SEVEN.replace("Flags: ignoreversion", "Flags: ignoreversion sharedfile")), 1),
        # review 4 (SHOULD): ISPP continues a line only on "<space or tab>\" at its very end - a comment that
        # ends in a path, or in a backslash and spaces, must neither hide the next entry nor swallow one
        ("hidepath", text.replace(NOTICE, "; texts of ..\\doc\\\n" + EXTRA + NOTICE), 1),
        ("hidesp", text.replace(NOTICE, "; note \\   \n" + EXTRA + NOTICE), 1),
        ("pathok", text.replace(r'Source: "..\doc\license\*.txt"', "; every text of ..\\doc\\license\\\n" + r'Source: "..\doc\license\*.txt"'), 0),
        # review 5 (NOTEs 1-4): a line of only a tab and a backslash ends a continuation (ISPP drops the leading
        # whitespace first); a continued value keeps no leading blanks; FF / VT are no line breaks for ISCC; a
        # // comment is not an entry
        ("tabend", text.replace(NOTICE, "; note \\\n\t\\\n" + EXTRA + NOTICE), 1),
        ("vt", text.replace(SEVEN, SEVEN.replace("; Flags: ignoreversion", "\x0b; Tasks: desktopicon; Flags: ignoreversion")), 1),
        ("slashes", text.replace(NOTICE, "// an old entry; " + EXTRA + NOTICE), 0),
        # review 6: a line of two blanks and a backslash continues (ISPP tests the raw line): the comment swallows
        # the 7-Zip licence entry, which is then not installed
        ("twosp", text.replace(SEVEN, "; the two 7-Zip texts \\\n  \\\n" + SEVEN), 1),
        ("twotab", text.replace(SEVEN, "; the two 7-Zip texts \\\n\t\t\\\n" + SEVEN), 1),
        # review 7: an FF before the final backslash continues the line too (ISPP's blanks are #1-#32); a Source that
        # climbs out of ..\build\ again is a licence entry
        ("ff", text.replace(SEVEN, "; 7-Zip's own licence \x0c\\\n" + SEVEN), 1),
        ("climb", text.replace(NOTICE, EXTRA.replace(r'"..\doc\plugin', r'"..\build\..\doc\plugin') + NOTICE), 1),
    ]
    ok = True
    with tempfile.TemporaryDirectory(prefix="tc441chk_") as tmp:
        # review 3 (NOTE 5): a file that only its 8.3 short name matches (longname_d.txtold -> LONGNA~1.TXT); needs
        # a volume with short names - %TEMP% on the system drive normally keeps them
        sys.path.insert(0, os.path.dirname(CHECK))
        import check_licence_files as chk
        lic = os.path.join(tmp, "lic")
        os.makedirs(os.path.join(tmp, "setup"))
        os.makedirs(lic)
        for n in ("a.txt", "longname_d.txtold"):
            with open(os.path.join(lic, n), "w") as f:
                f.write(n)
        mini = os.path.join(tmp, "setup", "mini.iss")
        with open(mini, "w", encoding="utf-8-sig") as f:
            f.write('[Files]\nSource: "..\\lic\\*.txt"; DestDir: "{app}\\doc\\license"; Flags: ignoreversion\n')
        # review 5 (NOTE 2): ISPP drops the leading blanks of a continued line
        joined = chk.logical_lines('Source: "a"; DestDir: "{app}\\s \\\n    ub"; Flags: x\n\t\\\n')
        good = joined[0] == 'Source: "a"; DestDir: "{app}\\s ub"; Flags: x' and joined[1] == "\\"
        ok = ok and good
        print("%-7s %s logical_lines -> %r" % ("lead", "PASS" if good else "FAIL", joined[:2]))
        # feature 571: both lists naming the version 2 text agree with each other - the text itself is checked
        two = os.path.join(ROOT, "LICENSE")
        both = {"license.txt": two, "doc\\license\\license_gpl3.txt": two}
        problems = []
        chk.check_gpl_texts("both", both, problems)
        good = len(problems) == 3 and not chk.gpl_version(ISS) and chk.gpl_version(two) == "2"
        ok = ok and good
        print("%-7s %s %s" % ("both2", "PASS" if good else "FAIL", "; ".join(problems)[:200]))
        sn = chk.short_name(os.path.join(lic, "longname_d.txtold"))
        problems = []
        chk.installer_set(mini, problems, os.path.join(tmp, "setup"))
        if sn and sn.lower().endswith(".txt"):
            good = any("short name" in p for p in problems)
            ok = ok and good
            print("%-7s %s short name %s; %s" % ("short", "PASS" if good else "FAIL", sn, "; ".join(problems)[:140]))
        else:
            print("%-7s NOT DRIVEN - the temporary volume keeps no 8.3 short name (%r)" % ("short", sn))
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
