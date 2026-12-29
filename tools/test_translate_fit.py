"""Tests of translate.fit (feature 549): run  python tools/test_translate_fit.py"""
import os
import re
import sys
import tempfile
import unittest
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from translate import fit, menukeys, plural, runtime_texts, validate  # noqa: E402
from translate.config import load_enabled_modules  # noqa: E402
from translate.slt import Row, Section, load  # noqa: E402

SIZES = fit.SIZES
K = fit.Kind


def dialog(rows, kinds, size=(200, 100)):
    s = Section(kind="DIALOG", number=100, rows=[Row(numbers=[*size, 1], text="Title")] +
                [Row(numbers=[i, *r[:4], 1], text=r[4] if len(r) > 4 else "") for i, r in enumerate(rows, 1)])
    d = fit._Dialog(s, kinds, SIZES)
    return d, d.fit(), d.boxes


def cut_texts(folder):
    """The texts of the dialogs of one language that do not fit their control."""
    cut, english = [], folder == menukeys.DEFAULT_TEMPLATES
    for m in load_enabled_modules():
        kinds, sections = fit.load_kinds(m.rh_path.parent, m.name), load(folder / f"{m.name}.slt").sections
        strings = fit.strings_of(sections)
        for s in sections:
            k = kinds.get(s.number) if s.kind == "DIALOG" else None
            if k is None or len(s.rows) != len(k) + 1:
                continue
            d = fit._Dialog(s, k, strings=strings if english else strings | fit.strings_elsewhere(k, folder.name))
            cut += [f"{folder.name}/{m.name} {s.number} {s.rows[b.row].numbers[0]}: needs {b.need}, has {b.cx} x {b.cy}"
                    for b in d.boxes if b.need and not d.fits(b)] + [f"{folder.name}/{m.name} {s.number}: a text outside" for b in d.outside]
    return cut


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
                Row(numbers=[2, 25, 40, 50, 14, 1], text="OK"), Row(numbers=[3, 5, 30, 90, 1, 1], text=""),
                Row(numbers=[4, 104, 5, 30, 12, 1], text="Отложено за пределами окна")])  # a control nobody sees
        kinds = fit.Controls([K("check"), K("push"), K("line"), K("check")])
        d = fit.lay_out(section(), kinds, SIZES)
        self.assertGreater(d.width, 100)
        self.assertTrue(all(d.fits(b) for b in d.boxes[:3]))
        self.assertEqual((d.boxes[3].x - d.width, d.boxes[3].cx), (4, 30))
        self.assertAlmostEqual(d.boxes[1].x + 25, d.width / 2, delta=1)
        self.assertEqual(d.boxes[2].right, d.width - 5)
        kinds.child = True
        self.assertEqual(fit.lay_out(section(), kinds, SIZES).width, 100)

    def widened(self, rows, kinds, w=40, size=(255, 90)):
        d, _, _ = dialog(rows, kinds, size)
        d.wider(w)
        return [(b.x, b.cx) for b in d.boxes]

    def test_a_field_stays_beside_its_button_in_a_wider_window(self):  # Copy and Move: a gap of 45 units before the button
        subject, path, browse, ok = self.widened([(10, 9, 207, 8), (10, 19, 208, 130), (223, 18, 23, 14), (100, 70, 50, 14, "OK")],
                                                 [K("text"), K("combo"), K("push"), K("push")])
        self.assertEqual((subject, path, browse, ok), ((10, 247), (10, 248), (263, 23), (120, 50)))

    def test_a_list_follows_all_its_buttons(self):
        rows = [(5, 5, 200, 40), (211, 5, 40, 14, "A"), (211, 22, 40, 14, "B"), (60, 50, 145, 8), (5, 50, 50, 8, "Text")]
        kinds = [K("other"), K("push"), K("push"), K("text"), K("text", True)]
        self.assertEqual(self.widened(rows, kinds), [(5, 240), (251, 40), (251, 40), (60, 185), (5, 50)])

    def test_a_narrow_field_grows_and_keeps_its_place(self):
        label, name, size, unit = self.widened([(5, 7, 40, 8, "Text"), (50, 5, 100, 12), (155, 5, 40, 12), (200, 5, 50, 14, "B")],
                                               [K("text"), K("edit"), K("edit"), K("push")])
        self.assertEqual((label, name, size, unit), ((5, 40), (50, 100), (155, 80), (240, 50)))

    def test_a_field_with_something_fixed_behind_it_stays(self):
        rows = [(5, 5, 90, 30), (100, 5, 60, 12, "Text"), (102, 20, 140, 14, "B")]
        self.assertEqual(self.widened(rows, [K("other"), K("check"), K("push")]), [(5, 90), (100, 60), (142, 140)])

    def test_a_list_follows_a_button_of_the_low_row_that_moved(self):
        rows = [(5, 5, 180, 75), (194, 5, 50, 14, "A"), (194, 72, 50, 14, "B")]
        self.assertEqual(self.widened(rows, [K("other"), K("push"), K("push")]), [(5, 220), (234, 50), (234, 50)])

    def test_a_field_stays_in_its_group(self):
        rows = [(5, 5, 190, 40, "G"), (10, 15, 180, 12), (200, 15, 50, 14, "B")]
        self.assertEqual(self.widened(rows, [K("group"), K("edit"), K("push")]), [(5, 190), (10, 180), (240, 50)])

    def test_label_takes_from_the_field_before_it(self):
        s = Section(kind="DIALOG", number=1, rows=[
            Row(numbers=[120, 60, 1], text="T"), Row(numbers=[1, 5, 5, 70, 12, 1], text=""),
            Row(numbers=[2, 78, 6, 12, 8, 1], text="Значок:"), Row(numbers=[3, 92, 5, 24, 12, 1], text="")])
        kinds = fit.Controls([K("edit"), K("text"), K("combo")])
        kinds.child = True
        d = fit.lay_out(s, kinds, SIZES)
        self.assertTrue(d.fits(d.boxes[1]))
        self.assertEqual((d.boxes[1].right, d.boxes[2].x), (93, 95))
        self.assertLess(d.boxes[0].cx, 70)

    def test_label_alone_in_its_column_starts_further_left(self):
        s = Section(kind="DIALOG", number=1, rows=[
            Row(numbers=[200, 60, 1], text="T"), Row(numbers=[1, 5, 5, 40, 8, 1], text="Цвет"),
            Row(numbers=[2, 110, 5, 40, 8, 1], text="Цвет выбранного текста"), Row(numbers=[3, 152, 3, 44, 14, 1], text="text")])
        kinds = fit.Controls([K("text"), K("text"), K("push")])
        kinds.child = True
        d = fit.lay_out(s, kinds, SIZES)
        self.assertTrue(d.fits(d.boxes[1]))
        self.assertEqual((d.boxes[0].x, d.boxes[1].right, d.boxes[2].x), (5, 153, 155))

    def test_a_text_that_got_its_room_keeps_it(self):
        s = Section(kind="DIALOG", number=1, rows=[
            Row(numbers=[195, 60, 1], text="T"), Row(numbers=[2, 60, 5, 30, 12, 1], text="Versteckt"),
            Row(numbers=[3, 110, 5, 60, 12, 1], text="Komprimiert"), Row(numbers=[1, 16, 5, 42, 12, 1], text="Schreibgeschützt")])
        kinds = fit.Controls([K("check"), K("check"), K("check")])
        kinds.child = True
        d = fit.lay_out(s, kinds, SIZES)
        self.assertEqual([d.fits(b) for b in d.boxes], [True] * 3)

    def test_controls_on_one_place_do_not_push_each_other(self):
        _, left, b = dialog([(5, 68, 20, 8, "Проверяется файл:"), (27, 68, 116, 8), (5, 68, 140, 8)],  # the result line
                            [K("text", True), K("other"), K("text", True)])  # is shown instead of the other two
        self.assertFalse(left)
        self.assertGreater(b[1].x, b[0].right)
        self.assertEqual((b[2].x, b[2].cx), (5, 140))

    def test_what_stands_behind_a_field_stays_behind_it(self):
        _, left, b = dialog([(5, 5, 90, 12, "Короткий флажок:"), (100, 5, 28, 12), (132, 7, 14, 8, "КБ"),
                             (5, 20, 90, 12, "Довольно длинный флажок с полем справа:"), (100, 20, 28, 12)],
                            [K("check"), K("edit"), K("text", True), K("check"), K("edit")], (240, 100))
        self.assertFalse(left)
        self.assertEqual(b[1].x, b[4].x)
        self.assertGreater(b[1].x, 132)
        self.assertGreaterEqual(b[2].x, b[1].right)

    def test_a_text_of_the_program_keeps_its_room(self):
        _, left, b = dialog([(3, 20, 60, 8, "Примечание: неопределенный выбор = не учитывается"), (100, 20, 90, 8, "dummy")],
                            [K("text"), K("right", True)])
        self.assertEqual([x.row for x in left], [1])
        self.assertEqual(b[1].cx, 90)

    def test_a_closed_list_gives_up_its_width_last(self):
        kinds = fit.Controls([K("text"), K("combo", closed="IDC_LIST"), K("edit")])
        kinds.child = True
        for text, width in (("Label:", 90), ("A longer label:", 68)):
            s = Section(kind="DIALOG", number=100, rows=[Row(numbers=[130, 100, 1], text="Title"),
                                                         Row(numbers=[1, 5, 5, 28, 8, 1], text=text),
                                                         Row(numbers=[2, 35, 3, 90, 60, 1], text=""),
                                                         Row(numbers=[3, 35, 20, 90, 12, 1], text="")])
            d = fit.lay_out(s, kinds, SIZES)
            self.assertGreaterEqual(d.boxes[1].cx, width)
            self.assertEqual(d.boxes[1].cx < 90, text != "Label:")

    def test_the_name_of_a_closed_list(self):
        self.assertEqual(fit._kind("    COMBOBOX        IDC_LIST,3,13,136,88,CBS_DROPDOWNLIST | WS_TABSTOP").closed, "IDC_LIST")
        self.assertEqual(fit._kind("    COMBOBOX        IDC_LIST,3,13,136,88,CBS_DROPDOWN | WS_TABSTOP").closed, "")

    def test_every_language_is_laid_out(self):
        s = Section(kind="DIALOG", number=1, rows=[Row(numbers=[100, 60, 1], text="T"), Row(numbers=[1, 5, 5, 20, 8, 1], text="Größerer Text")])
        kinds = fit.Controls([K("text")])
        self.assertEqual(fit.fit_dialog(s, {1: kinds}, "german"), (1, []))
        self.assertGreater(s.rows[1].numbers[3], 20)

    def test_what_does_not_fit_is_reported(self):
        s = Section(kind="DIALOG", number=7, rows=[Row(numbers=[100, 60, 1], text="T"), Row(numbers=[42, 5, 5, 90, 12, 1], text="Очень длинный флажок " * 9)])
        changed, short = fit.fit_dialog(s, {7: fit.Controls([K("check")])}, "russian")
        self.assertEqual(len(short), 1)
        self.assertIn("dialog 7 #42", short[0])

    def test_every_scaling_of_windows_is_measured(self):
        """The letters do not grow evenly with the scaling and with the text size of Windows (feature 570)."""
        self.assertEqual(fit.DPIS, tuple(96 * p // 100 for p in (100, 125, 150, 175, 200, 225, 250, 300, 350)))
        self.assertEqual({p for p, _ in fit.SIZES}, set(range(7, 14)))
        text = "Не обновлять при активации окна программы"
        need = fit.need_width(text, "check")
        for points, dpi in fit.SIZES:
            with self.subTest(points=points, dpi=dpi):
                bx, _ = fit._gdi().use(points, dpi)
                self.assertLessEqual(fit._gdi().draw(text, 1, 0x20)[0] + 17 * dpi // 96, need * bx // 4 + 1)

    def test_the_sizes_are_those_of_the_program(self):
        """src/common/saluitext.h: the smallest and the largest points, and the sizes it goes past."""
        header = (Path(__file__).resolve().parents[1] / "src/common/saluitext.h").read_text(encoding="utf-8-sig")
        value = {m[1]: m[2] for m in re.finditer(r'#define SAL_UI_(\w+) L?"?([^"\s]+(?: UI)?)', header)}
        self.assertEqual((int(value["POINTS_MIN"]), int(value["POINTS_MAX"]), value["FACE"]), (fit.POINTS[0], fit.POINTS[-1], fit.FACE))
        self.assertEqual({d for p, d in fit.SKIPPED}, {d for d in fit.DPIS if d < int(value["EIGHT_POINTS_DPI"])})
        self.assertEqual({p for p, d in fit.SKIPPED}, {8})

    def test_kinds_skip_comments(self):
        with tempfile.TemporaryDirectory() as t:
            p = Path(t) / "lang"
            p.mkdir()
            (p / "lang.rh").write_text("#define IDD_A 10\n", encoding="utf-8")
            (p / "lang.rc").write_text('IDD_A DIALOGEX 0, 0, 9, 9\nBEGIN\n    LTEXT "a // b",1,1,1,9,8\n/*    LTEXT "x",2,1,1,9,8\n'
                                       '*/    CONTROL "",3,\n        "Static",SS_ETCHEDHORZ,1,1,9,1\n    CONTROL "c",4,"Button",'
                                       'BS_AUTOCHECKBOX,1,1,9,9\nEND\n', encoding="utf-8")
            self.assertEqual([k.name for k in fit.load_kinds(p)[10]], ["text", "line", "check"])

    def test_button_with_an_arrow(self):
        with tempfile.TemporaryDirectory() as t:
            p = Path(t) / "lang"
            p.mkdir()
            (p / "lang.rh").write_text("#define IDD_A 10\n", encoding="utf-8")
            (p / "lang.rc").write_text('IDD_A DIALOGEX 0, 0, 9, 9\nBEGIN\n    DEFPUSHBUTTON "a, b",IDOK,1,1,9,8\n'
                                       '    PUSHBUTTON "x",IDB_X,2,1,1,9,8\n    PUSHBUTTON "y",IDB_Y,2,1,1,9,8\nEND\n', encoding="utf-8")
            (Path(t) / "a.cpp").write_text("OK = new CButton(HWindow, IDOK, BTF_DROPDOWN);\n// new CButton(HWindow, IDB_Y, BTF_DROPDOWN);\n"
                                           "SalGUI->AttachButton(HWindow, IDB_X, BTF_MORE | BTF_CHECKBOX);\n", encoding="utf-8")
            self.assertEqual([k.arrow > 0 for k in fit.load_kinds(p)[10]], [True, True, False])
        self.assertGreater(fit.need_width("Поиск", "push", SIZES, 16), fit.need_width("Поиск", "push", SIZES))

    def test_a_text_written_at_run_time_gets_its_room(self):
        def width(runtime):
            s = Section(kind="DIALOG", number=1, rows=[Row(numbers=[200, 60, 1], text="T"), Row(numbers=[9, 5, 5, 40, 12, 1], text="Пауза")])
            kinds = fit.Controls([K("push")])
            kinds.runtime, kinds.names = runtime, {"IDS_RESUME": 77}
            changed, short = fit.fit_dialog(s, {1: kinds}, "russian", {77: "Продолжить операцию"})
            self.assertEqual(short, [])
            return s.rows[1].numbers[3]
        self.assertEqual(width({}), 40)
        self.assertGreater(width({9: [((("IDS_RESUME", ()),), "")]}), 60)


class RuntimeTexts(unittest.TestCase):
    """The table of the texts the program writes into its dialogs (tools/translate/runtime_texts.tsv)."""

    def text(self, source, own="", **strings):
        return [runtime_texts.make(a, strings.__getitem__, own) for a in runtime_texts._parse(source)]

    def test_the_language_of_the_table(self):
        self.assertEqual(self.text('IDS_A | IDS_B + "\\n" + IDS_A', IDS_A="one", IDS_B="two"), ["one", "two\none"])
        self.assertEqual(self.text('@("FTP Client")', "Show %s in 100%%"), ["Show FTP Client in 100%"])
        self.assertEqual(self.text('IDS_COPY(IDS_N("9999"))', IDS_COPY="Copy %s to", IDS_N="{!}%d file{s|0||1|s}"), ["Copy 9999 files to"])
        self.assertEqual(self.text('IDS_N("9")', IDS_N="{!}%d файл{ов|0||1|а|4|ов}"), ["9 файлов"])
        for bad in ('IDS_A IDS_B', 'IDS_A("x"', 'FOO', 'IDS_A |'):
            with self.subTest(bad=bad), self.assertRaises((ValueError, IndexError)):
                runtime_texts._parse(bad)

    def test_the_names_of_the_table_exist(self):
        modules = {m.name: m for m in load_enabled_modules()}
        for line in runtime_texts.TABLE.read_text(encoding="utf-8").splitlines():
            if line.strip() and not line.startswith("#"):
                self.assertIn(line.split("\t")[0], modules)
        for name, m in modules.items():
            known = runtime_texts.symbols(m.rh_path.parent)
            for e in runtime_texts.entries(name):
                with self.subTest(module=name, control=e.control):
                    self.assertTrue(e.dialog == "*" or e.dialog in known, e.dialog)
                    self.assertIn(e.control, known)
                    self.assertTrue(e.texts or e.note, "left out without a reason")
                    for text in runtime_texts.names(e.texts):
                        module, _, symbol = text.rpartition(":")
                        self.assertIn(symbol, runtime_texts.symbols(modules[module or name].rh_path.parent), text)

    def test_every_written_text_is_in_the_table(self):
        """SetDlgItemText(dlg, IDC_X, LoadStr(IDS_Y)): somebody has to look whether IDS_Y has its room."""
        missing = []
        for m in load_enabled_modules():
            lang = m.rh_path.parent
            table = {}
            for e in runtime_texts.entries(m.name):
                table.setdefault(e.control, set()).update(runtime_texts.names(e.texts) if e.texts else {"*"})
            for control, text in sorted(runtime_texts.written(lang.parent, m.name != "salamand")):
                if not table.get(control, set()) & {text, "*"}:
                    missing.append(f"{m.name}: {control} <- {text}")
        self.assertEqual(missing, [], "add a row to tools/translate/runtime_texts.tsv")

    def test_every_written_control_is_in_the_table(self):
        """SetDlgItemText(dlg, IDC_X, buffer): what the buffer holds is for a person to look up, so the control needs a row."""
        missing = []
        for m in load_enabled_modules():
            lang = m.rh_path.parent
            named = runtime_texts.controls(lang.parent, m.name != "salamand") & runtime_texts.symbols(lang).keys()
            missing += [f"{m.name}: {c}" for c in sorted(named - {e.control for e in runtime_texts.entries(m.name)})]
        self.assertEqual(missing, [], "add a row to tools/translate/runtime_texts.tsv: the texts, or - and what it is")

    def test_every_plugin_description_is_in_the_table(self):
        """Plugins Manager shows the description a plug-in gives to SetBasicPluginData: its room is in the core's dialog."""
        rows = [e for e in runtime_texts.entries("salamand") if e.control == "IDC_PLUGINDESCRIPTION"]
        table = set().union(*(runtime_texts.names(e.texts) for e in rows))
        given = {}
        for m in load_enabled_modules():
            for text in runtime_texts._sources(m.rh_path.parent.parent, True) if m.name != "salamand" else ():
                for call in re.finditer(r"\bSetBasicPluginData\(", text):
                    argument = runtime_texts._arguments(text, call.end() - 1)[4]
                    given[m.name] = re.findall(r"\bIDS_\w+", argument) or [f"IDS_FX_PLUGIN_DESCRIPTION ({argument})"]
        self.assertEqual(given.keys(), {m.name for m in load_enabled_modules()} - {"salamand"})
        self.assertEqual({f"{m}:{s.split()[0]}" for m, names in given.items() for s in names}, table)

    def test_a_string_of_another_module(self):
        kinds = fit.Controls([K("text", True)])
        kinds.runtime = {7: [(runtime_texts._parse("checksum:IDS_PLUGIN_DESCRIPTION")[0], "")]}
        self.assertIn("SHA-512", fit.strings_elsewhere(kinds, "czech")["checksum:IDS_PLUGIN_DESCRIPTION"])
        section = Section("DIALOG", 1, [Row([100, 16, 1], "Title"), Row([7, 5, 5, 60, 8, 1], "")])
        self.assertTrue(fit.fit_dialog(section, {1: kinds}, "czech", {1: "x"})[1], "the text of the plug-in is longer than the window")

    def test_a_control_written_by_a_variable_is_found(self):
        with tempfile.TemporaryDirectory() as t:
            (Path(t) / "a.cpp").write_text('SalSetDlgItemTextU8(HWindow, IDC_A, buf); SetWindowTextW(GetDlgItem(HWindow, IDC_B), w);\n'
                                           'SalSendDlgItemTextU8(Dlg, IDC_C, WM_SETTEXT, 0, buf); Status = new CStaticText(HWindow, IDC_D, 0);\n'
                                           'SendMessageW(GetDlgItem(HWindow, IDS_E), WM_SETTEXT, 0, (LPARAM)Text); SetDlgItemTextW(HWindow, IDC_F, L"");\n'
                                           '// SetDlgItemTextW(HWindow, IDC_G, x);\n', encoding="utf-8")
            self.assertEqual(runtime_texts.controls(Path(t), True), {"IDC_A", "IDC_B", "IDC_C", "IDC_D", "IDS_E"})

    def test_a_new_call_is_found(self):
        with tempfile.TemporaryDirectory() as t:
            (Path(t) / "a.cpp").write_text('SetDlgItemTextU8(HWindow, IDC_A, LoadStrU8(IDS_A)); // SetDlgItemText(h, IDC_B, LoadStr(IDS_B));\n'
                                           'SetWindowTextU8(GetDlgItem(HWindow, IDC_C),\n  on ? LoadStrU8(IDS_C) : LoadStrU8(IDS_D));\n'
                                           'SetDlgItemTextU8(HWindow, IDC_E, name);\n', encoding="utf-8")
            self.assertEqual(runtime_texts.written(Path(t), True), {("IDC_A", "IDS_A"), ("IDC_C", "IDS_C"), ("IDC_C", "IDS_D")})


class Plural(unittest.TestCase):
    TEXTS = Path(__file__).resolve().parent.parent / "translations"

    def test_the_form_of_a_number(self):
        ru = "{!}%d {файлов|0|файл|1|файла|4|файлов}"
        self.assertEqual([plural.expand(ru, n, "russian")[3:] for n in (0, 1, 2, 5, 11, 21, 22, 25, 111, 101)],
                         ["файлов", "файл", "файла", "файлов", "файлов", "файл", "файла", "файлов", "файлов", "файл"])
        self.assertEqual(plural.expand("{!}%d Verzeichni{sse|0|s|1|sse}{}", 21, "german"), "%d Verzeichnisse")
        self.assertEqual(plural.words("{!}%d &řád{ek|1|ky|4|ků} v %s", "czech"), {"řádek", "řádky", "řádků"})
        self.assertEqual(plural.words("{!}%d {l'autre|1|les autres}", "french"), {"l'autre", "les", "autres"})

    def test_a_broken_text_is_refused(self):
        english = "{!}%d director{y|1|ies}"
        self.assertTrue(validate.check(english, "{!}%d répertoire{s|0||1|s}").ok)
        for bad in ("{!}%d director{io|1|s} usa(d|1|dos)", "{!}%d Verzeichni{s|1|sse}}", "{!}%d fichier{s}", "%d répertoires",
                    "{!}%d map{pen|x|pen}", "{!}%d map{pen|4|pen|1|pen}", "{!}%d map{2:pen|1|pen}"):
            self.assertFalse(validate.check(english, bad).ok, bad)

    def test_every_word_a_form_makes_was_read(self):
        """The end of a word alone looks right: only the finished word shows "5 director oare" or "2 octetss"."""
        read, broken = plural.read_words(), []
        languages = sorted(p.name for p in self.TEXTS.iterdir() if p.is_dir())
        for language in languages:
            made = set()
            for m in load_enabled_modules():
                for section in load(self.TEXTS / language / f"{m.name}.slt").sections:
                    for row in section.rows if section.kind == "STRINGTABLE" else ():
                        if row.text.startswith(plural.SIGNATURE):
                            try:
                                made |= plural.words(row.text, language)
                            except plural.PluralError as error:
                                broken.append(f"{language}/{m.name} {row.numbers[0]}: {error}")
            if language != "chinesesimplified":  # no forms there, the whole text would be the word
                broken += [f"{language}: {w}" for w in sorted(made - read[language])]
        self.assertEqual(broken, [], "read the sentences; a right word is added to tools/translate/plural_words.tsv")


class Menus(unittest.TestCase):
    TEXTS = Path(__file__).resolve().parent.parent / "translations"

    def test_the_arrays_of_the_sources(self):
        source = """/* MENU_TEMPLATE_ITEM Buttons[] = \n{\n  {MNTT_PB, 0\n  {MNTT_IT, IDS_YES\n  {MNTT_IT, IDS_NO\n  {MNTT_PE, 0\n};\n*/
            MENU_TEMPLATE_ITEM Main[] = {
                {MNTT_PB, -1, MNTS_A, 0},
                {MNTT_PB, IDS_LEFT, MNTS_A, CML_LEFT, -1, 0, NULL},
                {MNTT_IT, IDS_A, MNTS_A}, {MNTT_SP, -1}, {MNTT_IT, IDS_B, MNTS_A},
                // {MNTT_IT, IDS_C, MNTS_A},
                {MNTT_PE},
                {MNTT_IT, IDS_RIGHT, MNTS_A},
                {MNTT_PE}};"""
        self.assertEqual(menukeys.arrays(source), [("Buttons", ["IDS_YES", "IDS_NO"]), ("Main", ["IDS_A", "IDS_B"]), ("Main", ["IDS_LEFT", "IDS_RIGHT"])])

    def test_the_calls_of_the_sources(self):
        menus = """void Menu(HWND w)
{
    HMENU menu = CreatePopupMenu();
    SalAppendMenuU8(menu, MF_STRING, 1, LoadStrU8(IDS_A));
    // SalAppendMenuU8(menu, MF_STRING, 9, LoadStrU8(IDS_NEVER));
    SalAppendMenuU8(menu, MF_STRING, 2, LoadStrU8(on ? IDS_ON : IDS_OFF));
    menu = CreatePopupMenu();
    GcMenuAdd(menu, 3, IDS_C);
    GcMenuAdd(menu, 4, IDS_D);
}
void Connect(CSalamanderConnectAbstract* salamander)
{
    salamander->AddMenuItem(-1, LoadStr(IDS_TOP), 0);
    salamander->AddSubmenuStart(-1, LoadStr(IDS_SUB), 0);
    salamander->AddMenuItem(-1, LoadStr(IDS_IN1), 0);
    salamander->AddMenuItem(-1, LoadStr(IDS_IN2), 0);
    salamander->AddSubmenuEnd();
    salamander->AddMenuItem(-1, LoadStr(IDS_LAST), 0);
}
"""
        found = [menu for _, menu in menukeys.calls(menus)]
        for menu in (["IDS_A", "IDS_ON"], ["IDS_A", "IDS_OFF"], ["IDS_C", "IDS_D"], ["IDS_IN1", "IDS_IN2"], ["IDS_TOP", "IDS_SUB", "IDS_LAST"]):
            self.assertIn(menu, found)
        self.assertEqual(len(found), 5, found)

    def test_the_windows_and_boxes_of_the_sources(self):
        window = """void Window()
{
    CGcForm form;
    form.AddCheck(1, IDS_ONE);
    form.AddPage(IDS_PAGE);
    form.AddCheck(2, IDS_TWO);
    form.AddButton(3, IDS_CLOSE);
}
"""
        self.assertEqual([m for _, m in menukeys.calls(window)], [["IDS_ONE", "IDS_CLOSE"], ["IDS_TWO", "IDS_CLOSE"]])
        own = "void Ask()\n{\n    Show(DIALOG_YES, LoadStrU8(IDS_DOIT), DIALOG_NO, LoadStrU8(IDS_LEAVE));\n}\n"
        self.assertEqual([m for _, m in menukeys.calls(own)], [["IDS_DOIT", "IDS_LEAVE"]])
        box = """void Ask()
{
    params.Flags = MSGBOXEX_YESNO;
    params.CheckBoxText = LoadStrU8(IDS_X_DONTSHOW);
    SalMessageBoxEx(&params);
}
"""
        self.assertEqual([m for _, m in menukeys.check_boxes(box)], [["IDS_X_DONTSHOW", "IDS_BUTTON_YES", "IDS_BUTTON_NO"]])

    @unittest.skipUnless(menukeys.DEFAULT_TEMPLATES.is_dir(), "no English texts: build_langs.cmd --export-templates")
    def test_no_key_stands_twice(self):
        for language in sorted(p for p in self.TEXTS.iterdir() if p.is_dir()):
            for m in load_enabled_modules():
                with self.subTest(language=language.name, module=m.name):
                    self.assertEqual(menukeys.doubled(m, language), [], "python -m translate.menukeys --free")

    def test_a_changed_file_filter_is_refused(self):
        english = "GIF (*.gif)|*.gif|JPEG (*.jpg)|*.jpg;*.jpeg|"
        self.assertTrue(validate.check(english, "Obraz GIF (*.gif)|*.gif|Obraz JPEG (*.jpg)|*.jpg;*.jpeg|").ok)
        for bad in ("JPEG (*.jpg)|*.jpg;*.jpeg|", "GIF (*.gif)|*.gif|JPEG (*.jpg)|*.jpg ; *.jpeg|", "GIF (*.gif)|*.jpg;*.jpeg|JPEG (*.jpg)|*.gif|"):
            self.assertIn("filter", [p.kind for p in validate.check(english, bad).problems], bad)

    def test_what_the_program_compares_stays_english(self):
        def kinds(english, text):
            return [p.kind for p in validate.check(english, text).problems]

        self.assertEqual(kinds("www.pictview.com/salamander", "www.tandemcommander.org"), ["address"])
        self.assertEqual(kinds("See tandemcommander.org now.", "Zie tandem.org nu."), ["address"])
        self.assertEqual(kinds("Report it at github.com/a/issues.", "请在github.com/a/issues上报告。"), [])
        self.assertEqual(kinds("a -w x --wait y", "a x --wait y"), ["literal"])
        self.assertEqual(kinds("Skip", "Vynechat"), [])
        self.assertEqual(kinds('Script must begin with "Connect to:".', 'Skript musí začínat "Připojit na:".'), ["literal"])
        self.assertEqual(kinds("Use --wait with -C.", "Utilisez --attendez avec -c."), ["literal"])
        self.assertEqual(kinds("Use --wait with -C.", "Utilisez --wait avec -c."), [])
        english = "\\r\\n;first line\\r\\n;second line\\r\\n"
        self.assertEqual(kinds(english, "\\r\\n;erste Zeile\\r\\n;zweite Zeile\\r\\n"), [])
        for bad in ("\\r\\n;erste Zeile\\r\\nzweite Zeile\\r\\n", "\\r\\n;erste Zeile\\r\\nn;zweite Zeile\\r\\n", english + ";"):
            self.assertEqual(kinds(english, bad), ["comment"], bad)

    @unittest.skipUnless(menukeys.DEFAULT_TEMPLATES.is_dir(), "no English texts: build_langs.cmd --export-templates")
    def test_filters_and_keys_of_the_texts(self):
        broken = []
        for m in load_enabled_modules():
            english = load(menukeys.DEFAULT_TEMPLATES / f"{m.name}.slt").sections
            for language in sorted(p for p in self.TEXTS.iterdir() if p.is_dir()):
                for a, b in zip(english, load(language / f"{m.name}.slt").sections):
                    kinds = {"filter", "plural", "address", "literal", "comment"} | ({"accelerator", "accelerator-space"} if a.kind != "STRINGTABLE" else set())
                    for x, y in zip(a.rows, b.rows):
                        broken += [f"{language.name}/{m.name} {a.kind} {a.number} {x.numbers[0]}: {p.kind} {p.detail}"
                                   for p in validate.check(x.text, y.text).problems if p.kind in kinds and x.text.strip()]
        self.assertEqual(broken, [])

    @unittest.skipUnless(sys.platform == "win32" and menukeys.DEFAULT_TEMPLATES.is_dir(), "no English texts: build_langs.cmd --export-templates")
    def test_every_text_of_a_dialog_fits(self):
        """In English and in every language, at every text size and scaling the program uses (feature 570)."""
        folders = [menukeys.DEFAULT_TEMPLATES] + [p for p in sorted(self.TEXTS.iterdir()) if p.is_dir()]
        with ProcessPoolExecutor(max(2, min(8, (os.cpu_count() or 2) // 2))) as pool:  # GDI measures every text at 61 sizes
            cut = [line for lines in pool.map(cut_texts, folders) for line in lines]
        self.assertEqual(cut, [])

    @unittest.skipUnless(menukeys.DEFAULT_TEMPLATES.is_dir(), "no English texts: build_langs.cmd --export-templates")
    def test_no_field_stands_far_from_its_button(self):
        """A field and the control right behind it stay as near to each other as in English, in every language."""
        apart = []
        for m in load_enabled_modules():
            kinds = fit.load_kinds(m.rh_path.parent, m.name)
            english = load(menukeys.DEFAULT_TEMPLATES / f"{m.name}.slt").sections
            for language in sorted(p for p in self.TEXTS.iterdir() if p.is_dir()):
                for a, b in zip(english, load(language / f"{m.name}.slt").sections):
                    k = kinds.get(a.number) if a.kind == "DIALOG" else None
                    if k is None or not len(a.rows) == len(b.rows) == len(k) + 1:
                        continue
                    old, new = ([fit._Box(i, kind, *r.numbers[1:5], []) for i, (r, kind) in enumerate(zip(s.rows[1:], k))] for s in (a, b))
                    for f in old:
                        if f.kind.name in ("edit", "combo", "other") or f.kind.name == "text" and not a.rows[f.row + 1].text.strip():
                            apart += [f"{language.name}/{m.name} {a.number}: {a.rows[f.row + 1].numbers[0]} - {a.rows[o.row + 1].numbers[0]}"
                                      for o in old if o is not f and o.kind.name != "group" and f.beside(o) and 0 <= o.x - f.right <= 12
                                      and new[o.row].x - new[f.row].right > o.x - f.right + 5]
        self.assertEqual(apart, [])


if __name__ == "__main__":
    unittest.main()
