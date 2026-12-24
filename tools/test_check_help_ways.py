#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Pavel Stupka
# SPDX-License-Identifier: GPL-2.0-or-later
"""Tests of tools/check_help_ways.py (feature 548): python tools/test_check_help_ways.py"""
import os
import re
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_help_ways as c  # noqa: E402

BAD = [  # (file, text): each leads to a manual
    ("lang.rc", '    PUSHBUTTON      "Help",IDHELP,126,192,50,14'),
    ("lang.rc", '    PUSHBUTTON      "Help",IDHELP,126,192,50,14,NOT WS_VISIBLE'),
    ("lang.rc", '    PUSHBUTTON      "&Info",IDHELP,126,192,50,14'),
    ("lang.rc", '    PUSHBUTTON      "H&elp",IDB_WHATEVER,126,192,50,14'),
    ("lang.rc", '    DEFPUSHBUTTON   "&Help...",IDC_X,126,192,50,14'),
    ("lang.rc", '    PUSHBUTTON      "?",9,126,192,50,14'),
    ("lang.rc", '    CONTROL         "Help",IDC_X,"Button",BS_OWNERDRAW | WS_TABSTOP,126,192,50,14'),
    ("lang.rc", '    CONTROL         "&Help",\r\n                    IDC_X,"Button",BS_OWNERDRAW,126,192,50,14'),
    ("lang.rc", '    CONTROL         "",IDHELP,"Static",SS_NOTIFY,126,192,50,14'),
    ("lang.rc", '        MENUITEM "&Contents\\tF1",               CM_HELP'),
    ("texts.rc2", ' IDS_MENU_X, "What is this?\\tShift+F1"'),
    ("app.rc2", '    VK_F1,     CM_X, VIRTKEY, NOINVERT'),
    ("app.rc2", '    VK_F1,     CM_X, SHIFT, VIRTKEY, NOINVERT'),
    ("lang.rc", '    CONTROL         "Help",IDC_X,WC_BUTTON,BS_OWNERDRAW | WS_TABSTOP,126,192,50,14'),
    ("lang.rc", '    PUSHBUTTON      L"Help",IDC_X,126,192,50,14'),
    ("lang.rc", '        MENUITEM "&Help Contents...", CM_X'),
    ("lang.rc", '        MENUITEM "&Help", CM_X'),
    ("lang.rc2", '  IDS_X, "Enter regular expression. For details on regular expressions see Tandem Commander documentation."'),
    ("texts.rc2", ' IDS_X, "The command is too long. See help for limits overview."'),
    ("texts.rc2", ' IDS_X, "Press F1 for more."'),
    ("a.cpp", '    ShellExecuteW(h, L"open", L"help\\\\english\\\\salamand.chm", NULL, NULL, SW_SHOW);'),
    ("a.cpp", "    PFN f = &::HtmlHelpW;"),
    ("a.cpp", '    CreateWindowW(L"BUTTON", L"&Help", WS_CHILD, 0, 0, 1, 1, h, NULL, m, NULL);'),
    ("lang.rc", '    CONTROL         "?",9,"Button",BS_PUSHBUTTON,126,192,50,14'),
    ("app.rc2", '    0x0070,     CM_X, VIRTKEY, NOINVERT'),
    ("a.cpp", '    f = GetProcAddress(m, "HtmlHelpW");'),
    ("a.cpp", "    SalamanderGeneral->OpenHtmlHelp(hWindow, HHCDisplayContext, helpID, FALSE);"),
    ("a.cpp", "    SG->OpenHtmlHelpForSalamander(hWindow, HHCDisplayContext, 1, FALSE);"),
    ("a.cpp", '    SalamanderGeneral->SetHelpFileName("x.chm");'),
    ("a.cpp", "    SetupWinLibHelp(HTMLHelpCallback);"),
    ("a.cpp", '    OpenPluginHelpFile("salamand.chm", HWindow, HHCDisplayTOC, 0, FALSE);'),
    ("a.cpp", "    HtmlHelpW(NULL, path, HH_DISPLAY_TOC, 0);"),
    ("a.cpp", "    HtmlHelp (NULL, path, HH_DISPLAY_TOC, 0);"),
    ("a.cpp", "    WinHelp(HWindow, path, HELP_CONTENTS, 0);"),
    ("a.cpp", "        case IDHELP:"),
    ("a.cpp", "    psh.dwFlags = PSH_USECALLBACK | PSH_HASHELP;"),
    ("a.cpp", "    : CCommonPropSheetPage(NULL, HLanguage, IDD_X, IDD_X, PSP_HASHELP, NULL)"),
    ("a.cpp", "    params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP;"),
    ("a.cpp", "    MessageBoxW(h, t, c, MB_OK | MB_HELP);"),
    ("a.cpp", "    ofn.Flags = OFN_EXPLORER | OFN_SHOWHELP;"),
    ("a.h", "#define MY_FLAGS (CC_RGBINIT | CC_SHOWHELP)"),
]
GOOD = [
    ("lang.rc", '    PUSHBUTTON      "OK",IDOK,126,192,50,14'),
    ("lang.rc", '//    PUSHBUTTON      "Help",IDHELP,126,192,50,14'),
    ("lang.rc", '/*\n    PUSHBUTTON      "Help",IDHELP,126,192,50,14\n*/'),
    ("lang.rc", '    LTEXT           "Help Directory:",IDC_STATIC_7,13,208,53,8'),
    ("lang.rc", '    CONTROL         "Help",IDC_STATIC_7,"Static",SS_LEFT,13,208,53,8'),
    ("lang.rc", '    POPUP "&Help"\n    BEGIN\n        MENUITEM "&About",   CM_ABOUT\n    END'),
    ("texts.rc2", ' IDS_MENU_PROPS, "Prop&erties...\\tCtrl+F1"'),
    ("texts.rc2", ' IDS_MENU_X, "Context Menu\\tShift+F10"'),
    ("app.rc2", '    VK_F1,     CM_PROPERTIES, CONTROL, VIRTKEY, NOINVERT'),
    ("app.rc", '    VK_F1,          CM_LCHANGEDRIVE,        VIRTKEY, ALT'),
    ("app.rc", '    VK_F11,         CM_FULLSCREEN,          VIRTKEY'),
    ("texts.rc2", ' IDS_X, "For bug reports please use menu Help > Report Issue on GitHub."'),
    ("texts.rc2", ' IDS_X, "Try to release some memory. If it does not help, you can click Ignore."'),
    ("lang.rc", '    LTEXT           "External editor settings for manual mode:",IDC_STATIC_1,7,7,240,8'),
    ("a.cpp", '    Add("*.chm"); // lists x.chm files'),
    ("a.cpp", '    /* "x.chm" */'),
    ("a.cpp", "    // OpenHtmlHelp(hWindow, 0, 0, FALSE);"),
    ("a.cpp", '    TRACE_E("SetHelpFileName() was not called, IDHELP");'),
    ("a.cpp", "    case WM_HELP:\n        return TRUE;"),
    ("a.cpp", "    return MyOpenHtmlHelpX(1);"),
    ("a.cpp", "    pars.HelpCallback = NULL;"),
]


