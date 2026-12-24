"""Tests of the access keys of Chinese texts (feature 549).

    python -m unittest tools/test_translate_accel_zh.py -v

Contract: specs/549-chinese-russian-ukrainian-on/contracts/chinese-access-keys.md.
"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from translate.layout import dedupe_accelerators, dedupe_bracket_accelerators  # noqa: E402
from translate.slt import Row, Section  # noqa: E402
from translate.style import house_style  # noqa: E402
from translate.validate import bracket_accel, check, key_spots, normalize_bracket_accel, reinsert_accel  # noqa: E402


class BracketForm(unittest.TestCase):
    def test_place(self):
        for text, letter, want in [
            ("复制", "c", "复制(&C)"),
            ("复制...", "C", "复制(&C)..."),
            ("复制…", "C", "复制(&C)…"),
            ("名称:", "N", "名称(&N):"),
            ("名称：", "n", "名称(&N)："),
            ("名称： ", "n", "名称(&N)： "),
            ("复制\\tCtrl+C", "C", "复制(&C)\\tCtrl+C"),
            ("复制...\\tCtrl+C", "C", "复制(&C)...\\tCtrl+C"),
            ("使用 WinSCP", "W", "使用 WinSCP(&W)"),
            ("复制", None, "复制"),
        ]:
            self.assertEqual(bracket_accel(text, letter), want)

    def test_normalize(self):
        self.assertEqual(normalize_bracket_accel("&Find...\\tCtrl+F", "&查找...\\tCtrl+F"), "查找(&F)...\\tCtrl+F")
        self.assertEqual(normalize_bracket_accel("&Find", "查找(&F)"), "查找(&F)")  # already right
        self.assertEqual(normalize_bracket_accel("&Find", "&ZIP 查找"), "&ZIP 查找")  # a key that can be typed
        self.assertEqual(normalize_bracket_accel("Find && go", "查找 && 转到"), "查找 && 转到")
        self.assertEqual(normalize_bracket_accel("Find", "&查找"), "&查找")  # nothing to take the letter from

    def test_checks_pass(self):
        self.assertTrue(check("&Find...\\tCtrl+F", normalize_bracket_accel("&Find...\\tCtrl+F", "&查找...\\tCtrl+F")).ok)


class Distinct(unittest.TestCase):
    def rows(self, texts):
        return Section("DIALOG", 1, [Row([200, 100, 1], "t")] + [Row([10 + i, 0, 0, 1, 1, 1], t) for i, t in enumerate(texts)])

    def test_clash_with_people(self):
        s = self.rows(["名称(&N)", "新建(&N)", "网络(&N)"])
        dedupe_bracket_accelerators(s, ["", "&Title", "&New", "&Network"], {0, 1})
        self.assertEqual([r.text for r in s.rows[1:]], ["名称(&N)", "新建(&E)", "网络(&T)"])

    def test_no_clash_no_change(self):
        s = self.rows(["名称(&N)", "关闭(&C)"])
        self.assertEqual(dedupe_bracket_accelerators(s, ["", "&Name", "&Close"]), [])

    def test_free_letter_when_the_english_ones_are_taken(self):
        s = self.rows(["甲(&A)", "乙(&A)"])
        dedupe_bracket_accelerators(s, ["", "&A", "&A"], {1})
        self.assertEqual(s.rows[2].text, "乙(&B)")


class KeySpots(unittest.TestCase):
    """An access key never goes into a placeholder; Cyrillic texts get Cyrillic keys (feature 549)."""

    def test_not_in_a_placeholder(self):
        self.assertEqual(reinsert_accel("\u041e\u0442\u043c\u0435\u043d\u0438\u0442\u044c %s", "s"), "&\u041e\u0442\u043c\u0435\u043d\u0438\u0442\u044c %s")
        self.assertEqual(reinsert_accel("%s speichern", "s"), "%s &speichern")
        self.assertEqual(reinsert_accel("%s\\nneu", "n"), "%s\\n&neu")
        self.assertEqual(reinsert_accel("%20", "2"), "&%20")

    def test_cyrillic_first(self):
        self.assertEqual(reinsert_accel("\u041f\u0430\u043d\u0435\u043b\u044c FTP", "f"), "&\u041f\u0430\u043d\u0435\u043b\u044c FTP")
        self.assertEqual(reinsert_accel("FTP", "t"), "F&TP")

    def test_dedupe_leaves_placeholders(self):
        section = Section("STRINGTABLE", 1, [Row([1, 1], "&\u041e\u0442 %s"), Row([2, 1], "&\u041e\u0442 %d")])
        dedupe_accelerators(section)
        self.assertEqual({r.text.replace("&", "") for r in section.rows}, {"\u041e\u0442 %s", "\u041e\u0442 %d"})
        self.assertFalse([r.text for r in section.rows if "%&" in r.text])
        self.assertNotEqual(section.rows[0].text.index("&"), section.rows[1].text.index("&"))

    def test_plural_forms_are_barred(self):
        self.assertEqual(key_spots("{!}a{b|1|c}"), [3])


class HouseStyle(unittest.TestCase):
    def test_chinese(self):
        for text, want in [
            ("名称：", "名称:"),
            ("错误：%s", "错误: %s"),
            ("文件：\\n%s", "文件:\\n%s"),
            ("大小：（%d）", "大小: (%d)"),
            ("找不到“%s”。您要继续吗？", '找不到"%s"。你要继续吗？'),
        ]:
            self.assertEqual(house_style("chinesesimplified", text), want)

    def test_russian(self):
        self.assertEqual(house_style("russian", "Ещё «%s»"), 'Еще "%s"')

    def test_others_unchanged(self):
        self.assertEqual(house_style("french", "«ё：»"), "«ё：»")


if __name__ == "__main__":
    unittest.main()
