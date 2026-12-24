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
from types import SimpleNamespace
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, os.environ.get("NEG_TOOLS") or str(HERE))

from translate import match as M  # noqa: E402
from translate import merge  # noqa: E402
from translate.config import Language  # noqa: E402
from translate.rebrand import rebrand  # noqa: E402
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

    def test_command_moved_between_popups_never_moves_a_caption(self):
        # review 1 of 517 (codex #1): Open (10) moved from File to the top of Edit - the anchor of
        # Edit is now the old anchor of File; the segments differ, so both become gaps.
        cs = '[MENU 7]\n0,1,"&Soubor"\n10,1,"Otevřít"\n20,1,"Uložit"\n0,1,"Úpr&avy"\n30,1,"Kopírovat"\n'
        en = '[MENU 7]\n0,0,"&File"\n20,0,"Save"\n0,0,"&Edit"\n10,0,"Open"\n30,0,"Copy"\n'
        plan, _ = M.match(slt(en), slt(cs), {})
        pops = [v for (k, v) in plan.items() if str(k[2]).startswith("#popup")]
        self.assertEqual(pops, [("gap", "&File"), ("gap", "&Edit")])

    def test_command_added_to_a_popup_keeps_its_caption(self):
        en = EN_MENU.replace('604,0,"Copy"', '604,0,"Copy"\n605,0,"Paste"')
        plan, _ = M.match(slt(en), slt(CS_MENU), {})
        pops = [v for (k, v) in plan.items() if str(k[2]).startswith("#popup")]
        self.assertEqual([v[0] for v in pops], ["human"] * 4)

    def test_popup_inserted_into_a_chain_is_never_given_a_caption(self):
        # codex #2: a new popup between an outer popup and its submenu (all share anchor 10).
        cs = '[MENU 8]\n0,1,"Vnější"\n0,1,"Vnitřní"\n10,1,"Příkaz"\n'
        en = '[MENU 8]\n0,0,"Outer"\n0,0,"Middle"\n0,0,"Inner"\n10,0,"Command"\n'
        plan, _ = M.match(slt(en), slt(cs), {})
        pops = [v for (k, v) in plan.items() if str(k[2]).startswith("#popup")]
        self.assertEqual(pops, [("gap", "Outer"), ("gap", "Middle"), ("gap", "Inner")])

    def test_command_inserted_after_an_outer_popup(self):
        # review 1 of 517 (S1): Insert gets a command of its own before its submenu Skip.
        cs = '[MENU 9]\n0,1,"&Vložit"\n0,1,"&Přeskočit"\n10,1,"Jedna"\n'
        en = '[MENU 9]\n0,0,"&Insert"\n5,0,"Five"\n0,0,"&Skip"\n10,0,"One"\n'
        plan, _ = M.match(slt(en), slt(cs), {})
        pops = [v for (k, v) in plan.items() if str(k[2]).startswith("#popup")]
        self.assertEqual(pops, [("gap", "&Insert"), ("gap", "&Skip")])

    def _popup_plan(self, en, cs):
        plan, _ = M.match(slt(en), slt(cs), {})
        return [v for (k, v) in plan.items() if str(k[2]).startswith("#popup")]

    def test_removed_popup_whose_commands_join_the_next(self):
        # review 2 of 517 (S1): Search removed, its command 2 moves to the top of Help - Help's anchor
        # is now Search's old anchor; command 3 came from another popup, so Help is a gap.
        cs = '[MENU 11]\n0,1,"&Soubor"\n1,1,"A"\n0,1,"&Hledat"\n2,1,"B"\n0,1,"&Nápověda"\n3,1,"C"\n'
        en = '[MENU 11]\n0,0,"&File"\n1,0,"A"\n0,0,"&Help"\n2,0,"B"\n3,0,"C"\n'
        self.assertEqual(self._popup_plan(en, cs), [("human", "&Soubor"), ("gap", "&Help")])

    def test_new_popup_taking_the_first_command_of_another(self):
        # review 2 of 517 (S1): Recent takes File's first command; File is anchored elsewhere now.
        cs = '[MENU 12]\n0,1,"&Soubor"\n1,1,"A"\n2,1,"B"\n3,1,"C"\n0,1,"Úpr&avy"\n4,1,"D"\n'
        en = ('[MENU 12]\n0,0,"&Recent"\n1,0,"A"\n0,0,"&File"\n2,0,"B"\n3,0,"C"\n'
              '0,0,"&Edit"\n4,0,"D"\n')
        self.assertEqual(self._popup_plan(en, cs),
                         [("gap", "&Recent"), ("gap", "&File"), ("human", "Úpr&avy")])

    def test_new_popup_taking_the_first_command_of_a_later_one(self):
        # review 2 of 517 (S1): Tools takes Edit's first command, the rest of Edit moves on.
        cs = '[MENU 13]\n0,1,"&Soubor"\n1,1,"A"\n0,1,"Úpr&avy"\n4,1,"D"\n5,1,"E"\n'
        en = '[MENU 13]\n0,0,"&File"\n1,0,"A"\n0,0,"&Tools"\n4,0,"D"\n0,0,"&Edit"\n5,0,"E"\n'
        self.assertEqual(self._popup_plan(en, cs),
                         [("human", "&Soubor"), ("gap", "&Tools"), ("gap", "&Edit")])

    def test_pre_517_sidecar_key_of_the_last_popup(self):
        # codex #3: a sidecar written before 517 holds MENU:<n>:0 = the last popup's provenance.
        out, origin, _ = build(slt(EN_MENU), slt(CS_MENU), {"MENU:600:0": "machine"})
        self.assertEqual(origin["MENU:600:#popup:629:0"], "machine")
        self.assertEqual(origin["MENU:600:#popup:610:0"], "human")

    def test_entry_key_of_a_detached_row(self):
        from translate.slt import Row, Section
        self.assertEqual(M.entry_key(Section("STRINGTABLE", 1), Row([16, 1], "Alfa"), 0),
                         ("STRINGTABLE", 1, 16))

    def test_repeated_command_id_last_row_wins(self):
        # codex #4: the pre-517 behaviour for a (never seen) repeated id is kept.
        plan, _ = M.match(slt('[MENU 3]\n10,0,"Open"\n'),
                          slt('[MENU 3]\n10,0,"Open"\n10,1,"Otevřít"\n'), {})
        self.assertEqual(plan[("MENU", 3, 10)], ("human", "Otevřít"))


