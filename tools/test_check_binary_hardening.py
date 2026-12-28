#!/usr/bin/env python3
"""Tests of tools/check_binary_hardening.py (feature 560). Usage: python tools/test_check_binary_hardening.py"""
import contextlib
import io
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_binary_hardening as c  # noqa: E402


def image(flags=0x4160, load=0x800, cookie=1, guard=0x500, cet=1, machine=0x8664, config=True):
    """a small x64 image: one section at 0x1000 (file 0x400) with a load configuration and a debug directory"""
    d = bytearray(0x800)
    d[0:2] = b"MZ"
    struct.pack_into("<I", d, 60, 0x80)
    d[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HH", d, 0x84, machine, 1)
    struct.pack_into("<H", d, 0x94, 240)
    opt = 0x98
    struct.pack_into("<H", d, opt, 0x20B)
    struct.pack_into("<H", d, opt + 70, flags)
    struct.pack_into("<I", d, opt + 108, 16)
    if config:
        struct.pack_into("<II", d, opt + 112 + 80, 0x1000, 148)
    struct.pack_into("<II", d, opt + 112 + 48, 0x1100, 56)
    struct.pack_into("<IIII", d, opt + 240 + 8, 0x400, 0x1000, 0x400, 0x400)
    struct.pack_into("<I", d, 0x400, 148)
    struct.pack_into("<H", d, 0x400 + 78, load)
    struct.pack_into("<Q", d, 0x400 + 88, cookie)
    struct.pack_into("<I", d, 0x400 + 144, guard)
    struct.pack_into("<IIII", d, 0x500 + 12, 2, 4, 0, 0)
    struct.pack_into("<IIII", d, 0x500 + 28 + 12, 20, 4, 0x1200, 0x600)
    struct.pack_into("<I", d, 0x600, cet)
    return bytes(d)


class Test(unittest.TestCase):
    def lacks(self, **k):
        return [p for p in c.ALL if p not in c.protections(image(**k))]

    def test_each(self):
        self.assertEqual(self.lacks(), [])
        self.assertEqual(self.lacks(flags=0x4120), ["aslr"])
        self.assertEqual(self.lacks(flags=0x4140), ["high-va"])
        self.assertEqual(self.lacks(flags=0x4060), ["dep"])
        self.assertEqual(self.lacks(flags=0x0160), ["cfg"])
        self.assertEqual(self.lacks(guard=0x100), ["cfg"])
        self.assertEqual(self.lacks(cet=0), ["cet"])
        self.assertEqual(self.lacks(cookie=0), ["cookie"])
        self.assertEqual(self.lacks(load=0), ["system32"])
        self.assertEqual(self.lacks(config=False), ["cfg", "cookie", "system32"])

    def test_debug_entry_without_a_place(self):
        d = bytearray(image(cet=0))
        struct.pack_into("<I", d, 0x500 + 28 + 24, 0)  # then "MZ" at 0 would be read as the flags
        self.assertNotIn("cet", c.protections(bytes(d)))

    def test_switched_off(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "plugins.cfg").write_text("x=on # = off\ny=off\n")
            for name in ("src/a.props", "src/plugins/x/x.vcxproj", "src/plugins/y/y.vcxproj", "src/vcxproj/sfx7zip/s.vcxproj"):
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_text("<a>\n<BufferSecurityCheck>false</BufferSecurityCheck></a>")
            self.assertEqual([f.split(":")[0] for f in c.switched_off(root)], ["src/a.props(2)", "src/plugins/x/x.vcxproj(2)"])
            (root / "src/a.props").write_text("<!-- /GS- --><b>true</b>")
            (root / "src/plugins/x/x.vcxproj").write_text("<AdditionalOptions>/GS- %(AdditionalOptions)</AdditionalOptions>")
            self.assertEqual(len(c.switched_off(root)), 1)
            for text in ("<a>/O2;/GS-</a>", "<a>-GS- x</a>", "<CETCompat Condition=\"'$(P)'=='x'\">false</CETCompat>"):
                (root / "src/plugins/x/x.vcxproj").write_text(text)
                self.assertEqual(len(c.switched_off(root)), 1, text)
        self.assertEqual(c.switched_off(Path(c.__file__).resolve().parent.parent), [])

    def test_not_a_binary(self):
        for data in (b"", b"MZ", b"text", image()[:0x90], image(machine=0x14C)):
            with self.assertRaises(c.NotPE):
                c.protections(data)

    def test_tree(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "lang").mkdir()
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                self.assertEqual(c.check(root), (0, 0))
                (root / "a.exe").write_bytes(image())
                (root / "vcruntime140.dll").write_bytes(image(load=0, cookie=0))
                (root / "lang" / "a.slg").write_bytes(image(config=False, cet=0))
                self.assertEqual(c.check(root), (3, 0))
                (root / "other.dll").write_bytes(image(load=0))
                (root / "bad.spl").write_bytes(b"x")
                (root / "lang" / "b.slg").write_bytes(image(flags=0x120))
                self.assertEqual(c.check(root), (6, 3))
            self.assertIn("other.dll: lacks system32", out.getvalue())


if __name__ == "__main__":
    unittest.main()