class Rules(unittest.TestCase):
    def test_bad(self):
        for name, text in BAD:
            with self.subTest(text=text):
                self.assertEqual({r for _, _, r in c.scan(text, name)}, {None})

    def test_good(self):
        for name, text in GOOD:
            with self.subTest(text=text):
                self.assertEqual(c.scan(text, name), [])

    def test_mark(self):
        for text in ("    case IDHELP: // help way: older plug-ins",
                     "    // help way: older plug-ins\n    case IDHELP:"):
            self.assertEqual([r for _, _, r in c.scan(text, "a.cpp")], ["older plug-ins"])
        # no reason, two lines above, the words outside of a comment: no mark
        for text in ("    case IDHELP: // help way:", "    // help way: x\n\n    case IDHELP:",
                     '    f(IDHELP, "help way: x");', '    f(IDHELP, "// help way: x");', "    case IDHELP: /* help way: */"):
            self.assertEqual([r for _, _, r in c.scan(text, "a.cpp")], [None])

    def test_line_numbers(self):
        self.assertEqual([n for n, _, _ in c.scan("\n\r\n  case IDHELP:\r\n", "a.cpp")], [3])


class Tree(unittest.TestCase):
    def test_this_tree(self):
        self.assertEqual(c.check(c.ROOT)[0], 0)

    def test_which_files(self):
        with tempfile.TemporaryDirectory() as d:
            for rel in ("src/plugins/x/lang/lang.rc", "src/common/dep/a.rc", "src/translator/t.rc", "src/x.txt"):
                p = Path(d) / rel
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text(BAD[0][1], encoding="utf-8")
            self.assertEqual(c.check(Path(d)), (1, 0, 1))

    def test_utf16(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "src" / "a.rc"
            p.parent.mkdir()
            p.write_text(BAD[0][1], encoding="utf-16")
            self.assertEqual(c.check(Path(d))[0], 1)

    def test_exceptions_exist(self):
        for rel in c.INTERFACE:
            self.assertTrue((c.ROOT / "src" / rel).is_file(), rel)

    def test_build_runs_it(self):
        text = (c.ROOT / "build.cmd").read_text(encoding="utf-8", errors="replace")
        self.assertTrue(re.search(r'python "%~dp0tools\\check_help_ways\.py"\s*\n\s*if errorlevel 1 \(', text))


if __name__ == "__main__":
    unittest.main()
