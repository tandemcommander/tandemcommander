#!/usr/bin/env python3
"""Tests of tools/sbom/sbom.py (feature 560). Usage: python tools/sbom/test_sbom.py

fixtures/ holds answers of NVD (zlib) and OSV (lodash, a package we do not ship) of 2026-12-28, shortened."""
import copy
import http.client
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import sbom as s  # noqa: E402

ZLIB = {"id": "zlib", "name": "zlib", "version": "1.2.11", "cpe": "zlib:zlib"}
PACK = {"id": "p", "name": "p", "version": "1", "cpe": None, "packages": ["lodash@4.17.10", "ok@1.0.0"]}


class Versions(unittest.TestCase):
    def test_order(self):
        order = ["0.9", "1.0-rc1", "1.0", "1.0.1", "1.0.1a", "1.0.1c", "1.0.2", "1.9", "1.10", "26.06"]
        for i, a in enumerate(order):
            for j, b in enumerate(order):
                self.assertEqual(s.version_key(a) < s.version_key(b), i < j, (a, b))
        self.assertEqual(s.version_key("1.0"), s.version_key("1.0.0"))
        self.assertEqual(s.version_key("0.5.3-81-gc4be862"), s.version_key("0.5.3"))

    def applies(self, version, criteria="cpe:2.3:a:zlib:zlib:*:*:*:*:*:*:*:*", vulnerable=True, **limits):
        return s.match_applies(dict(limits, criteria=criteria, vulnerable=vulnerable), "zlib:zlib", version)

    def test_ranges(self):
        self.assertTrue(self.applies("1.2.11", versionEndExcluding="1.2.12"))
        self.assertFalse(self.applies("1.2.12", versionEndExcluding="1.2.12"))
        self.assertTrue(self.applies("1.2.12", versionEndIncluding="1.2.12"))
        self.assertFalse(self.applies("1.2.13", versionEndIncluding="1.2.12"))
        self.assertTrue(self.applies("1.2", versionStartIncluding="1.2", versionEndExcluding="1.3"))
        self.assertFalse(self.applies("1.2", versionStartExcluding="1.2", versionEndExcluding="1.3"))
        self.assertFalse(self.applies("1.1", versionStartIncluding="1.2"))
        self.assertTrue(self.applies("1.4"))  # no version named: somebody has to look
        self.assertTrue(self.applies("1.4", "cpe:2.3:a:zlib:zlib:-:*:*:*:*:*:*:*"))
        self.assertTrue(self.applies("1.2.0", "cpe:2.3:a:zlib:zlib:1.2:*:*:*:*:*:*:*"))
        self.assertFalse(self.applies("1.4", "cpe:2.3:a:zlib:zlib:1.2:*:*:*:*:*:*:*"))
        self.assertFalse(self.applies("1.2", "cpe:2.3:a:zlib:zlib:1.2:rc1:*:*:*:*:*:*"))
        self.assertFalse(self.applies("1.4", vulnerable=False))
        self.assertFalse(self.applies("1.4", "cpe:2.3:a:other:zlib:*:*:*:*:*:*:*:*"))
        self.assertFalse(self.applies("1.4", "cpe:2.3:o:zlib:zlib:*:*:*:*:*:*:*:*"))


