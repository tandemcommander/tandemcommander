"""Tests of translate.fit (feature 549): run  python tools/test_translate_fit.py"""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from translate import fit  # noqa: E402
from translate.slt import Row, Section  # noqa: E402

FACE = ("MS Shell Dlg",)
K = fit.Kind


def dialog(rows, kinds, size=(200, 100)):
    s = Section(kind="DIALOG", number=100, rows=[Row(numbers=[*size, 1], text="Title")] +
                [Row(numbers=[i, *r[:4], 1], text=r[4] if len(r) > 4 else "") for i, r in enumerate(rows, 1)])
    d = fit._Dialog(s, kinds, FACE)
    return d, d.fit(), d.boxes


@unittest.skipUnless(sys.platform == "win32", "GDI")
class Fit(unittest.TestCase):
    def test_heading_moves_its_line(self):
        _, left, b = dialog([(5, 5, 20, 8, "Параметры сжатия"), (27, 9, 160, 1)], [K("text", True), K("line")])
        self.assertFalse(left)
        self.assertEqual(b[1].x, b[0].right + 2)
        self.assertEqual(b[1].right, 187)

    def test_column_of_edits_stays_a_column(self):
        _, left, b = dialog([(5, 5, 30, 8, "Имя пользователя:"), (40, 3, 140, 12), (5, 20, 30, 8, "Путь:"), (40, 18, 140, 12)],
                            [K("text", True), K("edit"), K("text", True), K("edit")])
        self.assertFalse(left)
        self.assertEqual(b[1].x, b[3].x)
        self.assertEqual((b[1].right, b[3].right), (180, 180))

    def test_stacked_buttons_keep_one_width(self):
        _, left, b = dialog([(5, 5, 130, 60), (140, 5, 50, 14, "Дополнительно..."), (140, 22, 50, 14, "OK")],
                            [K("other"), K("push"), K("push")])
        self.assertFalse(left)
        self.assertEqual((b[1].x, b[1].cx), (b[2].x, b[2].cx))
        self.assertLess(b[0].right, b[1].x)

    def test_no_room_is_reported_and_nothing_overlaps(self):
        d, left, b = dialog([(5, 5, 90, 12, "Очень длинный текст, который не помещается " * 3), (100, 5, 50, 14, "OK")],
                            [K("check"), K("push")])
        self.assertEqual([x.row for x in left], [1])
        self.assertFalse(d.collisions())

    def test_note_grows_down(self):
        _, left, b = dialog([(5, 5, 100, 8, "Примечание, которое занимает две строки в этом окне")], [K("text", True)], (110, 100))
        self.assertFalse(left)
        self.assertGreaterEqual(b[0].cy, 16)

    def test_group_box_is_a_border(self):
        _, left, b = dialog([(5, 5, 80, 40, "Группа"), (10, 15, 30, 12, "Длинный флажок в этой группе")], [K("group"), K("check")])
        self.assertTrue(left)
        self.assertLessEqual(b[1].right, 85 - 4)

    def test_window_gets_wider_a_page_does_not(self):
        def section():
            return Section(kind="DIALOG", number=1, rows=[
                Row(numbers=[100, 60, 1], text="T"), Row(numbers=[1, 5, 5, 90, 12, 1], text="Довольно длинный флажок"),
                Row(numbers=[2, 25, 40, 50, 14, 1], text="OK"), Row(numbers=[3, 5, 30, 90, 1, 1], text="")])
        kinds = fit.Controls([K("check"), K("push"), K("line")])
        d = fit.lay_out(section(), kinds, FACE)
        self.assertGreater(d.width, 100)
        self.assertTrue(all(d.fits(b) for b in d.boxes))
        self.assertAlmostEqual(d.boxes[1].x + 25, d.width / 2, delta=1)
        self.assertEqual(d.boxes[2].right, d.width - 5)
        kinds.child = True
        self.assertEqual(fit.lay_out(section(), kinds, FACE).width, 100)

    def test_label_takes_from_the_field_before_it(self):
        s = Section(kind="DIALOG", number=1, rows=[
            Row(numbers=[120, 60, 1], text="T"), Row(numbers=[1, 5, 5, 70, 12, 1], text=""),
            Row(numbers=[2, 78, 6, 12, 8, 1], text="Значок:"), Row(numbers=[3, 92, 5, 24, 12, 1], text="")])
        kinds = fit.Controls([K("edit"), K("text"), K("combo")])
        kinds.child = True
        d = fit.lay_out(s, kinds, FACE)
        self.assertTrue(d.fits(d.boxes[1]))
        self.assertEqual((d.boxes[1].right, d.boxes[2].x), (90, 92))
        self.assertLess(d.boxes[0].cx, 70)

    def test_only_its_languages(self):
        s = Section(kind="DIALOG", number=1, rows=[])
        self.assertIsNone(fit.fit_dialog(s, {}, "german"))

    def test_kinds_skip_comments(self):
        with tempfile.TemporaryDirectory() as t:
            p = Path(t) / "lang"
            p.mkdir()
            (p / "lang.rh").write_text("#define IDD_A 10\n", encoding="utf-8")
            (p / "lang.rc").write_text('IDD_A DIALOGEX 0, 0, 9, 9\nBEGIN\n    LTEXT "a // b",1,1,1,9,8\n/*    LTEXT "x",2,1,1,9,8\n'
                                       '*/    CONTROL "",3,\n        "Static",SS_ETCHEDHORZ,1,1,9,1\n    CONTROL "c",4,"Button",'
                                       'BS_AUTOCHECKBOX,1,1,9,9\nEND\n', encoding="utf-8")
            self.assertEqual([k.name for k in fit.load_kinds(p)[10]], ["text", "line", "check"])


if __name__ == "__main__":
    unittest.main()
