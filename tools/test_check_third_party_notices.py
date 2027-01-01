r"""Tests of tools/check_third_party_notices.py and of the block parser of
tools/codeview/build_notices.py (feature 456).

The tests copy the files the check reads into a temporary tree, break one thing in the copy and run
the check on it with --root. Run from the repository root:

    python -m unittest tools/test_check_third_party_notices.py -v

Negative controls: every test except test_tree_passes and test_copy_passes breaks one rule of the
check and must see the check fail with the rule's message.
"""

import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_vendored_notices

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
CHECK = os.path.join(HERE, "check_third_party_notices.py")
sys.path.insert(0, os.path.join(HERE, "codeview"))
sys.path.insert(0, HERE)
import build_notices  # noqa: E402

FILES = [
    "doc/third_party.txt",
    "LICENSE",
    "tools/portable/make_portable_zip.py",
    "src/plugins/codeview/web/licence-manifest.json",
    "src/plugins/codeview/web/shiki/engine.js",
    "src/plugins/7zip/7za/DOC/copying.txt",
    "src/plugins/7zip/7za/DOC/License.txt",
    "src/res/iconsets/fluent/LICENSE-fluent.txt",
]
TREES = ["doc/license", "src/common/dep/libssh"]
# of OpenSSL one file is enough, listed alone: the whole library is read by test_tree_passes
OPENSSL = "src/common/dep/openssl/"
OPENSSL_FILE = "crypto/x509/v3_pci.c"


def run(root=None, *args):
    cmd = [sys.executable, CHECK] + (["--root", root] if root else []) + list(args)
    p = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8")
    return p.returncode, p.stdout + p.stderr