class Cve(unittest.TestCase):
    def ask(self, *parts, net=None):
        return s.cve(list(parts), net or s.Stored(HERE / "fixtures"))

    def test_old_zlib(self):
        lines, bad, failures = self.ask(ZLIB)
        self.assertEqual((bad, failures), (2, []))
        self.assertIn("CVE-2022-37434", "\n".join(x for x in lines if "NOT ASSESSED" in x))
        self.assertEqual(self.ask(dict(ZLIB, version="1.4")), ([], 0, []))

    def test_assessed(self):
        known = [{"id": "CVE-2022-37434", "verdict": "fixed-here", "reason": "r", "date": "2026-12-28"}]
        self.assertEqual(self.ask(dict(ZLIB, assessments=known))[1], 1)
        by_alias = [{"id": "CVE-2019-10744", "verdict": "not-affected", "reason": "r", "date": "2026-12-28"}]
        self.assertEqual(self.ask(PACK)[1], 1)
        self.assertEqual(self.ask(dict(PACK, assessments=by_alias))[1], 0)

    def test_versions(self):
        k = s.version_key
        self.assertTrue(k("1.0-dev") < k("1.0-beta2") < k("1.0-rc1") < k("1.0-rc2") < k("1.0") == k("1.0.0") < k("1.0.1b") < k("1.0.1c") < k("1.10"))

    def test_nothing_is_hidden(self):
        def answer(**limits):
            m = dict({"vulnerable": True, "criteria": "cpe:2.3:a:v:p:*:*:*:*:*:*:*:*"}, **limits)
            return {"totalResults": 1, "vulnerabilities": [{"cve": {"id": "X", "metrics": {}, "configurations": [{"nodes": [{"cpeMatch": [m]}]}]}}]}
        self.assertEqual(s.nvd_findings(answer(), "v:p", "1")[0][:2], ("X", True))  # no score yet
        dated = answer(versionEndIncluding="2023-12-29")
        for version in ("7742da2", None):  # a commit or no version: every entry
            self.assertEqual(len(s.nvd_findings(dated, "v:p", version)), 1)
        self.assertEqual(s.nvd_findings(dated, "v:p", "2024-01-01"), [])
        for wrong in ({"vulnerabilities": []}, {"totalResults": 0, "vulnerabilities": []}):  # not complete; a wrong name
            with self.assertRaises(s.NoAnswer):
                s.nvd_findings(wrong, "v:p", "1")
        two = self.ask(dict(ZLIB, cpe=["zlib:zlib", "no:answer"]))
        self.assertEqual((two[1], len(two[2])), (self.ask(ZLIB)[1], 1))

    def test_not_shipped(self):
        self.assertEqual(self.ask(dict(ZLIB, shipped=False)), ([], 0, []))

    def test_no_answer_is_a_failure(self):
        class Bad(s.Stored):
            answers = {"nvd": {}, "osv": {}}

            def nvd(self, cpe):
                return self.answers["nvd"]

            def osv(self, queries):
                return self.answers["osv"]
        for nvd in ({}, {"vulnerabilities": [], "totalResults": 5}, {"vulnerabilities": [{}]}, {"vulnerabilities": None}, []):
            net = Bad("")
            net.answers = {"nvd": nvd, "osv": {}}
            self.assertEqual(len(self.ask(ZLIB, net=net)[2]), 1, nvd)
        for osv in ({}, {"results": []}, {"results": [{}, {"next_page_token": "x"}]}, {"results": [{}, {"vulns": [{"id": "none"}]}]}):
            net = Bad(HERE / "fixtures")
            net.answers = {"nvd": {}, "osv": osv}
            self.assertEqual(len(self.ask(PACK, net=net)[2]), 1, osv)
        self.assertEqual(len(self.ask(dict(ZLIB, cpe="no:answer"))[2]), 1)

    def test_net_gives_up(self):
        slept = []
        with mock.patch("urllib.request.urlopen", side_effect=OSError("no network")):
            lines, bad, failures = self.ask(ZLIB, PACK, net=s.Net(sleep=slept.append))
        self.assertEqual((lines, bad, len(failures)), ([], 0, 2))
        self.assertEqual(slept, [10, 20, 10, 20])
        cut = mock.MagicMock()
        cut.__enter__.return_value.read.side_effect = http.client.IncompleteRead(b"{")
        with mock.patch("urllib.request.urlopen", return_value=cut):
            self.assertEqual(len(self.ask(ZLIB, net=s.Net(sleep=slept.append))[2]), 1)

    def test_unknown_severity_is_critical(self):
        self.assertTrue(s.osv_finding({"id": "X"})[1])

    def test_exit_codes(self):
        with tempfile.TemporaryDirectory() as d, mock.patch("builtins.print"):
            root = Path(d)
            (root / "tools/sbom").mkdir(parents=True)

            def run(*parts, answers=HERE / "fixtures"):
                (root / s.LIST).write_text(json.dumps({"components": list(parts)}))
                return s.main(["cve", "--root", d, "--answers", str(answers)])
            fine = dict(ZLIB, version="1.4")
            self.assertEqual(run(fine), 0)
            self.assertEqual(run(PACK), 1)
            self.assertEqual(run(ZLIB), 1)
            self.assertEqual(run(fine, answers=root), 3)
            self.assertEqual(run(ZLIB, dict(fine, cpe="no:answer")), 1)  # a finding is told first


