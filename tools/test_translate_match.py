r"""Tests of the translation merge's entry identity (feature 517).

A menu popup has no id of its own (every popup row carries 0), and a string-table section's number
is the ordinal of its 16-id bundle. Before 517 both were part of the identity the merge matches a
template entry to its translation with, so every popup of a menu received the caption of the last
one, and removing a string bundle turned every later string into a gap.

Run from the repository root:

    python -m unittest tools/test_translate_match.py -v

Negative control: NEG_TOOLS=<a tools folder of another version> runs the same tests against that
version's ``translate`` package (e.g. ``git worktree add <dir> main`` and NEG_TOOLS=<dir>\tools);
before 517 the popup, bundle and check tests fail.
"""

import json
import os
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, os.environ.get("NEG_TOOLS") or str(HERE))

from translate import match as M  # noqa: E402
from translate import merge  # noqa: E402
from translate.config import Language  # noqa: E402
from translate.slt import parse  # noqa: E402

HEADER = (
    '\ufeff[EXPORTINFO]\r\nPROJECTNAME,"t.atp"\r\nTEXTVERSION,"1.4 (x64)"\r\nVERSION,"1,4,0,200"\r\n\r\n'
    '[TRANSLATION]\r\nLANGID,1033\r\nAUTHOR,"a"\r\nWEB,"w"\r\nCOMMENT,"c"\r\n\r\n'
)


def slt(*sections: str):
    """Build an .slt from section texts (rows separated by newlines)."""
    body = "".join(s.strip("\n").replace("\n", "\r\n") + "\r\n\r\n" for s in sections)
    return parse((HEADER + body).encode("utf-8"))


def popups(section):
    return [r.text for r in section.rows if r.entry_id == 0]


LANG = Language(folder="czech", langid=1029, display_name="Czech", author="a", web="w",
                comment="c", helpdir="", origin="human", enabled=True)


def build(template, legacy, origin=None, **kw):
    cov = merge.Coverage(language="czech", module="m")
    out, org = merge.build_slt(template, legacy, LANG, {}, cov, origin or {}, **kw)
    return out, org, cov


EN_MENU = """[MENU 600]
0,0,"&File"
610,0,"Compare..."
601,0,"E&xit"
0,0,"&Edit"
604,0,"Copy"
0,0,"&View"
620,0,"Show &Whitespace"
0,0,"&Help"
629,0,"&Contents"
"""

CS_MENU = """[MENU 600]
0,1,"&Soubor"
610,1,"Porovnat..."
601,1,"&Konec"
0,1,"Úpr&avy"
604,1,"Kopírovat"
0,1,"&Zobrazení"
620,1,"Zobrazit prázdné &místo"
0,1,"&Nápověda"
629,1,"O&bsah"
"""


class PopupIdentity(unittest.TestCase):
    def test_every_popup_keeps_its_own_caption(self):
        out, origin, cov = build(slt(EN_MENU), slt(CS_MENU))
        self.assertEqual(popups(out.sections[0]), ["&Soubor", "Úpr&avy", "&Zobrazení", "&Nápověda"])
        self.assertEqual(cov.human, 9)

    def test_each_popup_has_its_own_origin_key(self):
        _, origin, _ = build(slt(EN_MENU), slt(CS_MENU))
        popup_keys = [k for k in origin if k.startswith("MENU:600:#popup")]
        self.assertEqual(len(popup_keys), 4)
        self.assertNotIn("MENU:600:0", origin)

    def test_second_merge_is_stable(self):
        tpl = slt(EN_MENU)
        out1, org1, _ = build(tpl, slt(CS_MENU))
        out2, org2, _ = build(tpl, out1, org1)
        self.assertEqual(out1.render(), out2.render())
        self.assertEqual(org1, org2)

    def test_inserted_popup_is_a_gap_and_moves_nothing(self):
        en = EN_MENU.replace('0,0,"&View"', '0,0,"&Search"\n640,0,"&Find"\n0,0,"&View"')
        plan, stats = M.match(slt(en), slt(CS_MENU), {})
        values = [v for (k, v) in plan.items() if str(k[2]).startswith("#popup")]
        self.assertEqual(values, [("human", "&Soubor"), ("human", "Úpr&avy"), ("gap", "&Search"),
                                  ("human", "&Zobrazení"), ("human", "&Nápověda")])

    def test_nested_popups_share_an_anchor(self):
        en = """[MENU 1109]
0,0,"&Insert"
0,0,"&Skip"
1,0,"One"
0,0,"&Others"
2,0,"Two"
"""
        cs = en.replace('"&Insert"', '"&Vložit"').replace('"&Skip"', '"&Přeskočení"') \
            .replace('"&Others"', '"&Ostatní"').replace(",0,", ",1,")
        out, origin, _ = build(slt(en), slt(cs))
        self.assertEqual(popups(out.sections[0]), ["&Vložit", "&Přeskočení", "&Ostatní"])
        self.assertIn("MENU:1109:#popup:1:0", origin)
        self.assertIn("MENU:1109:#popup:1:1", origin)
        self.assertIn("MENU:1109:#popup:2:0", origin)

    def test_popup_at_the_end_of_a_menu(self):
        en = '[MENU 5]\n1,0,"One"\n0,0,"&Empty"\n'
        cs = '[MENU 5]\n1,1,"Jedna"\n0,1,"&Prázdné"\n'
        _, origin, _ = build(slt(en), slt(cs))
        self.assertEqual(origin.get("MENU:5:#popup:end:0"), "human")

    def test_popup_provenance_is_kept(self):
        tpl = slt(EN_MENU)
        out1, org1, _ = build(tpl, slt(CS_MENU))
        org1 = dict(org1)
        machine_key = next(k for k in org1 if k.startswith("MENU:600:#popup:620"))
        org1[machine_key] = "machine"
        out2, org2, cov = build(tpl, out1, org1)
        self.assertEqual(org2[machine_key], "machine")
        self.assertEqual(popups(out2.sections[0])[2], "&Zobrazení")