class PinOfAText(unittest.TestCase):
    def test_pin_of_a_text_leaves_a_control_with_its_number(self):  # feature 549, sftp
        en = ['[DIALOG 5]\n100,50,0,"Error"\n1,5,5,50,14,0,"Close"\n2,5,25,50,14,0,"SFTP"\n',
              '[STRINGTABLE 1]\n1,0,"SFTP"\n2,0,"SFTP"\n']
        cs = [t.replace(',0,"', ',1,"').replace("Close", "Zavřít") for t in en]
        with tempfile.TemporaryDirectory() as tmp:
            t = Path(tmp) / "m" / "lang"
            t.mkdir(parents=True)
            (t / "lang.rh").write_text("#define IDS_NAME 1\n#define IDS_OTHER 2\n", encoding="utf-8")
            (t / "lang.rc").write_text("", encoding="utf-8")
            out, _, _ = build(slt(*en), slt(*cs), module=SimpleNamespace(name="m", rh_path=t / "lang.rh"),
                              overrides={"IDS_NAME": "Klient", "IDS_OTHER": "Jiný"})
        self.assertEqual([[r.text for r in s.rows] for s in out.sections], [["Error", "Zavřít", "Jiný"], ["Klient", "Jiný"]])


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

    def test_popups_are_paired_by_identity(self):
        # codex #5: a stale translation whose popups are in another order.
        en = '[MENU 4]\n0,0,"Options"\n1,0,"a"\n0,0,"Options"\n2,0,"b"\n0,0,"Help"\n3,0,"c"\n'
        cs = '[MENU 4]\n0,1,"Stejné"\n1,1,"a"\n0,1,"Stejné"\n3,1,"c"\n0,1,"Jiné"\n2,1,"b"\n'
        found = self.rule()(slt(en).sections[0], slt(cs).sections[0])
        self.assertEqual(len(found), 1)
        self.assertIn("Help", found[0])

    def test_stale_popup_is_not_a_finding(self):
        # review 1 of 517 (M1): a disabled language not merged after a popup was removed.
        cs = CS_MENU
        en = EN_MENU.replace('0,0,"&View"\n', "")
        self.assertEqual(self.rule()(slt(en).sections[0], slt(cs).sections[0]), [])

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
            (tr / "czech" / "m.slt").write_bytes(b"\xff\xfe broken")
            self.assertEqual(menucheck.main(args), 1)  # codex #9: reported, not a traceback
            (tpl / "m.slt").unlink()
            self.assertEqual(menucheck.main(args), 2)


class MergeReportsRepeats(unittest.TestCase):
    def test_coverage_records_a_repeat(self):
        en = EN_MENU
        bad = CS_MENU.replace('"&Soubor"', '"&Nápověda"')
        _, _, cov = build(slt(en), slt(bad))
        self.assertEqual(len(cov.menu_repeats), 1)


class WordBeforeTheName(unittest.TestCase):
    """The article of the predecessor's name follows the new one (549)."""

    def test_french_and_hungarian(self):
        for old, new in (("d'Altap Salamander", "de Tandem Commander"), ("la fenêtre \\nd'Tandem Commander", "la fenêtre \\nde Tandem Commander"),
                         ("qu'Altap Salamander", "que Tandem Commander"), ("Az &Tandem Commander", "A &Tandem Commander"), ("\\naz Tandem Commander", "\\na Tandem Commander"),
                         ("elfoglalt az Altap Salamander", "elfoglalt a Tandem Commander")):
            self.assertEqual(rebrand(old), new)

    def test_other_words_stay(self):
        for text in ("d'archive", "až Tandem Commander", "Az archívum", "la d'une"):
            self.assertEqual(rebrand(text), text)


class Variables(unittest.TestCase):
    def test_a_name_of_the_program_is_not_translated(self):
        # Shipped for years (549): $(ProxyHuésped), $(NomOriginal)
        from translate.validate import check
        en = "You can use only $(ProxyHost) or $(Host) variables here."
        self.assertTrue(check(en, "Lze použít jen $(Host) nebo $(ProxyHost).").ok)
        self.assertFalse(check(en, "Sólo puede usar $(ProxyHuésped) o $(Huésped).").ok)


if __name__ == "__main__":
    unittest.main()