class CheckTest(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.mkdtemp(prefix="tc456_")
        for rel in FILES:
            dst = os.path.join(self.root, *rel.split("/"))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copyfile(os.path.join(ROOT, *rel.split("/")), dst)
        for rel in TREES:
            shutil.copytree(os.path.join(ROOT, *rel.split("/")), os.path.join(self.root, *rel.split("/")))
        os.makedirs(self.path(OPENSSL + "vcxproj"))
        os.makedirs(os.path.dirname(self.path(OPENSSL + OPENSSL_FILE)))
        shutil.copyfile(os.path.join(ROOT, *(OPENSSL + OPENSSL_FILE).split("/")), self.path(OPENSSL + OPENSSL_FILE))
        with open(self.path(OPENSSL + "vcxproj/openssl_files.props"), "w") as f:
            f.write('<ClCompile Include="$(MSBuildThisFileDirectory)..\\%s">\n' % OPENSSL_FILE.replace("/", "\\"))
        with open(self.path("doc/license/openssl_file_notices.txt"), "w", encoding="utf-8", newline="\n") as f:
            f.write(build_vendored_notices.render_openssl(self.root))
        # the language modules the plugin carries: only their names matter to the check
        langs = os.path.join(ROOT, "src", "plugins", "codeview", "web", "shiki", "langs")
        self.langs = os.path.join(self.root, "src", "plugins", "codeview", "web", "shiki", "langs")
        os.makedirs(self.langs)
        for f in os.listdir(langs):
            open(os.path.join(self.langs, f), "w").close()

    def tearDown(self):
        shutil.rmtree(self.root, ignore_errors=True)

    def path(self, rel):
        return os.path.join(self.root, *rel.split("/"))

    def edit(self, rel, old, new, count=1):
        p = self.path(rel)
        with open(p, encoding="utf-8-sig") as f:
            text = f.read()
        self.assertTrue(old in text, f"fixture text not found in {rel}: {old!r}")
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(text.replace(old, new, count))

    def assertFails(self, needle):
        code, out = run(self.root)
        self.assertEqual(code, 1, out)
        self.assertIn(needle, out)

    def test_tree_passes(self):
        code, out = run()
        self.assertEqual(code, 0, out)
        self.assertIn("third-party notices: OK (249 Code Viewer assets", out)

    def test_copy_passes(self):
        code, out = run(self.root)
        self.assertEqual(code, 0, out)

    def test_help_and_usage(self):
        code, out = run(None, "--help")
        self.assertEqual(code, 0)
        self.assertIn("Feature 456", out)
        code, _ = run(None, "--bogus")
        self.assertEqual(code, 2)

    def test_missing_asset_block(self):
        self.edit("doc/license/codeview_third_party.txt", "Files:   toml.json\n", "Files:   toml-renamed.json\n")
        code, out = run(self.root)
        self.assertEqual(code, 1, out)
        self.assertIn("shipped asset toml.json has no notice block", out)
        self.assertIn("toml-renamed.json is not a shipped asset", out)

    def test_asset_in_a_shared_block_missing(self):
        # a block naming several files: dropping one of them is found
        self.edit("doc/license/codeview_third_party.txt", "Files:   angular-ts.json, ", "Files:   ")
        self.assertFails("shipped asset angular-ts.json has no notice block")

    def test_excluded_asset_listed(self):
        self.edit("doc/license/codeview_third_party.txt", "Files:   toml.json\n", "Files:   toml.json, glsl.json\n")
        self.assertFails("excluded asset glsl.json is listed as shipped")

    def test_asset_listed_twice(self):
        self.edit("doc/license/codeview_third_party.txt", "Files:   yaml.json\n", "Files:   yaml.json, toml.json\n")
        self.assertFails("toml.json is listed in 2 blocks")

    def test_engine_changed(self):
        p = self.path("doc/license/codeview_third_party.txt")
        with open(p, encoding="utf-8") as f:
            text = f.read()
        text = re.sub(r"^Engine-SHA256: [0-9a-f]{64}$", "Engine-SHA256: " + "0" * 64, text, flags=re.M)
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        self.assertFails("but engine.js holds")

    def test_engine_line_missing(self):
        p = self.path("doc/license/codeview_third_party.txt")
        with open(p, encoding="utf-8") as f:
            text = f.read()
        text = re.sub(r"^Engine-SHA256: .*\n", "", text, flags=re.M)
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        self.assertFails('no "Engine-SHA256:" line')

    def test_engine_bundle_changed(self):
        # a package added to the bundle changes engine.js: the notices must be regenerated
        with open(self.path("src/plugins/codeview/web/shiki/engine.js"), "a", encoding="utf-8") as f:
            f.write("\n/* another bundled package */\n")
        self.assertFails("Engine-JS-SHA256: differs from engine.js")

    def test_codeview_notices_missing(self):
        os.remove(self.path("doc/license/codeview_third_party.txt"))
        self.assertFails("codeview_third_party.txt is missing")

    def test_dangling_licence_reference(self):
        os.remove(self.path("doc/license/license_ms-pl.txt"))
        self.assertFails("doc\\license\\license_ms-pl.txt is not a file the packages carry")

    def test_source_tree_licence_reference_wrapped(self):
        # the defect of the item: "see" at the end of one line, a src\ licence file on the next
        self.edit("doc/third_party.txt", "(doc\\license\\md4c_license.txt)",
                  "(see\nsrc\\common\\dep\\md4c\\LICENSE.md)")
        self.assertFails("src\\common\\dep\\md4c\\LICENSE.md - a licence text must be a file the packages carry")

    def test_embedded_module_without_notice(self):
        # review 2 of 456: a module only imported by a shipped grammar (Angular, Vue, ...) still ships
        open(os.path.join(self.langs, "newly-embedded.mjs"), "w").close()
        self.assertFails("shipped asset newly-embedded.json has no notice block")

    def test_embedded_modules_counted(self):
        code, out = run(self.root)
        self.assertEqual(code, 0, out)
        self.assertIn("(249 Code Viewer assets", out)

    def test_licence_stub_is_not_an_asset(self):
        # glsl is a licence stub (an excluded grammar replaced by an empty module): no notice wanted;
        # dropped from "stubs", it would be a shipped module without one
        p = self.path("src/plugins/codeview/web/licence-manifest.json")
        with open(p, encoding="utf-8") as f:
            man = json.load(f)
        self.assertEqual(man["stubs"], ["glsl"])
        man["stubs"] = []
        with open(p, "w", encoding="utf-8") as f:
            json.dump(man, f)
        self.assertFails("shipped asset glsl.json has no notice block")

    def test_reference_wrapped_after_folder_separator(self):
        # review of 456: "doc\license\" at the end of a line, the file name on the next
        self.edit("doc/third_party.txt", "(doc\\license\\md4c_license.txt)",
                  "(doc\\license\\\nmd4c_licence_missing.txt)")
        self.assertFails("doc\\license\\md4c_licence_missing.txt is not a file the packages carry")

    def test_libssh_notices_stale(self):
        # a libssh file with terms of its own gets another notice: the shipped list is stale
        self.edit("src/common/dep/libssh/src/external/bcrypt_pbkdf.c", "2013 Ted Unangst",
                  "2013 a new holder and Ted Unangst")
        self.assertFails("libssh_file_notices.txt differs")

    def test_libssh_holder_stale(self):
        self.edit("src/common/dep/libssh/src/wrapper.c", "Copyright (c)", "Copyright (c) 1999 a new holder (c)")
        self.assertFails("libssh_file_notices.txt differs")

    def test_libssh_notices_missing(self):
        os.remove(self.path("doc/license/libssh_file_notices.txt"))
        code, out = run(self.root)
        self.assertEqual(code, 1, out)
        self.assertIn("libssh_file_notices.txt is missing", out)

    def test_libssh_what_is_listed(self):
        # own terms, among them of a file that is only included; not our own files
        with open(self.path("doc/license/libssh_file_notices.txt"), encoding="utf-8") as f:
            text = f.read()
        for name in ("src/external/blowfish.c", "include/libssh/blf.h", "src/match.c", "special exception"):
            self.assertIn(name, text)
        self.assertNotIn("tc_libssh", text)

    def test_openssl_notices_stale(self):
        self.edit(OPENSSL + OPENSSL_FILE, "Kungliga Tekniska", "Kungliga  Tekniska")
        self.assertFails("openssl_file_notices.txt differs")

    def test_manifest_reference(self):
        self.edit("doc/third_party.txt", "are in\ndoc\\license\\codeview_third_party.txt.",
                  "are in\nsrc\\plugins\\codeview\\web\\licence-manifest.json.")
        self.assertFails("licence-manifest.json - a licence text must be a file the packages carry")

    def test_source_folder_reference_allowed(self):
        # a source folder that is not a licence text (the MPL source location) is fine
        self.edit("doc/third_party.txt", "=== Not part of these packages ===",
                  "See src\\plugins\\codeview\\web\\shiki\\langs\\ for the source.\n\n=== Not part of these packages ===")
        code, out = run(self.root)
        self.assertEqual(code, 0, out)

    def test_dangling_iconset_reference(self):
        os.remove(self.path("src/res/iconsets/fluent/LICENSE-fluent.txt"))
        self.assertFails("iconsets\\fluent\\LICENSE-fluent.txt is not a file the packages carry")


class NoticeParserTest(unittest.TestCase):
    def test_equals_lines_inside_a_licence_do_not_start_blocks(self):
        text = ("preamble\n"
                + "=" * 40 + "\nFiles:   a.json, b.json\nLicense: x\n" + "-" * 40 + "\nText A\n"
                + "=" * 40 + "\nLLVM heading inside the text\n" + "=" * 40 + "\nmore of A\n"
                + "=" * 40 + "\nFiles:   c.json\n" + "-" * 40 + "\nText C\n")
        d = tempfile.mkdtemp(prefix="tc456p_")
        try:
            p = os.path.join(d, "NOTICE")
            with open(p, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
            pre, blocks = build_notices.notice_blocks(p)
        finally:
            shutil.rmtree(d, ignore_errors=True)
        self.assertEqual(pre, "preamble\n")
        self.assertEqual([b[0] for b in blocks], [["a.json", "b.json"], ["c.json"]])
        self.assertIn("LLVM heading inside the text", blocks[0][1])
        self.assertIn("more of A", blocks[0][1])

    def test_engine_hash_of_the_tree(self):
        import check_third_party_notices as chk
        sha = chk.engine_sha256(os.path.join(ROOT, "src", "plugins", "codeview", "web", "shiki", "engine.js"))
        self.assertEqual(sha[:16], "fd885c2d12e5951e")


if __name__ == "__main__":
    unittest.main()
