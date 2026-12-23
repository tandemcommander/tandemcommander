#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Pavel Stupka
# SPDX-License-Identifier: GPL-2.0-or-later
"""Tests of tools/check_probe_captures.py (feature 543): python tools/test_check_probe_captures.py"""
import os
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_probe_captures as c  # noqa: E402

BAD = [  # (extension, line): each takes a picture or a DC of a window / the screen
    (".ps1", '    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);'),
    (".ps1", '    [DllImport("user32.dll", EntryPoint = "PrintWindow")] static extern bool Pw(IntPtr h, IntPtr d, uint f);'),
    (".ps1", '    [DllImport("user32.dll", EntryPoint="GetWindowDC")] static extern IntPtr X(IntPtr h);'),
    (".ps1", "    [void][W]::PrintWindow($h, $dc, 2)"),
    (".ps1", "    [void][W]::printwindow( $h , $dc , 2)"),
    (".ps1", "    $g.CopyFromScreen($r.Left, $r.Top, 0, 0, $size)"),
    (".ps1", "    $g.copyfromscreen($p, $q, $size)"),
    (".ps1", "    $g = [System.Drawing.Graphics]::FromHwnd($h)"),
    (".ps1", "    $dc = [W]::GetDC([IntPtr]::Zero)"),
    (".ps1", "    $dc = [W]::GetDCEx($h, 0, 1)"),
    (".cs", "        IntPtr s = GetWindowDC(h);"),
    (".cs", "        using (var g = Graphics.FromHwnd(h)) { }"),
    (".cs", "        IntPtr s = CreateDC(\"DISPLAY\", null, null, IntPtr.Zero);"),
    (".cpp", "    HDC s = CreateDCW(L\"DISPLAY\", NULL, NULL, NULL);"),
    (".cpp", "    PrintWindow(h, dc, PW_RENDERFULLCONTENT);"),
    (".cpp", "    auto p = GetProcAddress(user32, \"PrintWindow\");"),
    (".cpp", "    HRESULT r = DwmRegisterThumbnail(a, b, &t);"),
    (".py", "u32.PrintWindow(h, mem, 1)"),
    (".py", "u32.PrintWindow.argtypes = [HWND, HDC, UINT]"),
    (".py", "grab = u32.PrintWindow"),
    (".py", 'for f, a in (("GetWindowDC", [HWND]),):'),
    (".py", "from PIL import Image, ImageGrab"),
    (".py", "import mss"),
    (".py", "pyautogui.screenshot('x.png')"),
    (".py", "dc = win32gui.GetDC(0)"),
    (".py", "import os, mss"),
    (".py", "from mss import mss"),
    (".py", '"""doc"""; u32.PrintWindow(h, mem, 1)'),
    (".cpp", "    *out = GetWindowDC(h);"),
    (".cxx", "    call(&PrintWindow, h);"),
    (".cpp", "    grab = PrintWindow;"),
    (".cs", "    [DllImport(\"user32.dll\", EntryPoint = @\"PrintWindow\")]"),
    (".ps1", "#define GRAB PrintWindow(h, dc, 2)"),
    (".ps1", "$m = [W].GetMethod('PrintWindow')"),
    (".sh", "powershell -c '$g.CopyFromScreen(0, 0, 0, 0, $s)'"),
    (".tsx", "lib.func('PrintWindow').call(PrintWindow(h, d, 2))"),
]
GOOD = [
    (".ps1", "    # the picture of PrintWindow(h, dc, 2) was wrong"),
    (".ps1", "    Row 'x' 'captured through PrintWindow(0) (WM_PRINT)'"),
    (".ps1", "    Row 'x' 'PrintWindow(PW_RENDERFULLCONTENT) misses it'"),
    (".ps1", "    foreach ($k in 'PrintWindow', 'WindowDC') { }"),
    (".ps1", ". (Join-Path $PSScriptRoot 'x\\tools\\probe_capture.ps1')\n    $b = [TcProbeCapture]::Window($h)"),
    (".ps1", "    ReleaseDC($h, $dc)"),
    (".ps1", "    [W]::GetDC($h)  # probe-capture: reads the DPI only"),
    (".cs", "        // IntPtr s = GetWindowDC(h);"),
    (".cs", "        IntPtr m = CreateCompatibleDC(dc);"),
    (".py", "# u32.PrintWindow(h, mem, 1)"),
    (".cpp", " * the picture of PrintWindow(h, dc, 2) was wrong"),
    (".sh", "# CopyFromScreen is not used"),
]


