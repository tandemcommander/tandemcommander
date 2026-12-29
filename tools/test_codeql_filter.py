"""Tests of tools/codeql/filter_sarif.py (feature 568).

    python -m unittest tools/test_codeql_filter.py -v
"""

import contextlib
import io
import json
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "codeql"))
import filter_sarif as fs  # noqa: E402


def finding(uri):
    return {"ruleId": "cpp/x", "message": {"text": "SECRET"},
            "locations": [{"physicalLocation": {"artifactLocation": {"uri": uri}}}]}


def run_main(content):
    """main() over one file; returns (exit code, everything printed, the results written or None)."""
    with tempfile.TemporaryDirectory() as d:
        source, target = os.path.join(d, "in"), os.path.join(d, "out")
        os.mkdir(source)
        if content is not None:
            with open(os.path.join(source, "cpp.sarif"), "w", encoding="utf-8") as f:
                f.write(content)
        text = io.StringIO()
        with contextlib.redirect_stdout(text), contextlib.redirect_stderr(text):
            code = fs.main([source, target])
        written = os.path.join(target, "cpp.sarif")
        if not os.path.exists(written):
            return code, text.getvalue(), None
        with open(written, encoding="utf-8") as f:
            return code, text.getvalue(), json.load(f)


class Tests(unittest.TestCase):
    def test_own_code_stays(self):
        for uri in ("src/worker.cpp", "src/plugins/zip/inflate.cpp", "src/common/deposit.cpp",
                    "src/plugins/7zip/7zip.cpp", "src/plugins/unchm/chmfile.cpp"):
            self.assertTrue(fs.is_own(finding(uri)), uri)

    def test_foreign_code_goes(self):
        for uri in ("src/common/dep/zlib/inflate.c", "SRC/Common/Dep/zlib/inflate.c", "src/plugins/7zip/7za/c/x.c",
                    "src/common/%64ep/x.c", "file:///C:/Program%20Files/x.h", "C:/x.h", "../x.h", "/x.h"):
            self.assertFalse(fs.is_own(finding(uri)), uri)

    def test_a_finding_without_a_place_stays(self):
        self.assertTrue(fs.is_own({"ruleId": "cpp/x"}))
        self.assertTrue(fs.is_own({"locations": [{}]}))

    def test_every_foreign_folder_exists(self):
        for folder in fs.FOREIGN:
            self.assertTrue(os.path.isdir(os.path.join(os.path.dirname(HERE), folder)), folder)

    def test_file_is_filtered_and_only_numbers_are_printed(self):
        sarif = {"version": "2.1.0", "runs": [{"tool": {"driver": {"name": "CodeQL"}}, "results": [
            finding("src/worker.cpp"), finding("src/common/dep/fmt/format.h"), finding("src/zip.cpp")]}]}
        code, text, out = run_main(json.dumps(sarif))
        self.assertEqual(code, 0)
        self.assertEqual([fs.path_of(r) for r in out["runs"][0]["results"]], ["src/worker.cpp", "src/zip.cpp"])
        self.assertEqual(out["runs"][0]["tool"], sarif["runs"][0]["tool"])
        self.assertIn("2 finding(s) in our code, 1 left out", text)
        for secret in ("SECRET", "worker", "cpp/x"):
            self.assertNotIn(secret, text)

    def test_no_result_is_an_error_not_a_clean_one(self):
        for content in (None, "", "{}", '{"runs": []}', '{"runs": [{}]}', "[]"):
            code, _, out = run_main(content)
            self.assertEqual((code, out), (1, None), content)


if __name__ == "__main__":
    unittest.main()
