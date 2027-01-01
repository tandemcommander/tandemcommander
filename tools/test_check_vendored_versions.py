"""Tests of tools/check_vendored_versions.py (feature 532): every place that names a version is
changed once in a temporary copy, and the check must report exactly that place.

    python -m unittest tools/test_check_vendored_versions.py -v
"""

import os
import re
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import check_vendored_versions as cvv  # noqa: E402


class Tests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.files = {}
        for (src, _), places in cvv.LIBS.values():
            for rel in [src] + [p[0] for p in places]:
                self.put(rel, cvv.read(ROOT, rel))

    def put(self, rel, text):
        self.files[rel] = text
        path = os.path.join(self.tmp.name, *rel.split('/'))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', encoding='utf-8', errors='surrogateescape') as f:
            f.write(text)

    def break_place(self, rel, pat, new):
        text = self.files[rel]
        m = re.search(pat, text)
        self.put(rel, text[:m.start(1)] + (new if m.re.groups == 1 else '9') + text[m.end(1):])
        found = cvv.check(self.tmp.name)
        self.put(rel, text)
        return found

    def test_tree_passes(self):
        self.assertEqual(cvv.check(ROOT), [])
        self.assertEqual(cvv.check(self.tmp.name), [])

    def test_every_place_is_compared(self):
        for lib, (_, places) in cvv.LIBS.items():
            for rel, pat, _ in places:
                new = '9,9,9' if 'FILEVERSION' in pat else '999' if '-src' in pat else '9.9.9'
                with self.subTest(lib=lib, rel=rel, pat=pat):
                    found = self.break_place(rel, pat, new)
                    self.assertEqual(len(found), 1, found)
                    self.assertIn(rel, found[0])

    def test_source_change_is_reported_everywhere(self):
        for lib, ((src, pat), places) in cvv.LIBS.items():
            with self.subTest(lib=lib):
                self.assertEqual(len(self.break_place(src, pat, '9.9.9')), len(places))

    def test_development_version_is_refused(self):
        (src, pat), _ = cvv.LIBS['SQLite']
        found = self.break_place(src, pat, '3.55.0_DEV')
        self.assertIn('not a released version', found[0])

    def test_removed_version_is_reported(self):
        self.put(cvv.THIRD, self.files[cvv.THIRD].replace('SQLite, version 3.', 'SQLite 3.'))
        self.assertEqual(len(cvv.check(self.tmp.name)), 1)


if __name__ == '__main__':
    unittest.main()