class Tree(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.mkdtemp(prefix="tc543t")
        self.put("tools/probe_captures.tsv", "# list\n")

    def tearDown(self):
        shutil.rmtree(self.root)

    def put(self, rel, text, enc="utf-8"):
        p = os.path.join(self.root, *rel.split("/"))
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding=enc, newline="\n") as f:
            f.write(text)

    def findings(self):
        return c.check(self.root)[0]

    def test_bad_forms_are_refused(self):
        for ext, line in BAD:
            for where in ("specs/900-x/probe/p", "tools/p", "bin/p"):
                with self.subTest(line=line, where=where):
                    self.put(where + ext, line + "\n")
                    self.assertTrue(self.findings())
                    os.remove(os.path.join(self.root, *(where + ext).split("/")))

    def test_good_forms_pass(self):
        for i, (ext, line) in enumerate(GOOD):
            self.put("specs/900-x/probe/g%d%s" % (i, ext), line + "\n")
        self.assertEqual(self.findings(), [])

    def test_encodings_and_blocks(self):
        self.put("specs/900-x/a.ps1", "$g.CopyFromScreen(1)\n", "utf-16")
        self.put("specs/900-x/b.ps1", "$g.CopyFromScreen(1)\r\n", "utf-8-sig")
        self.assertEqual(len(self.findings()), 2)
        self.put("specs/900-x/a.ps1", "<#\n $g.CopyFromScreen(1)\n#>\n$x = 1\n")
        self.put("specs/900-x/b.ps1", "$x = 1\n")
        self.put("specs/900-x/c.py", '"""PrintWindow(h, dc, 2)\nfrom PIL import ImageGrab\n"""\n')
        self.assertEqual(self.findings(), [])
        self.put("specs/900-x/a.ps1", "<# note #> $g.CopyFromScreen(1)\n")
        self.assertEqual(len(self.findings()), 1)

    def test_code_between_and_inside_python_strings(self):
        a, b = '"' * 3, "'" * 3
        for q in (a, b):
            for code in ("def grab(h, m):\n    u32.PrintWindow(h, m, 2)\n", "from PIL import ImageGrab\n"):
                with self.subTest(q=q, code=code):
                    self.put("specs/900-x/p.py", "PS = r%s\nWrite-Output 1\n%s\n\n%s\nPS2 = r%s\nx\n%s\n" % (q, q, code, q, q))
                    self.assertEqual(len(self.findings()), 1)
            self.put("specs/900-x/p.py", "run(\n    r%s\nPrintWindow(h, dc, 2);\n%s)\n" % (q, q))
            self.assertEqual(len(self.findings()), 1)
        self.put("specs/900-x/p.py", 'def f():\n    %s\u017e PrintWindow(h, dc, 2)\n    %s\n    return 1\n' % (a, a))
        self.assertEqual(self.findings(), [])
        self.put("specs/900-x/p.py", "print 'python 2'\nu32.PrintWindow(h, m, 2)\n")
        self.assertIn("p.py:2:", self.findings()[0])

    def test_the_helper_is_loaded(self):
        use = "$b = [TcProbeCapture]::Window($h)\n"
        self.put("specs/900-x/p.ps1", use)
        self.assertIn("does not load", self.findings()[0])
        self.put("specs/900-x/p.ps1", "# tools\\probe_capture.ps1 takes the picture\n" + use)
        self.assertIn("does not load", self.findings()[0])
        self.put("specs/900-x/lib900.ps1", ". '..\\tools\\probe_capture.ps1'\n")
        self.put("specs/900-x/chain.ps1", ". (Join-Path $PSScriptRoot 'lib900.ps1')\n")
        for load in (". '.\\lib900.ps1'\n", "$x = 1; . '.\\lib900.ps1'\n", "if ($y) { . '.\\lib900.ps1' }\n", "$Lib = 'a\\lib900.ps1'\n. $Lib\n", ". .\\chain.ps1\n"):
            self.put("specs/900-x/p.ps1", load + use)
            self.assertEqual(self.findings(), [], load)
        for load in (". '.\\my_lib900.ps1'\n", "# . '.\\lib900.ps1'\n", "<#\n. '.\\lib900.ps1'\n#>\n", "$x = 'lib900.ps1'\n"):
            self.put("specs/900-x/p.ps1", load + use)
            self.assertIn("does not load", " ".join(self.findings()), load)
        self.put("tools/r/lib.ps1", ". '..\\probe_capture.ps1'\n")
        self.put("specs/900-x/lib.ps1", "$x = 1\n")
        self.put("specs/900-x/p.ps1", ". '.\\lib.ps1'\n" + use)
        self.assertIn("does not load", " ".join(self.findings()))
        self.put("specs/900-x/p.ps1", "<#\n uses [TcProbeCapture]\n#>\n$x = 1\n")
        self.assertEqual(self.findings(), [])

    def test_every_converted_script_needs_its_load_line(self):
        texts = {}
        for base, _, files in os.walk(os.path.join(c.ROOT, "specs")):
            for f in files:
                if f.lower().endswith(".ps1"):
                    with open(os.path.join(base, f), encoding="utf-8-sig", errors="replace") as fh:
                        texts[os.path.relpath(os.path.join(base, f), c.ROOT)] = fh.read()
        self.assertEqual(c.not_loaded(texts), [])
        for rel in [r for r, t in texts.items() if "probe_capture.ps1" in t and "[TcProbeCapture]" in t and "capture416_lib.ps1" not in t]:
            cut = dict(texts)
            cut[rel] = "\n".join(x for x in texts[rel].split("\n") if "probe_capture.ps1" not in x)
            self.assertTrue(any(x.startswith(rel + ":") for x in c.not_loaded({rel: cut[rel]})), rel)

    def test_folders(self):
        self.put("specs/900-x/build/p.ps1", "$g.CopyFromScreen(1)\n")
        self.put("tools/app/dist/p.js", "GetWindowDC(h)\n")
        self.assertEqual(len(self.findings()), 1)

    def test_mark_needs_a_reason(self):
        self.put("specs/900-x/a.ps1", "[W]::GetDC($h) # probe-capture:\n")
        self.assertIn("without a reason", self.findings()[0])

    def test_the_list_can_only_fall(self):
        old = "specs/001-x/probe/old.ps1"
        self.put(old, "[W]::PrintWindow($h, $d, 2)\n")
        self.put("tools/probe_captures.tsv", old + "\t1\told probe\n")
        self.assertEqual(self.findings(), [])
        self.put(old, "[W]::PrintWindow($h, $d, 2)\n[W]::PrintWindow($h, $d, 0); [W]::GetWindowDC($h)\n")
        self.assertIn("the list allows 1", self.findings()[0])
        self.put(old, "$x = 1\n")
        self.assertIn("--drop-stale", self.findings()[0])
        c.drop_stale(self.root)
        self.assertEqual(self.findings(), [])

    def test_a_bad_list_is_an_error(self):
        for text in ("a.ps1\t1\n", "a.ps1\tx\treason\n", "a.ps1\t1\t \n", "a.ps1\t0\tr\n"):
            self.put("tools/probe_captures.tsv", text)
            self.assertTrue(self.findings())
        os.remove(os.path.join(self.root, "tools", "probe_captures.tsv"))
        self.assertTrue(self.findings())

    def test_this_tree(self):
        self.assertEqual(c.check(c.ROOT)[0], [])


class Images(unittest.TestCase):
    def test_frames(self):
        try:
            from PIL import Image
        except ImportError:
            self.skipTest("Pillow is not installed")
        d = tempfile.mkdtemp(prefix="tc543i")
        try:
            flat = os.path.join(d, "flat.png")
            Image.new("RGB", (300, 200), (128, 128, 128)).save(flat)
            self.assertEqual(c.images([flat]), 0)
            photo = Image.new("RGB", (300, 200))
            photo.putdata([(x * 7 % 256, y * 11 % 256, (x * y) % 256) for y in range(200) for x in range(300)])
            photo.save(os.path.join(d, "photo.png"))
            self.assertEqual(c.images([d]), 1)
            self.assertEqual(c.images([os.path.join(d, "none.png")]), 2)
        finally:
            shutil.rmtree(d)


if __name__ == "__main__":
    unittest.main()