class List(unittest.TestCase):
    """the list of the tree, and what check says when it is changed"""
    @classmethod
    def setUpClass(cls):
        cls.data = s.load(s.ROOT)

    def findings(self, change):
        data = copy.deepcopy(self.data)
        change(data, {c["id"]: c for c in data["components"]})
        with mock.patch.object(s, "load", return_value=data):
            return s.check(s.ROOT)

    def test_in_order(self):
        self.assertEqual(self.findings(lambda d, c: None), [])

    def test_changes_are_found(self):
        def drop(ident):
            return lambda d, c: d["components"].remove(c[ident])
        for name, change in {
                "a version": lambda d, c: c["zlib"].update(version="1.3"),
                "a package": lambda d, c: c["codeview-bundle"]["packages"].pop(),
                "a dropped library": drop("fmt"), "a dropped licence": drop("sprite-sheet-packer"), "a dropped notice": drop("wtl"),
                "an id twice": lambda d, c: d["components"].append(copy.deepcopy(c["wil"])),
                "a missing path": lambda d, c: c["zlib"].update(paths=["src/none"]),
                "no reason for no version": lambda d, c: c["info-zip"].pop("version_note"),
                "no reason for no cpe": lambda d, c: c["pnglite"].pop("cpe_note"),
                "no binary": lambda d, c: c["zlib"].update(binaries=[]),
                "an empty assessment": lambda d, c: c["info-zip"]["assessments"][0].update(reason=""),
                "an unknown field": lambda d, c: c["zlib"].update(licence_text="x"),
                "a version the notices do not name": lambda d, c: c["md4c"].update(version="0.6"),
                "a purl nobody can ask for": lambda d, c: c["webview2-sdk"].update(purl="pkg:github/x/y@1"),
                "a wrong name in the list of cpe": lambda d, c: c["info-zip"]["cpe"].append("unzip"),
                "http": lambda d, c: c["zlib"].update(url="http://zlib.net")}.items():
            self.assertTrue(self.findings(change), name)

    def test_tree(self):
        with tempfile.TemporaryDirectory() as d:
            self.assertGreater(len(s.check(s.ROOT, Path(d))), 20)

    def test_bom(self):
        data = s.generate(s.ROOT, "1.2.3")
        self.assertEqual(data, s.generate(s.ROOT, "1.2.3"))
        self.assertNotEqual(json.loads(data)["serialNumber"], json.loads(s.generate(s.ROOT, "1.2.4"))["serialNumber"])
        bom = json.loads(data)
        self.assertEqual(bom["metadata"]["component"]["version"], "1.2.3")
        self.assertEqual({c["bom-ref"] for c in bom["components"]}, {c["id"] for c in self.data["components"]})
        refs = [c["bom-ref"] for c in bom["components"]] + [x["bom-ref"] for c in bom["components"] for x in c.get("components", [])]
        self.assertEqual(len(refs), len(set(refs)))
        excluded = {c["bom-ref"] for c in bom["components"] if c["scope"] == "excluded"}
        self.assertTrue({"fmt", "openssl-headers"} <= excluded)
        self.assertFalse(excluded & set(bom["dependencies"][0]["dependsOn"]))

    def test_own_licence(self):
        for version, licence in (("0.7.0", "GPL-2.0-or-later"), ("0.8.0", "GPL-2.0-or-later"), ("0.8.1", "GPL-3.0-or-later"), ("0.10.0", "GPL-3.0-or-later")):
            bom = json.loads(s.generate(s.ROOT, version))
            self.assertEqual(bom["metadata"]["component"]["licenses"], [{"license": {"id": licence}}], version)

    def test_generate_verify(self):
        with tempfile.TemporaryDirectory() as d, mock.patch("builtins.print"):
            f = str(Path(d) / "x.json")
            self.assertEqual(s.main(["generate", "--version", "1.2.3", "--out", f]), 0)
            self.assertEqual(s.main(["verify", "--version", "1.2.3", f]), 0)
            self.assertEqual(s.main(["verify", "--version", "1.2.4", f]), 1)
            self.assertEqual(s.main(["verify", "--version", "1.2.3", f + "2"]), 1)
            self.assertEqual(s.main(["generate", "--version", "1.2", "--out", f]), 2)


if __name__ == "__main__":
    unittest.main()
