#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Pavel Stupka
# SPDX-License-Identifier: GPL-2.0-or-later
"""Tests of tools/check_dark_titles.py (feature 552): python tools/test_check_dark_titles.py"""
import os
import re
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_cp_calls as cp  # noqa: E402
import check_dark_titles as c  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

BAD = [
    "void f()\n{\n    CreateEx(0, C, t, WS_BORDER | WS_OVERLAPPED, 0, 0, 1, 1, p, NULL, h, this);\n}",
    "void f()\n{\n    HWND w = CreateWindowExW(0, C, t, WS_POPUP | WS_CAPTION, 0, 0, 1, 1, p, NULL, h, NULL);\n}",
    "void f()\n{\n    HWND w = ::CreateWindowW(C, t, WS_OVERLAPPEDWINDOW, 0, 0, 1, 1, p, NULL, h, NULL);\n}",
    "void f(DWORD s)\n{\n    CreateEx(0, C, t, s, 0, 0, 1, 1, p, NULL, h, this);\n}",
    "void f()\n{\n    HWND w = SalCreateWindowExU8(0, C, t, WS_OVERLAPPEDWINDOW, 0, 0, 1, 1, p, NULL, h, NULL);\n}",
    "void f()\n{\n    w->Create(C, t, WS_OVERLAPPEDWINDOW, 0, 0, 1, 1, p, NULL, h, w);\n}",
    "void f()\n{\n    if (w.CreateW(C, t, WS_OVERLAPPED, 0, 0, 1, 1, p, NULL, h, &w) == NULL)\n        return;\n}",
    # two windows, one call; the call before the window
    "void f()\n{\n    CreateEx(0, C, t, WS_OVERLAPPED, 0, 0, 1, 1, p, NULL, h, a);\n"
    "    CreateEx(0, C, t, WS_OVERLAPPED, 0, 0, 1, 1, p, NULL, h, b);\n    ThemeApplyToTopLevel(b);\n}",
    "void f()\n{\n    ThemeApplyToTopLevel(a);\n    CreateEx(0, C, t, WS_OVERLAPPED, 0, 0, 1, 1, p, NULL, h, b);\n}",
    # themed in another function
    "void g()\n{\n    ThemeApplyToTopLevel(w);\n}\n\nvoid f()\n{\n    CreateEx(0, C, t, WS_OVERLAPPED, 0, 0, 1, 1, p, NULL, h, this);\n}",
    # a comment is not a call
    "void f()\n{\n    CreateEx(0, C, t, WS_OVERLAPPED, 0, 0, 1, 1, p, NULL, h, this);\n    // ThemeApplyToTopLevel(w);\n}",
    "INT_PTR CALLBACK P(HWND h, UINT m, WPARAM w, LPARAM l)\n{\n    return FALSE;\n}\n\nvoid f()\n{\n"
    "    return SalDialogBoxParamU8(i, r, p, P, 0);\n}",
    "void f()\n{\n    DialogBoxParamW(i, r, p, Elsewhere, 0);\n}",
    # marks
    "void f()\n{\n    // title theme: hidden\n    CreateEx(0, C, t, WS_OVERLAPPED, 0, 0, 1, 1, p, NULL, h, this);\n}",
    "void f()\n{\n    // title theme: nothing is guarded here\n    int a = 5;\n}",
]
GOOD = [
    "void f()\n{\n    w = SalCreateWindowExU8(0, TOOLTIPS_CLASS, NULL, TTS_ALWAYSTIP, 0, 0, 1, 1, p, NULL, h, NULL);\n}",
    "void f()\n{\n    if (images.Create(16, 16, ILC_MASK, 1, 0) && dlg->Create() != NULL)\n        return;\n}",
    "void f()\n{\n    w->Create(C, t, WS_CHILD, 0, 0, 1, 1, p, NULL, h, w);\n}",
    "void f()\n{\n    CreateEx(0, C, t, WS_OVERLAPPED, 0, 0, 1, 1, p, NULL, h, this);\n    ThemeApplyToTopLevel(HWindow);\n}",
    "void f()\n{\n    CreateEx(0, C, t, WS_OVERLAPPED, 0, 0, 1, 1, p, NULL, h, this);\n"
    "    SalamanderGeneral->ThemeApplyToTopLevel(HWindow);\n}",
    "void f()\n{\n    CreateWindowExW(0, C, t, WS_CHILD | WS_VISIBLE, 0, 0, 1, 1, p, NULL, h, NULL);\n}",
    "void f()\n{\n    CreateWindowExW(0, C, t, WS_BORDER | WS_POPUP, 0, 0, 1, 1, p, NULL, h, NULL);\n}",
    "void f()\n{\n    CreateWindowW(C, t, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, h, NULL);\n}",
    "void f()\n{\n    // title theme: a hidden window, never shown\n    CreateWindowW(C, t, 0, 0, 0, 0, 0, NULL, NULL, h, NULL);\n}",
    "INT_PTR CALLBACK P(HWND h, UINT m, WPARAM w, LPARAM l)\n{\n    if (m == WM_INITDIALOG)\n        G->ThemeApplyToDialog(h);\n"
    "    return FALSE;\n}\n\nvoid f()\n{\n    return SalDialogBoxParamU8(i, r, p, P, 0);\n}",
    "BOOL T(HWND h)\n{\n    G->ThemeApplyToDialog(h);\n}\n\nINT_PTR CALLBACK P(HWND h, UINT m, WPARAM w, LPARAM l)\n{\n"
    "    if (T(h))\n        return 1;\n}\n\nvoid f()\n{\n    return DialogBoxW(i, r, p, P);\n}",
    "INT_PTR CALLBACK P(HWND h, UINT m, WPARAM w, LPARAM l)\n{\n    if (ZIPThemeDlgMsg(h, m, w, l, &r))\n        return r;\n}\n\n"
    "void f()\n{\n    return SalDialogBoxParamU8(i, r, p, P, 0);\n}",
    "HWND CWindow::CreateEx(DWORD e, LPCTSTR c, LPCTSTR n, DWORD s, int x)\n{\n}",
    "HWND CreateWindowEx(DWORD e, LPCTSTR c, LPCTSTR n, DWORD s, int x);",
]


