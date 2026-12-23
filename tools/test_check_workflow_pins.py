"""Tests of tools/check_workflow_pins.py (feature 535).

    python -m unittest tools/test_check_workflow_pins.py -v
"""

import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import check_workflow_pins as cwp  # noqa: E402

SHA = "3d3c42e5aac5ba805825da76410c181273ba90b1"


def findings(text):
    return cwp.check_text("w.yml", text)[0]


class Tests(unittest.TestCase):
    def test_tree_passes(self):
        found, count = cwp.check(cwp.ROOT)
        self.assertEqual(found, [])
        self.assertGreater(count, 0)

    def test_every_pin_of_the_tree_is_needed(self):
        folder = os.path.join(cwp.ROOT, ".github", "workflows")
        for name in os.listdir(folder):
            with open(os.path.join(folder, name), encoding="utf-8") as f:
                text = f.read()
            for line in text.splitlines():
                m = cwp.USES.match(line)
                if m:
                    ref = m.group("ref")
                    self.assertTrue(findings(text.replace(ref, ref.split("@")[0] + "@v7")), name + line)

    def test_accepted(self):
        for ref in ("a/b@%s # v1" % SHA, '"a/b/c@%s" # v1.2.3' % SHA, "./.github/actions/x",
                    "docker://img@sha256:%s # 3" % ("0" * 64)):
            self.assertEqual(findings("      - uses: %s\n" % ref), [], ref)
        self.assertEqual(findings("# uses: a/b@v1\n  run: echo reuses: x\n"), [])

    def test_refused(self):
        for ref in ("a/b@v1", "a/b@master", "a/b", "a/b@%s" % SHA, "a/b@%s # v1" % SHA[:12], "docker://img:3 # 3"):
            self.assertEqual(len(findings("      - uses: %s\n" % ref)), 1, ref)
        for text in ("- {? uses\n  : a/b@v1}\n", "- ? uses\n  : a/b@v1\n", '- "\\x75ses": a/b@v1\n', "- name: &k uses\n  *k : a/b@v1\n",
                     '- {"\\x75ses": a/b@v1}\n', "- uses: ./tools/act\n", "- uses: ./.github/actions/../../tools/act\n"):
            self.assertEqual(len(findings(text)), 1, text)
        for text in ("- {name: x, uses: a/b@v1}\n", "- uses:\n    a/b@v1\n", '- "uses": a/b@v1\n', "- uses : a/b@v1\n"):
            self.assertEqual(len(findings(text)), 1, text)

    def test_checkout_credentials(self):
        step = "    steps:\n      - name: C\n        uses: actions/checkout@%s # v7\n" % SHA
        other = "      - name: D\n        with:\n          persist-credentials: false\n"
        self.assertEqual(len(findings(step)), 1)
        self.assertEqual(len(findings(step + other)), 1)
        self.assertEqual(len(findings(step + "        with:\n          persist-credentials: true\n")), 1)
        self.assertEqual(len(findings(step + "        env:\n          persist-credentials: false\n")), 1)
        self.assertEqual(len(findings(step + "        with:\n          path: s\n        env:\n          persist-credentials: false\n")), 1)
        self.assertEqual(len(findings(step + "        with:\n          path: |\n            persist-credentials: false\n")), 1)
        self.assertEqual(findings(step + "        with:\n          path: s\n\n          persist-credentials: false\n"), [])
        short = "      - uses: actions/checkout@%s # v7\n        with:\n          persist-credentials: false\n" % SHA
        self.assertEqual(findings(short), [])

    def test_no_workflow_is_a_finding(self):
        with tempfile.TemporaryDirectory() as tmp:
            self.assertEqual(len(cwp.check(tmp)[0]), 1)


if __name__ == "__main__":
    unittest.main()
