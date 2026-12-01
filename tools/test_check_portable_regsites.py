r"""Tests of tools/check_portable_regsites.py (feature 443).

Each test builds a small source tree in a temporary folder and runs the check on it with
--root. Run from the repository root:

    python -m unittest tools/test_check_portable_regsites.py -v

Negative control: NEG_CHECK=<path of another version of the check> runs the same tests against
that script; a script without --root is copied into the fixture's tools\ folder and run from
there (its root is two folders above the script). The check of f257310a fails the plug-in and
src\common header cases.
"""

import os
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
CHECK = os.environ.get("NEG_CHECK") or os.path.join(HERE, "check_portable_regsites.py")
UNMARKED = "    RegCreateKeyExW(HKEY_CURRENT_USER, L\"Software\\\\X\", 0, 0, 0, KEY_WRITE, 0, &k, 0);\n"
MARKED = "    RegCreateKeyExW(HKEY_CURRENT_USER, L\"Software\\\\X\", 0, 0, 0, KEY_WRITE, 0, &k, 0); // portable: test\n"


class CheckTest(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.mkdtemp(prefix="tc443_")
        os.makedirs(os.path.join(self.root, "src", "common", "dep"))
        os.makedirs(os.path.join(self.root, "src", "reglib", "src"))
        os.makedirs(os.path.join(self.root, "src", "plugins"))
        self.write("src/main.cpp", "int main() { return 0; }\n")

    def tearDown(self):
        shutil.rmtree(self.root, ignore_errors=True)

    def write(self, rel, text):
        path = os.path.join(self.root, *rel.split("/"))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8-sig", newline="\r\n") as f:
            f.write(text)

    def run_check(self, *args):
        if os.environ.get("NEG_CHECK"):
            # an older check has no --root: run a copy from the fixture's tools\ folder
            os.makedirs(os.path.join(self.root, "tools"), exist_ok=True)
            script = os.path.join(self.root, "tools", "check_portable_regsites.py")
            shutil.copyfile(CHECK, script)
            cmd = [sys.executable, script] + list(args)
        else:
            cmd = [sys.executable, CHECK, "--root", self.root] + list(args)
        p = subprocess.run(cmd, capture_output=True, text=True)
        return p.returncode, p.stdout + p.stderr

    def assertFails(self, rel, line):
        code, out = self.run_check()
        self.assertEqual(code, 1, out)
        self.assertIn("%s:%d:" % (os.path.normpath(rel), line), out)

    def test_clean_tree_passes(self):
        code, out = self.run_check()
        self.assertEqual(code, 0, out)
        self.assertIn("OK (0 classified sites)", out)

    def test_unmarked_nested_plugin_cpp_fails(self):
        self.write("src/plugins/zip/zip2sfx/a.cpp", "void f()\n{\n" + UNMARKED + "}\n")
        self.assertFails("src/plugins/zip/zip2sfx/a.cpp", 3)

    def test_unmarked_plugin_c_fails(self):
        self.write("src/plugins/x/b.c", "void f()\n{\n" + UNMARKED + "}\n")
        self.assertFails("src/plugins/x/b.c", 3)

    def test_unmarked_plugin_header_fails(self):
        self.write("src/plugins/x/c.h", "inline void f()\n{\n" + UNMARKED + "}\n")
        self.assertFails("src/plugins/x/c.h", 3)

    def test_unmarked_common_header_fails(self):
        self.write("src/common/d.h", "inline void f()\n{\n" + UNMARKED + "}\n")
        self.assertFails("src/common/d.h", 3)

    def test_unmarked_core_still_fails(self):
        self.write("src/e.cpp", UNMARKED)
        self.assertFails("src/e.cpp", 1)

    def test_marked_sites_pass_and_count(self):
        self.write("src/plugins/x/a.cpp", MARKED)
        self.write("src/common/d.h", MARKED)
        self.write("src/e.cpp", MARKED)
        code, out = self.run_check()
        self.assertEqual(code, 0, out)
        self.assertIn("OK (3 classified sites)", out)

    def test_reg_open_current_user_counts(self):
        self.write("src/plugins/x/a.cpp", "    RegOpenCurrentUser(KEY_READ, &k);\n")
        self.assertFails("src/plugins/x/a.cpp", 1)

    def test_comments_literals_and_longer_names_ignored(self):
        self.write("src/plugins/x/a.cpp",
                   "// HKEY_CURRENT_USER in a comment\n"
                   "/* a block comment\n"
                   "   HKEY_CURRENT_USER inside it */\n"
                   "const wchar_t* n = L\"HKEY_CURRENT_USER\";\n"
                   "HKEY k = HKEY_CURRENT_USER_X;\n"
                   "int MyRegOpenCurrentUserX = 0;\n")
        code, out = self.run_check()
        self.assertEqual(code, 0, out)
        self.assertIn("OK (0 classified sites)", out)

    def test_local_settings_root_counts(self):
        self.write("src/plugins/x/a.cpp", "HKEY k = HKEY_CURRENT_USER_LOCAL_SETTINGS;\n")
        self.assertFails("src/plugins/x/a.cpp", 1)

    def test_marker_in_a_string_does_not_count(self):
        self.write("src/plugins/x/a.cpp",
                   "    RegCreateKeyExA(HKEY_CURRENT_USER, \"portable: no\", 0, 0, 0, KEY_WRITE, 0, &k, 0);\n")
        self.assertFails("src/plugins/x/a.cpp", 1)

    def test_marker_in_a_block_comment_counts(self):
        self.write("src/plugins/x/a.cpp", "    f(HKEY_CURRENT_USER /* portable: test */);\n")
        code, out = self.run_check()
        self.assertEqual(code, 0, out)
        self.assertIn("OK (1 classified sites)", out)

    def test_marker_in_the_middle_of_a_comment_does_not_count(self):
        self.write("src/plugins/x/a.cpp", "    f(HKEY_CURRENT_USER); // not portable: TODO\n")
        self.assertFails("src/plugins/x/a.cpp", 1)

    def test_digit_separator_does_not_hide_a_site(self):
        self.write("src/plugins/x/a.cpp",
                   "    int n = 1'000; f(HKEY_CURRENT_USER);\n"
                   "    int m = 0xFF'FF; g(HKEY_CURRENT_USER);\n"
                   "    wchar_t c = L'\"'; h(HKEY_CURRENT_USER); // portable: test\n")
        code, out = self.run_check()
        self.assertEqual(code, 1, out)
        self.assertIn("a.cpp:1:", out)
        self.assertIn("a.cpp:2:", out)
        self.assertNotIn("a.cpp:3:", out)

    def test_prefixed_character_literal_is_a_literal(self):
        # L'"' must close at its own apostrophe: read as a separator, the '"' would open a string
        # that swallows the site
        self.write("src/plugins/x/a.cpp", "    wchar_t q = L'\"'; f(HKEY_CURRENT_USER); // \"\n")
        self.assertFails("src/plugins/x/a.cpp", 1)

    def test_unmarked_core_c_fails(self):
        self.write("src/f.c", UNMARKED)
        self.assertFails("src/f.c", 1)

    def test_unmarked_common_subfolder_fails(self):
        self.write("src/common/webhost/g.h", UNMARKED)
        self.assertFails("src/common/webhost/g.h", 1)

    def test_upper_case_extension_fails(self):
        self.write("src/plugins/x/NEWSITE.CPP", UNMARKED)
        self.assertFails("src/plugins/x/NEWSITE.CPP", 1)

    def test_unmarked_reglib_header_fails(self):
        self.write("src/reglib/src/h.h", UNMARKED)
        self.assertFails("src/reglib/src/h.h", 1)

    def test_vendored_common_dep_not_scanned(self):
        self.write("src/common/dep/lib/r.h", UNMARKED)
        code, out = self.run_check()
        self.assertEqual(code, 0, out)

    @unittest.skipIf(os.environ.get("NEG_CHECK"), "the rule of the new check")
    def test_missing_scan_folder_fails(self):
        shutil.rmtree(os.path.join(self.root, "src", "plugins"))
        code, out = self.run_check()
        self.assertEqual(code, 1, out)
        self.assertIn("missing", out)

    def test_other_extensions_not_scanned(self):
        self.write("src/plugins/x/tool.cs", UNMARKED)
        self.write("src/plugins/x/web/a.mjs", UNMARKED)
        code, out = self.run_check()
        self.assertEqual(code, 0, out)

    def test_line_number_after_form_feed(self):
        self.write("src/plugins/x/a.cpp", "int a;\f\nint b;\n" + UNMARKED)
        self.assertFails("src/plugins/x/a.cpp", 3)

    def test_help_exits_0(self):
        p = subprocess.run([sys.executable, CHECK, "--help"], capture_output=True, text=True)
        self.assertEqual(p.returncode, 0)
        self.assertIn("portable:", p.stdout)

    @unittest.skipIf(os.environ.get("NEG_CHECK"), "usage of the new command line")
    def test_bad_usage_exits_2(self):
        for args in (["--root"], ["--root", os.path.join(self.root, "missing")], ["--bogus"]):
            p = subprocess.run([sys.executable, CHECK] + args, capture_output=True, text=True)
            self.assertEqual(p.returncode, 2, args)


if __name__ == "__main__":
    unittest.main()
