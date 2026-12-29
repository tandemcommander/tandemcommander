#!/usr/bin/env python3
"""Tests of tools/check_ui_fonts.py (feature 570). Usage: python tools/test_check_ui_fonts.py"""
import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_ui_fonts as c  # noqa: E402

GOOD = [
    'lstrcpynW(lf.lfFaceName, L"Consolas", LF_FACESIZE);',
    'strcpy(lf.lfFaceName, "Segoe UI");',
    "f = SalUiFallbackFont(dpi);",
    'TRACE_E("DEFAULT_GUI_FONT is gone");',
    '// was "Tahoma", DEFAULT_GUI_FONT and DialogBoxParam(\nx();',
    '/* CreateFont(..., "MS Shell Dlg") */ x();',
    's = "the font Tahoma is not used";',
    "CSalUiTemplate dlg(HLanguage, 1, parent);\nDialogBoxIndirectParamW(HLanguage, dlg.Get(), parent, Proc, 0);",
    "SalDialogBoxParamU8(m, id, parent, Proc, 0);",
    "#define CreateDialogParam CreateDialogParamA",
    "r = DialogBoxIndirectParam(HInstance, SelfExtrTemplate(IDD_A),\n    NULL, Proc, 0);",
    "// ui font: the points are those of the text size\nDialogBoxIndirectParamW(m, (DLGTEMPLATE*)t.data(), p, Proc, 0);",
    "GetStockObject(SYSTEM_FIXED_FONT);",
    "// ui font: the frame of Windows itself, measured only\nh = GetStockObject(DEFAULT_GUI_FONT);",
    "h = GetStockObject(DEFAULT_GUI_FONT); // ui font: measured only, never drawn",
]
BAD = [
    'CreateFontW(-11, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 0, L"Tahoma");',
    'strcpy(lf.lfFaceName, "MS Shell Dlg 2");',
    'strcpy(lf.lfFaceName, "microsoft sans serif");',
    'x = u8"MS Sans Serif";',
    'y(L"Arial");',
    "h = GetStockObject(DEFAULT_GUI_FONT);",
    "h = (HFONT)GetStockObject(\n    SYSTEM_FONT);",
    "SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);",
    "SystemParametersInfoForDpi(SPI_GETICONTITLELOGFONT, sizeof(lf), &lf, 0, dpi);",
    "GetThemeSysFont(NULL, TMT_MSGBOXFONT, &lf);",
    "DialogBoxParam(m, MAKEINTRESOURCE(1), p, Proc, 0);",
    "CreateDialogW(m, MAKEINTRESOURCEW(1), p, Proc);",
    "::DialogBoxParamW (m, a, b, c, 0);",
    "DialogBoxIndirectParam(m, (LPCDLGTEMPLATE)LockResource(h), p, Proc, 0);\nx.Get();",
    "CreateDialogIndirectParamW(m,\n    (DLGTEMPLATE*)t.data(), p, Proc, 0);",
    "CSalUiTemplate dlg(m, 1, p);\nDialogBoxIndirectParamW(m, (LPCDLGTEMPLATEW)buf.Get(), p, Proc, 0);",
    "psp.dwFlags |= PSP_DLGINDIRECT;",
    "// ui font: short\nh = GetStockObject(DEFAULT_GUI_FONT);",
    "// ui font: a reason that guards nothing\nx();",
    "// ui font: a reason too far away\nx();\nh = GetStockObject(DEFAULT_GUI_FONT);",
]
HEAD = "IDD_A DIALOGEX 0, 0, 10, 10\nSTYLE DS_SETFONT | WS_POPUP\n%sBEGIN\n    LTEXT \"FONT 8, x\",1,1,1,9,8\nEND\n"
FONT = 'FONT 9, "Segoe UI", 400, 0, 0x1\n'
GOOD_RC = [
    HEAD % FONT,
    HEAD % ('CAPTION "Tahoma"\n' + FONT),
    HEAD % FONT * 2,
    '// IDD_X DIALOG 0, 0, 1, 1\n/* IDD_Y DIALOGEX 1, 1, 1, 1\nFONT 8, "Tahoma" */\n' + HEAD % FONT,
    "// ui font: a page Windows shows inside its own window\n" + HEAD % 'FONT 8, "MS Shell Dlg", 400, 0, 0x1\n',
]
BAD_RC = [
    HEAD % 'FONT 8, "MS Shell Dlg", 0, 0, 0x1\n',
    HEAD % 'FONT 8, "Segoe UI", 400, 0, 0x1\n',
    HEAD % 'FONT 9, "Segoe UI"\n',
    HEAD % 'FONT 9, "Segoe UI", 700, 0, 0x1\n',
    HEAD % "",
    HEAD % FONT + HEAD % "",
    (HEAD % FONT).replace("DIALOGEX", "DIALOG"),
    '"DLG" DIALOGEX 0, 0, 1, 1\n'.replace('"', "") + 'STYLE 0\nFONT 8, "Tahoma"\n{\n}\n',
]


class Test(unittest.TestCase):
    def verdict(self, text, rel):
        found, bad = c.scan(text, rel)
        return [f for f in found if f[2] is None], bad

    def test_good(self):
        for rel, texts in (("a.cpp", GOOD), ("a.rc", GOOD_RC)):
            for text in texts:
                with self.subTest(text=text):
                    self.assertEqual(self.verdict(text, rel), ([], []))
                    self.assertEqual(self.verdict(text.replace("\n", "\r\n"), rel), ([], []))

    def test_bad(self):
        for rel, texts in (("a.cpp", BAD), ("a.rc", BAD_RC)):
            for text in texts:
                with self.subTest(text=text):
                    self.assertNotEqual(self.verdict(text, rel), ([], []))

    def test_the_rule_reads_windows(self):
        text = "SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, 0, &ncm, 0);"
        self.assertEqual(self.verdict(text, "common/saluifont.h"), ([], []))
        self.assertNotEqual(self.verdict(text, "common/other.h"), ([], []))

    def test_what_is_left_out(self):
        with tempfile.TemporaryDirectory() as t:
            root = Path(t)
            for rel in ("src/a.cpp", "src/plugins/off/a.cpp", "src/setup/a.cpp", "src/plugins/on/a.rc2"):
                (root / rel).parent.mkdir(parents=True, exist_ok=True)
                (root / rel).write_text(BAD_RC[0] if rel.endswith("rc2") else BAD[5], encoding="utf-8")
            (root / "plugins.cfg").write_text("off=off\non=on\n", encoding="utf-8")
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                self.assertEqual(c.check(root), (2, 0, 2))
            self.assertIn("src/a.cpp:1", out.getvalue())
            self.assertIn("src/plugins/on/a.rc2:1", out.getvalue())

    def test_the_tree_is_clean(self):
        with contextlib.redirect_stdout(io.StringIO()):
            findings, _, count = c.check(Path(__file__).resolve().parent.parent)
        self.assertEqual(findings, 0)
        self.assertGreater(count, 1000)


if __name__ == "__main__":
    unittest.main()
