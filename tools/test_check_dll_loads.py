#!/usr/bin/env python3
"""Tests of tools/check_dll_loads.py (feature 560). Usage: python tools/test_check_dll_loads.py"""
import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_dll_loads as c  # noqa: E402

GOOD = [
    'h = LoadLibraryExW(L"a.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);',
    'h = HANDLES(LoadLibraryExW(L"a.dll", NULL,\n    LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_SEARCH_SYSTEM32));',
    "h = LoadLibraryExW(w, NULL, SAL_DLL_LOAD_OWN);",
    "// dll load: read as data by its path\nh = LoadLibraryW(w);",
    "h = LoadLibraryW(w); // dll load: read as data by its path",
    "// dll load: read as data by its path\n// plain path: another mark in between\nh = LoadLibraryW(w);",
    '// LoadLibrary("a.dll")\ns = "LoadLibraryW(x)"; /* LoadLibrary(x) */',
    "HINSTANCE LoadLibraryW(LPCWSTR name);",
    "HINSTANCE\nC__Handles::LoadLibrary(LPCTSTR name)\n{\n}",
    "h = Handles.LoadLibraryW(w);",
    "h = SalLoadLibrary(path);",
    'SetDllDirectoryW(L"");',
    "SetDefaultDllDirectories(SAL_DLL_DEFAULT_DIRS);",
    "h = LoadLibraryU8(name);",
    'h = x ? LoadLibraryExW(p, NULL, SAL_DLL_LOAD_OWN) : LoadLibraryExW(L"a.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);',
]
BAD = [
    'h = LoadLibraryW(L"a.dll");',
    'h = LoadLibrary("a.dll");',
    'h = ::LoadLibraryA("a.dll");',
    'h = HANDLES(LoadLibraryExW(L"a.dll", NULL, LOAD_LIBRARY_AS_DATAFILE));',
    'h = LoadLibraryExW(L"a.dll", NULL, 0); // LOAD_LIBRARY_SEARCH_SYSTEM32',
    "h = LoadLibraryExW(w, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);",
    "// dll load: short\nh = LoadLibraryW(w);",
    "// dll load: a reason that guards nothing\nh = 5;",
    "// dll load: read as data by its path\nx();\nh = LoadLibraryW(w);",
    "// dll load: read as data by its path\nh = LoadLibraryW(w);\nh2 = LoadLibraryW(w);",
    "h = LoadPackagedLibrary(w, 0);",
    "h = LoadLibraryExW(w, NULL, ok ? LOAD_LIBRARY_SEARCH_SYSTEM32 : 0);",
    "h = LoadLibraryExW(w, NULL, LOAD_WITH_ALTERED_SEARCH_PATH | LOAD_LIBRARY_SEARCH_SYSTEM32);",
    'h = LoadLibraryExW(L"a.dll", NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR);',
    "h = LoadLibraryExU8(name, 0);",
    "SetDllDirectoryW(folder);",
    "SetDllDirectoryW(NULL);",
    'SetDllDirectoryW(L"C:\\\\x");',
    'SetDllDirectoryA("plugins");',
    "SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);",
    'h = LoadLibraryExW(L"a.dll", NULL, LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);',
    "h = LoadLibraryExW(w, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);",
]
PLAIN = "<assembly>\n<description>x</description>\n</assembly>"
RELEASE = '<assembly>\n<description>x</description>\n<!-- why -->\n<file name="a.dll"/>\n<file name="B.dll"/>\n</assembly>'
COPY = 'set "RUNTIME_FILES=a.dll b.dll"\n'


class Test(unittest.TestCase):
    def test_calls(self):
        for t in GOOD:
            found, bad = c.scan(t)
            self.assertEqual(([x for x in found if x[2] is None], bad), ([], []), t)
        for t in BAD:
            found, bad = c.scan(t)
            self.assertTrue([x for x in found if x[2] is None] or bad, t)

    def tree(self, plain=PLAIN, release=RELEASE, copy=COPY, code="", cfg="x=off\n"):
        d = tempfile.TemporaryDirectory()
        self.addCleanup(d.cleanup)
        root = Path(d.name)
        for name, text in {"src/manifest.xml": plain, "src/manifest_release.xml": release, "src/a.cpp": code, "plugins.cfg": cfg,
                           "src/vcxproj/copy_vc_runtime.cmd": copy, "src/plugins/x/x.cpp": "LoadLibraryW(a);",
                           "src/common/dep/z.c": "LoadLibraryW(a);"}.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text(text, encoding="utf-8")
        with contextlib.redirect_stdout(io.StringIO()):
            return c.check(root)[0]

    def test_tree(self):
        self.assertEqual(self.tree(), 0)
        self.assertEqual(self.tree(code="LoadLibraryW(a);"), 1)
        self.assertEqual(self.tree(cfg="x=on\n"), 1)  # a plug-in that is on is checked
        self.assertEqual(self.tree(cfg="x=on # was = off\n"), 1)
        self.assertEqual(self.tree(plain=RELEASE), 1)  # Debug has no runtime beside the program
        self.assertEqual(self.tree(copy=COPY.replace("a.dll", "a.dll c.dll")), 1)  # shipped, not named
        self.assertEqual(self.tree(release=RELEASE.replace('<file name="a.dll"/>', '<!-- <file name="a.dll"/> -->')), 1)
        self.assertEqual(self.tree(plain=PLAIN.replace("x<", "y<")), 1)
        self.assertEqual(self.tree(copy="nothing"), 2)


if __name__ == "__main__":
    unittest.main()