EN_STR = """[STRINGTABLE 1]
16,0,"Alpha"
17,0,"Beta"
"""
EN_STR_B = """[STRINGTABLE 2]
32,0,"Gamma"
33,0,"Delta"
"""
EN_STR_C2 = """[STRINGTABLE 2]
48,0,"&Open"
49,0,"Close"
"""
CS_STR = """[STRINGTABLE 1]
16,1,"Alfa"
17,1,"Béta"
"""
CS_STR_B = """[STRINGTABLE 2]
32,1,"Gama"
33,1,"Delta CS"
"""
CS_STR_C3 = """[STRINGTABLE 3]
48,1,"&Otevřít"
49,1,"Zavřít"
"""


class BundleRemoval(unittest.TestCase):
    """The template lost bundle 32..47, so the bundle 48..63 moved from section 3 to section 2."""

    def setUp(self):
        self.template = slt(EN_STR, EN_STR_C2)
        self.legacy = slt(CS_STR, CS_STR_B, CS_STR_C3)
        self.origin = {"STRINGTABLE:1:16": "human", "STRINGTABLE:1:17": "machine",
                       "STRINGTABLE:2:32": "human", "STRINGTABLE:2:33": "human",
                       "STRINGTABLE:3:48": "machine", "STRINGTABLE:3:49": "human"}

    def test_no_gaps_for_the_displaced_rows(self):
        plan, stats = M.match(self.template, self.legacy, self.origin)
        self.assertEqual(stats.gap, 0)
        self.assertEqual(stats.discarded, 2)

    def test_provenance_follows_the_row(self):
        out, origin, cov = build(self.template, self.legacy, self.origin)
        self.assertEqual(origin["STRINGTABLE:2:48"], "machine")
        self.assertEqual(origin["STRINGTABLE:2:49"], "human")
        self.assertEqual([r.text for r in out.sections[1].rows], ["&Otevřít", "Zavřít"])

    def test_redo_accelerators_follows_the_row(self):
        plan, stats = M.match(self.template, self.legacy, self.origin, redo_accelerators=True)
        self.assertEqual(plan[("STRINGTABLE", 2, 48)], ("gap", "&Open"))
        self.assertEqual(plan[("STRINGTABLE", 2, 49)], ("human", "Zavřít"))
        self.assertEqual(plan[("STRINGTABLE", 1, 17)], ("machine", "Béta"))


class MenuCheck(unittest.TestCase):
    def rule(self):
        from translate.menucheck import repeated_popup_captions
        return repeated_popup_captions

    def test_repeated_caption_is_a_finding(self):
        bad = CS_MENU.replace('"&Soubor"', '"&Nápověda"')
        found = self.rule()(slt(EN_MENU).sections[0], slt(bad).sections[0])
        self.assertEqual(len(found), 1)
        self.assertIn("&File", found[0])
        self.assertIn("&Help", found[0])

    def test_accelerator_only_difference_is_still_a_finding(self):
        bad = CS_MENU.replace('"&Soubor"', '"Ná&pověda"')
        self.assertEqual(len(self.rule()(slt(EN_MENU).sections[0], slt(bad).sections[0])), 1)

    def test_distinct_captions_pass(self):
        self.assertEqual(self.rule()(slt(EN_MENU).sections[0], slt(CS_MENU).sections[0]), [])

    def test_same_english_same_translation_passes(self):
        en = EN_MENU.replace('"&Edit"', '"&File"')
        cs = CS_MENU.replace('"Úpr&avy"', '"&Soubor"')
        self.assertEqual(self.rule()(slt(en).sections[0], slt(cs).sections[0]), [])

    def test_different_popup_count_is_a_finding(self):
        cs = CS_MENU.replace('0,1,"&Zobrazení"\n', "")
        self.assertEqual(len(self.rule()(slt(EN_MENU).sections[0], slt(cs).sections[0])), 1)

    def test_cli_on_folders(self):
        from translate import menucheck
        with tempfile.TemporaryDirectory() as d:
            tpl, tr = Path(d, "tpl"), Path(d, "tr")
            (tr / "czech").mkdir(parents=True)
            tpl.mkdir()
            (tpl / "m.slt").write_bytes(slt(EN_MENU).to_bytes())
            (tr / "czech" / "m.slt").write_bytes(slt(CS_MENU).to_bytes())
            args = ["--templates", str(tpl), "--translations", str(tr), "--module", "m"]
            self.assertEqual(menucheck.main(args), 0)
            (tr / "czech" / "m.slt").write_bytes(
                slt(CS_MENU.replace('"&Soubor"', '"&Nápověda"')).to_bytes())
            self.assertEqual(menucheck.main(args), 1)
            (tpl / "m.slt").unlink()
            self.assertEqual(menucheck.main(args), 2)


class MergeReportsRepeats(unittest.TestCase):
    def test_coverage_records_a_repeat(self):
        en = EN_MENU
        bad = CS_MENU.replace('"&Soubor"', '"&Nápověda"')
        _, _, cov = build(slt(en), slt(bad))
        self.assertEqual(len(cov.menu_repeats), 1)


if __name__ == "__main__":
    unittest.main()