def findings(text):
    found, problems, _ = c.scan(text)
    return [f for f in found if f[2] is None and f[3] is None] + problems


class Test(unittest.TestCase):
    def test_bad(self):
        for t in BAD:
            self.assertTrue(findings(t), t)

    def test_good(self):
        for t in GOOD:
            self.assertEqual(findings(t), [], t)

    def test_negative_control(self):
        """the sources of the tree without their call: the defect of the feature is found again"""
        for rel in ("src/dialogs3.cpp", "src/salamdr1.cpp", "src/viewer2.cpp", "src/plugins/pictview/wiawrap.cpp",
                    "src/plugins/codeview/viewer.cpp", "src/plugins/diskmap/DiskMap/GUI.MainWindow.h",
                    "src/plugins/diskmap/DiskMap/GUI.LogWindow.h"):
            text = cp.read_text(os.path.join(ROOT, rel))
            self.assertEqual(findings(text), [], rel)
            old = re.sub(r"[^\n]*title theme:[^\n]*", "", c.THEME_RE.sub("Nothing(", text))
            self.assertNotEqual(old, text, rel)
            self.assertTrue(findings(old), rel)

    def test_scope(self):
        files = c.sources(ROOT)
        for rel in ("src/dialogs3.cpp", "src/common/sheets.cpp", "src/plugins/pictview/wiawrap.cpp"):
            self.assertIn(rel, files)
        self.assertFalse([f for f in files if f.startswith("src/plugins/automation/")])  # not shipped


if __name__ == "__main__":
    unittest.main()
