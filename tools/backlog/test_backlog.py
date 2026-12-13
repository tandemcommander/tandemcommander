# SPDX-FileCopyrightText: 2026 Pavel Stupka
# SPDX-License-Identifier: GPL-2.0-or-later
"""Tests of tools/backlog/backlog.py (feature 242).

Run from the repository root:  python -m unittest tools/backlog/test_backlog.py -v

Every test works on a copy of fixtures/valid in a temporary folder.  The
seeded-defect cases (one per check rule, SC-004) are mutations of that copy,
listed in SEEDED below - each changes exactly one thing.
"""

import argparse
import contextlib
import io
import os
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import backlog  # noqa: E402

VALID = HERE / "fixtures" / "valid"
NOW = "2026-10-17T10:00:00"


def replace_once(path: Path, old: str, new: str) -> None:
    text = path.read_text(encoding="utf-8")
    assert text.count(old) >= 1, f"{old!r} not in {path}"
    path.write_text(text.replace(old, new, 1), encoding="utf-8", newline="\n")


def item(root: Path, slug: str) -> Path:
    return root / "backlog" / "items" / slug / "desc.md"


def overview(root: Path) -> Path:
    return root / "backlog" / "BACKLOG.md"


FTP = "ftp-per-server-encoding-flag"
DISK = "disk-map-context-menu-crash"


def _rename_folder(r):
    old = r / "backlog" / "items" / "help-footers-still-say-open-salamander"
    old.rename(old.with_name("Help_Footers"))


def _dup_row(r):
    p = overview(r)
    lines = p.read_text(encoding="utf-8").split("\n")
    i = next(k for k, ln in enumerate(lines) if f"items/{FTP}/" in ln)
    lines.insert(i + 1, lines[i])
    p.write_text("\n".join(lines), encoding="utf-8", newline="\n")


def _drop_row(r):
    p = overview(r)
    lines = [ln for ln in p.read_text(encoding="utf-8").split("\n") if "items/help-footers" not in ln]
    p.write_text("\n".join(lines), encoding="utf-8", newline="\n")


# rule-id -> mutation of a copy of the valid fixture
SEEDED = {
    "layout": lambda r: (r / "backlog" / "stray.txt").write_text("x", encoding="utf-8"),
    "slug": _rename_folder,
    "desc-missing": lambda r: (r / "backlog" / "items" / "empty-item").mkdir(),
    "header": lambda r: replace_once(item(r, FTP), "who: agent\n", ""),
    "value": lambda r: replace_once(item(r, FTP), "severity: 3", "severity: 11"),
    "required": lambda r: replace_once(item(r, FTP), "reason: -", "reason: because"),
    "feature-missing": lambda r: shutil.rmtree(r / "specs" / "243-example"),
    "body": lambda r: replace_once(item(r, FTP), "## Evidence\n", ""),
    "ref": lambda r: replace_once(item(r, FTP), "related: [archive-pack-refuses-a-long-folder-silently]", "related: [no-such-item]"),
    "cycle": lambda r: replace_once(item(r, FTP), "depends-on: []", f"depends-on: [{DISK}]"),
    "github": lambda r: (r / "backlog" / "items" / "ship-network-plugin" / "issue.md").unlink(),
    "orphan": _drop_row,
    "dangling": lambda r: replace_once(overview(r), "| Item | Area | Reason |\n|---|---|---|\n", "| Item | Area | Reason |\n|---|---|---|\n| [Ghost](items/ghost/desc.md) | tooling | - |\n"),
    "duplicate": _dup_row,
    "section": lambda r: replace_once(item(r, FTP), "status: open", "status: new"),
    "derived": lambda r: replace_once(overview(r), "| improvement | 3 | ftp |", "| improvement | 9 | ftp |"),
    "overview": lambda r: replace_once(overview(r), "## Parked\n", ""),
    "runs": lambda r: replace_once(r / "backlog" / "RUNS.md", "| nothing-to-do |", "| exploded |"),
    "navigation": lambda r: replace_once(overview(r), "Go to: ", "Goto: "),
    "analysis": lambda r: _analysis_item(r),
}

NAV = ("Go to: [In progress](#in-progress) (1) · [Next](#next) (2) · "
       "[Decisions for the maintainer](#decisions-for-the-maintainer) (1) · [Person steps](#person-steps) (1) · "
       "[Inbox](#inbox) (1) · [Parked](#parked) (1) · [Rejected](#rejected) (1) · [Legend](#legend)")


def _nav_duplicated(r):
    replace_once(overview(r), "Last triaged: 2026-10-17\n", f"Last triaged: 2026-10-17\n\n{NAV}\n")


def _nav_misplaced(r):
    replace_once(overview(r), f"\n{NAV}\n", "\n")
    replace_once(overview(r), "Last triaged: 2026-10-17\n", f"{NAV}\n\nLast triaged: 2026-10-17\n")


ANALYSIS_REPORT = "analysis_codex_x_2026_12_13.md"
ANALYSIS_LINE = f"Analysis: [Codex](../../../analysis/2026_12_13/{ANALYSIS_REPORT}) SEC-01"


def _analysis_report(r):
    folder = r / "analysis" / "2026_12_13"
    folder.mkdir(parents=True, exist_ok=True)
    (folder / ANALYSIS_REPORT).write_text("# report\n", encoding="utf-8")


def _analysis_item(r, line=ANALYSIS_LINE):
    replace_once(item(r, FTP), "source: leftover:224", "source: analysis:2026_12_13")
    replace_once(item(r, FTP), "## Evidence\n\n(to be written)\n", f"## Evidence\n\n{line}\n\n(to be written)\n")


def _analysis_no_line(r):
    _analysis_report(r)
    replace_once(item(r, FTP), "source: leftover:224", "source: analysis:2026_12_13")


def _analysis_cites_missing(r):
    _analysis_report(r)
    _analysis_item(r, ANALYSIS_LINE.replace(ANALYSIS_REPORT, "analysis_other_2026_12_13.md"))


def _analysis_other_day(r):
    _analysis_report(r)
    (r / "analysis" / "2026_12_14").mkdir()
    replace_once(item(r, FTP), "source: leftover:224", "source: analysis:2026_12_14")
    replace_once(item(r, FTP), "## Evidence\n\n(to be written)\n", f"## Evidence\n\n{ANALYSIS_LINE}\n\n(to be written)\n")


def _analysis_extended_missing(r):
    # an item of another source that an analysis extended cites a report that does not exist
    replace_once(item(r, FTP), "## Evidence\n\n(to be written)\n", f"## Evidence\n\n{ANALYSIS_LINE}\n\n(to be written)\n")


def _github_duplicate(r):
    replace_once(item(r, FTP), "source: leftover:224", "source: github#5")
    (r / "backlog" / "items" / FTP / "issue.md").write_text("number: 5\n", encoding="utf-8")


# further seeded defects: sub-rules of a rule (name -> (rule, mutation)),
# each one change; review-tool S15 showed these were not covered
SEEDED_MORE = {
    "github-duplicate": ("github", _github_duplicate),
    "updated-before-created": ("value", lambda r: replace_once(item(r, FTP), "updated: 2026-10-17", "updated: 2026-10-01")),
    "verified-format": ("value", lambda r: replace_once(item(r, FTP), "verified: -", "verified: yesterday")),
    "control-character": ("value", lambda r: replace_once(item(r, FTP), "title: FTP per-server", "title: FTP\tper-server")),
    "log-date-order": ("body", lambda r: replace_once(item(r, FTP), "(source leftover:224)\n", "(source leftover:224)\n- 2026-01-01 — earlier\n")),
    "title-line": ("body", lambda r: replace_once(item(r, FTP), "\n# FTP per-server encoding flag\n", "\n# Another title\n")),
    "steps-checklist": ("body", lambda r: replace_once(item(r, "release-0-1-10-person-checks"), "- [ ] (to be written)", "nothing yet")),
    "self-reference": ("ref", lambda r: replace_once(item(r, FTP), "related: [archive-pack-refuses-a-long-folder-silently]", f"related: [{FTP}]")),
    "rejected-dependency": ("ref", lambda r: replace_once(item(r, FTP), "depends-on: []", "depends-on: [b-2-systemic-comparison]")),
    "not-utf8": ("header", lambda r: item(r, FTP).write_bytes(item(r, FTP).read_text(encoding="utf-8").replace("FTP per-server", "Žluťoučký").encode("cp1250"))),
    "hand-written-row": ("overview", lambda r: replace_once(overview(r), "| Item | Area | Reason |\n|---|---|---|\n", "| Item | Area | Reason |\n|---|---|---|\n| a note by hand | - | - |\n")),
    "navigation-stale": ("navigation", lambda r: replace_once(overview(r), "[Inbox](#inbox) (1)", "[Inbox](#inbox) (7)")),
    "navigation-duplicated": ("navigation", _nav_duplicated),
    "navigation-misplaced": ("navigation", _nav_misplaced),
    "analysis-no-evidence-line": ("analysis", _analysis_no_line),
    "analysis-cites-missing-report": ("analysis", _analysis_cites_missing),
    "analysis-cites-another-day": ("analysis", _analysis_other_day),
    "analysis-extended-item-missing-report": ("analysis", _analysis_extended_missing),
    "analysis-malformed-date": ("value", lambda r: replace_once(item(r, FTP), "source: leftover:224", "source: analysis:2026-12-13")),
}


class Base(unittest.TestCase):
    def setUp(self):
        os.environ["TANDEM_BACKLOG_NOW"] = NOW
        self.tmp = Path(tempfile.mkdtemp(prefix="bl242-"))
        self.root = self.tmp / "repo"
        shutil.copytree(VALID, self.root)
        self.lock_dir = self.tmp / "lock"
        self.lock_dir.mkdir()

    def tearDown(self):
        os.environ.pop("TANDEM_BACKLOG_NOW", None)
        shutil.rmtree(self.tmp, ignore_errors=True)

    def run_tool(self, *args, stdin=None):
        buf = io.StringIO()
        saved = sys.stdin
        if stdin is not None:
            # a real text stream over bytes, as a pipe gives it (sys.stdin.buffer exists)
            sys.stdin = io.TextIOWrapper(io.BytesIO(stdin.encode("utf-8")), encoding="utf-8")
        try:
            with contextlib.redirect_stdout(buf), contextlib.redirect_stderr(io.StringIO()):
                code = backlog.main(["--root", str(self.root), "--lock-dir", str(self.lock_dir), *args])
        finally:
            sys.stdin = saved
        return code, buf.getvalue()

    def findings(self):
        return backlog.check(backlog.Backlog(self.root))

    def header(self, slug):
        return backlog.parse_item(self.root / "backlog" / "items" / slug).header

    def section_of(self, slug):
        return backlog.Backlog(self.root).ov.section_of(slug)


class CheckTests(Base):
    def test_valid_fixture_has_no_findings(self):
        self.assertEqual(self.findings(), [])
        code, out = self.run_tool("check")
        self.assertEqual(code, 0)
        self.assertIn("TOTAL: 0", out)

    def test_every_rule_is_detected(self):
        expected_rules = {
            "layout", "slug", "desc-missing", "header", "value", "required", "feature-missing",
            "body", "ref", "cycle", "github", "orphan", "dangling", "duplicate", "section",
            "derived", "overview", "runs", "navigation", "analysis",
        }
        self.assertEqual(set(SEEDED), expected_rules)
        for rule, mutate in SEEDED.items():
            with self.subTest(rule=rule):
                self.tearDown()
                self.setUp()
                mutate(self.root)
                rules = {f[2] for f in self.findings()}
                self.assertIn(rule, rules)
                code, out = self.run_tool("check")
                self.assertEqual(code, 1)
                self.assertIn(f": {rule}: ", out)

    def test_analysis_source_with_its_report_is_valid(self):
        _analysis_report(self.root)
        _analysis_item(self.root)
        self.assertEqual([f for f in self.findings() if f[2] in ("analysis", "value")], [])
        code, out = self.run_tool("check")
        self.assertEqual(code, 0, out)
        # an item of another source may carry the same line once the report exists
        replace_once(item(self.root, FTP), "source: analysis:2026_12_13", "source: leftover:224")
        code, out = self.run_tool("check")
        self.assertEqual(code, 0, out)

    def test_every_sub_rule_is_detected(self):
        for name, (rule, mutate) in SEEDED_MORE.items():
            with self.subTest(case=name):
                self.tearDown()
                self.setUp()
                mutate(self.root)
                self.assertIn(rule, {f[2] for f in self.findings()})

    def test_header_round_trip_is_byte_identical(self):
        for folder in (self.root / "backlog" / "items").iterdir():
            path = folder / "desc.md"
            it = backlog.parse_item(folder)
            self.assertTrue(it.ok, folder.name)
            self.assertEqual(backlog.render_item(it), path.read_text(encoding="utf-8"))

    def test_sync_is_idempotent(self):
        before = overview(self.root).read_text(encoding="utf-8")
        code, _ = self.run_tool("sync")
        self.assertEqual(code, 0)
        self.assertEqual(overview(self.root).read_text(encoding="utf-8"), before)

    def test_sync_restores_derived_cells(self):
        SEEDED["derived"](self.root)
        code, _ = self.run_tool("sync")
        self.assertEqual(code, 0)
        self.assertEqual(self.findings(), [])

    def test_navigation_line_in_fixture(self):
        lines = overview(self.root).read_text(encoding="utf-8").split("\n")
        h = backlog.first_section_line(lines)
        self.assertEqual(lines[h - 2], NAV)
        self.assertEqual(lines[h - 1], "")

    def test_sync_repairs_every_navigation_defect(self):
        cases = {"missing": SEEDED["navigation"]}
        cases.update({k: v[1] for k, v in SEEDED_MORE.items() if v[0] == "navigation"})
        before = overview(self.root).read_text(encoding="utf-8")
        for name, mutate in cases.items():
            with self.subTest(case=name):
                self.tearDown()
                self.setUp()
                mutate(self.root)
                self.assertEqual([f[2] for f in self.findings()], ["navigation"])
                code, out = self.run_tool("sync")
                self.assertEqual(code, 0, out)
                self.assertEqual(self.findings(), [])
                text = overview(self.root).read_text(encoding="utf-8")
                if name != "missing":  # a 'Goto:' line is prose to the tool and stays
                    self.assertEqual(text, before)
                self.assertEqual(text.count("Go to: "), 1)

    def test_navigation_counts_follow_changes(self):
        def nav():
            return next(ln for ln in overview(self.root).read_text(encoding="utf-8").split("\n") if ln.startswith("Go to: "))

        code, out = self.run_tool("new", "--title", "Counted item", "--type", "bug", "--severity", "5", "--area", "viewer")
        self.assertEqual(code, 0, out)
        self.assertIn("[Inbox](#inbox) (2)", nav())
        code, out = self.run_tool("move", "counted-item", "--section", "next", "--position", "1")
        self.assertEqual(code, 0, out)
        self.assertIn("[Next](#next) (3)", nav())
        self.assertIn("[Inbox](#inbox) (1)", nav())
        code, out = self.run_tool("remove", FTP, "--reason", "fixed by feature 230")
        self.assertEqual(code, 0, out)
        self.assertIn("[Next](#next) (2)", nav())
        self.assertEqual(self.findings(), [])

    def test_maintainer_text_starting_with_go_to_is_kept(self):
        replace_once(overview(self.root), "Last triaged:", "Go to: `RELEASE.md` for the release procedure.\n\nLast triaged:")
        self.assertEqual(self.findings(), [])
        code, out = self.run_tool("sync")
        self.assertEqual(code, 0, out)
        self.assertIn("Go to: `RELEASE.md` for the release procedure.", overview(self.root).read_text(encoding="utf-8"))
        self.assertEqual(self.findings(), [])

    def test_indented_copy_of_the_line_is_replaced(self):
        replace_once(overview(self.root), f"\n{NAV}\n", f"\n  {NAV}\n")
        self.assertEqual([f[2] for f in self.findings()], ["navigation"])
        self.assertEqual(self.run_tool("sync")[0], 0)
        self.assertEqual(self.findings(), [])

    def test_place_navigation_without_a_title(self):
        self.assertEqual(backlog.place_navigation(["## Next", "x"], "NAV"), ["NAV", "", "## Next", "x"])

    def test_heading_anchors(self):
        self.assertEqual(backlog.heading_anchor("Decisions for the maintainer"), "decisions-for-the-maintainer")
        self.assertEqual(backlog.heading_anchor("In progress"), "in-progress")
        self.assertEqual(backlog.heading_anchor("Q&A: what's next?"), "qa-whats-next")

    def test_sync_refuses_when_rows_and_items_differ(self):
        _drop_row(self.root)
        code, out = self.run_tool("sync")
        self.assertEqual(code, 1)
        self.assertIn("has no row", out)


class SlugTests(unittest.TestCase):
    def test_derivation(self):
        self.assertEqual(backlog.derive_slug("Žluťoučký kůň: test"), "zlutoucky-kun-test")
        self.assertEqual(backlog.derive_slug("  FTP -- per/server   flag!! "), "ftp-per-server-flag")
        self.assertEqual(backlog.derive_slug("!!!"), "")

    def test_long_title_cut_at_hyphen(self):
        slug = backlog.derive_slug("word " * 30)
        self.assertLessEqual(len(slug), backlog.SLUG_MAX)
        self.assertTrue(backlog.valid_slug(slug))
        self.assertFalse(slug.endswith("-"))
        self.assertTrue(all(part == "word" for part in slug.split("-")))


class NewAndListTests(Base):
    def test_new_goes_to_inbox(self):
        code, out = self.run_tool("new", "--title", "Ein neuer Fehler: Ä", "--type", "bug", "--severity", "5", "--area", "viewer")
        self.assertEqual(code, 0, out)
        self.assertEqual(out.split("\n")[0], "ein-neuer-fehler-a")
        self.assertEqual(self.section_of("ein-neuer-fehler-a")[0], "Inbox")
        h = self.header("ein-neuer-fehler-a")
        self.assertEqual((h["status"], h["source"], h["created"]), ("new", "manual", "2026-10-17"))

    def test_new_refuses_existing_slug(self):
        code, out = self.run_tool("new", "--title", "FTP per-server encoding flag", "--type", "bug", "--severity", "5", "--area", "ftp")
        self.assertEqual(code, 1)
        self.assertIn("already exists", out)
        self.assertIn(FTP, out)

    def test_new_refuses_title_without_slug(self):
        code, out = self.run_tool("new", "--title", "!!!", "--type", "bug", "--severity", "5", "--area", "ftp")
        self.assertEqual(code, 1)
        self.assertIn("pass --slug", out)

    def test_new_refuses_invalid_values_and_writes_nothing(self):
        code, out = self.run_tool("new", "--title", "Bad area", "--type", "bug", "--severity", "5", "--area", "nowhere")
        self.assertEqual(code, 1)
        self.assertFalse((self.root / "backlog" / "items" / "bad-area").exists())

    def test_list_order_and_filters(self):
        import json
        code, out = self.run_tool("list", "--json")
        self.assertEqual(code, 0)
        rows = json.loads(out)
        self.assertEqual([r["slug"] for r in rows][:3], ["archive-pack-refuses-a-long-folder-silently", DISK, FTP])
        code, out = self.run_tool("list", "--json", "--section", "next", "--min-severity", "5")
        self.assertEqual([r["slug"] for r in json.loads(out)], [DISK])


class MaintainTests(Base):
    def test_move_inbox_to_next_position(self):
        code, out = self.run_tool("move", "typed-path-with-a-pipe-brackets", "--section", "next", "--position", "2")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.section_of("typed-path-with-a-pipe-brackets"), ("Next", 1))
        self.assertEqual(self.header("typed-path-with-a-pipe-brackets")["status"], "open")
        self.assertIn(f"items/{FTP}/", [ln for ln in overview(self.root).read_text(encoding="utf-8").split("\n") if ln.startswith("| 3 |")][0])

    def test_move_to_parked_needs_reason(self):
        code, out = self.run_tool("move", FTP, "--section", "parked")
        self.assertEqual(code, 1)
        code, out = self.run_tool("move", FTP, "--section", "parked", "--reason", "not now")
        self.assertEqual(code, 0, out)
        h = self.header(FTP)
        self.assertEqual((h["status"], h["reason"]), ("parked", "not now"))

    def test_move_restores_orphan_row(self):
        # reference.md §6: an orphan item gets its row back by 'move'
        _drop_row(self.root)
        self.assertIn("orphan", {f[2] for f in self.findings()})
        code, out = self.run_tool("move", "help-footers-still-say-open-salamander", "--section", "parked",
                                  "--reason", "cosmetic, one mechanical pass when wanted")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.findings(), [])

    def test_move_to_in_progress_refused(self):
        code, out = self.run_tool("move", FTP, "--section", "in progress")
        self.assertEqual(code, 1)
        self.assertIn("start", out)

    def test_reopen_rejected_needs_reason_and_clears_it(self):
        slug = "b-2-systemic-comparison"
        code, _ = self.run_tool("move", slug, "--section", "next")
        self.assertEqual(code, 1)
        code, out = self.run_tool("move", slug, "--section", "next", "--reason", "new evidence")
        self.assertEqual(code, 0, out)
        h = self.header(slug)
        self.assertEqual((h["status"], h["reason"]), ("open", "-"))
        self.assertIn("reopened: new evidence", item(self.root, slug).read_text(encoding="utf-8"))

    def test_block_unblock(self):
        self.assertEqual(self.run_tool("block", FTP, "--reason", "waiting")[0], 0)
        self.assertEqual(self.header(FTP)["status"], "blocked")
        self.assertEqual(self.run_tool("unblock", FTP)[0], 0)
        h = self.header(FTP)
        self.assertEqual((h["status"], h["reason"]), ("open", "-"))

    def test_set_refuses_status_and_bad_values(self):
        self.assertEqual(self.run_tool("set", FTP, "status=open")[0], 1)
        self.assertEqual(self.run_tool("set", FTP, "severity=12")[0], 1)
        self.assertEqual(self.header(FTP)["severity"], "3")

    def test_set_title_keeps_slug(self):
        code, out = self.run_tool("set", FTP, "title=FTP encoding per server", "severity=4")
        self.assertEqual(code, 0, out)
        text = item(self.root, FTP).read_text(encoding="utf-8")
        self.assertIn("\n# FTP encoding per server\n", text)
        self.assertIn("title: FTP encoding per server", text)
        self.assertEqual(self.findings(), [])

    def test_set_type_relocates_row(self):
        code, out = self.run_tool("set", "ship-network-plugin", "type=feature")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.section_of("ship-network-plugin")[0], "Next")

    def test_verify_and_log(self):
        self.assertEqual(self.run_tool("verify", FTP, "--commit", "abcdef1", "--note", "still there")[0], 0)
        self.assertEqual(self.header(FTP)["verified"], "2026-10-17 abcdef1")
        self.assertEqual(self.run_tool("log", FTP, "a note")[0], 0)
        self.assertIn("- 2026-10-17 — a note", item(self.root, FTP).read_text(encoding="utf-8"))


class RunTests(Base):
    def test_next_skips_ineligible(self):
        code, out = self.run_tool("next")
        self.assertEqual(code, 0)
        self.assertIn(f"skipped: {DISK}: status blocked", out)
        self.assertTrue(out.strip().endswith(FTP))

    def test_next_depends_on_unmet(self):
        self.run_tool("unblock", DISK)
        code, out = self.run_tool("next")
        self.assertIn(f"skipped: {DISK}: depends-on {FTP}", out)

    def test_next_except_leaves_the_running_item_out(self):
        # 371: on main the item a run works on is still an open row; the app asks what runs next
        code, out = self.run_tool("next", "--except", FTP)
        self.assertEqual(code, 0, out)
        self.assertIn(f"skipped: {DISK}: status blocked", out)
        self.assertNotIn(FTP, out)
        code, out = self.run_tool("next", "--except", FTP, "--json")
        data = json.loads(out)
        self.assertNotEqual(data["slug"], FTP)
        self.assertNotIn(FTP, [s["slug"] for s in data["skipped"]])
        # an unknown slug changes nothing
        self.assertEqual(self.run_tool("next", "--except", "no-such-item")[1], self.run_tool("next")[1])
        # with --slug the option is refused
        code, out = self.run_tool("next", "--slug", FTP, "--except", DISK)
        self.assertEqual(code, 1)
        self.assertIn("--except is for the search without --slug", out)

    def test_next_nothing_to_do_and_ineligible_slug(self):
        self.run_tool("block", FTP, "--reason", "x")
        code, out = self.run_tool("next")
        self.assertEqual((code, out.strip().split("\n")[-1]), (0, "nothing-to-do"))
        self.assertEqual(self.run_tool("next", "--slug", "ship-network-plugin")[0], 1)

    def test_start_and_remove(self):
        (self.root / "specs" / "244-ftp").mkdir()
        code, out = self.run_tool("start", FTP, "--feature", "244")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.section_of(FTP)[0], "In progress")
        self.assertEqual(self.run_tool("remove", FTP, "--feature", "245")[0], 1)
        code, out = self.run_tool("remove", FTP, "--feature", "244")
        self.assertEqual(code, 0, out)
        self.assertFalse((self.root / "backlog" / "items" / FTP).exists())
        self.assertEqual(self.header(DISK)["depends-on"], [])
        self.assertIn(f"dependency {FTP} done in feature 244", item(self.root, DISK).read_text(encoding="utf-8"))
        self.assertEqual(self.findings(), [])

    def test_run_log(self):
        code, out = self.run_tool("run-log", "--outcome", "closed", "--slug", FTP, "--feature", "244", "--branch", "244-x", "--inbox", "2")
        self.assertEqual(code, 0, out)
        self.assertIn("| 2026-10-17 10:00 | ftp-per-server-encoding-flag | closed | 244 | 244-x | 2 | - | - |",
                      (self.root / "backlog" / "RUNS.md").read_text(encoding="utf-8"))
        self.assertEqual(self.run_tool("run-log", "--outcome", "exploded")[0], 1)

    def test_lock(self):
        self.assertEqual(self.run_tool("lock", "status")[1].strip(), "free")
        self.assertEqual(self.run_tool("lock", "acquire", "--slug", FTP, "--branch", "244-x")[0], 0)
        code, out = self.run_tool("lock", "acquire", "--slug", "other")
        self.assertEqual(code, 1)
        self.assertIn(FTP, out)
        self.assertNotIn("STALE", out)
        os.environ["TANDEM_BACKLOG_NOW"] = "2026-10-18T11:00:00"
        self.assertIn("STALE", self.run_tool("lock", "status")[1])
        self.assertEqual(self.run_tool("lock", "release", "--slug", "other")[0], 1)
        self.assertEqual(self.run_tool("lock", "release", "--slug", FTP)[0], 0)
        self.assertEqual(self.run_tool("lock", "acquire")[0], 0)
        self.assertEqual(self.run_tool("lock", "release", "--force")[0], 0)
        self.assertEqual(self.run_tool("lock", "release", "--force")[0], 1)


class ReviewFixTests(Base):
    """Behaviour asked for by specs/242-backlog-system/review-tool.md (finding ids in the names)."""

    def test_m2_hand_written_row_kept_and_sync_refuses(self):
        SEEDED_MORE["hand-written-row"][1](self.root)
        self.assertEqual(self.run_tool("log", FTP, "touch")[0], 1)  # check after the change reports the row
        self.assertIn("| a note by hand | - | - |", overview(self.root).read_text(encoding="utf-8"))
        before = overview(self.root).stat().st_mtime_ns
        code, out = self.run_tool("sync")
        self.assertEqual(code, 1)
        self.assertTrue(out.startswith("refused:"), out)
        self.assertIn("row without an item link", out)
        self.assertEqual(overview(self.root).stat().st_mtime_ns, before)
        self.assertIn("| a note by hand | - | - |", overview(self.root).read_text(encoding="utf-8"))

    def test_s1_title_quoting_a_link_does_not_take_the_row(self):
        code, out = self.run_tool("new", "--title", f"Duplicate of (items/{FTP}/desc.md) here", "--slug", "quoting-a-link",
                                  "--type", "tech-debt", "--severity", "1", "--area", "tooling")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.run_tool("log", DISK, "touch")[0], 0)
        self.assertEqual(self.findings(), [])
        self.assertEqual(self.section_of("quoting-a-link")[0], "Inbox")

    def test_s2_line_breaks_refused_nothing_written(self):
        before = item(self.root, FTP).read_text(encoding="utf-8")
        self.assertEqual(self.run_tool("block", FTP, "--reason", "waiting\nsecond line")[0], 1)
        self.assertEqual(self.run_tool("set", FTP, "title=Two\nlines")[0], 1)
        self.assertEqual(item(self.root, FTP).read_text(encoding="utf-8"), before)
        code, _ = self.run_tool("new", "--title", "Two\nlines", "--type", "bug", "--severity", "1", "--area", "tooling")
        self.assertEqual(code, 1)
        self.assertFalse((self.root / "backlog" / "items" / "two-lines").exists())

    def test_s5_not_utf8_is_a_finding_not_a_crash(self):
        SEEDED_MORE["not-utf8"][1](self.root)
        code, out = self.run_tool("check")
        self.assertEqual(code, 1)
        self.assertIn("not valid UTF-8", out)
        self.assertIn("TOTAL:", out)

    def test_s6_headings_in_a_fence_are_text(self):
        replace_once(item(self.root, FTP), "## Expected\n", "```\n## Log\n- 2026-01-01 — quoted\n```\n\n## Expected\n")
        self.assertEqual(self.findings(), [])
        self.assertEqual(self.run_tool("log", FTP, "where does this go")[0], 0)
        text = item(self.root, FTP).read_text(encoding="utf-8")
        self.assertTrue(text.rstrip().endswith("— where does this go"))

    def test_s8_move_never_unblocks(self):
        code, out = self.run_tool("move", DISK, "--section", "next", "--position", "2", "--reason", "server available")
        self.assertEqual(code, 0, out)
        h = self.header(DISK)
        self.assertEqual((h["status"], h["reason"]), ("blocked", "needs a real mouse"))
        self.assertIn("still blocked: needs a real mouse", item(self.root, DISK).read_text(encoding="utf-8"))

    def test_s9_leaving_rejected_needs_a_reason_also_to_inbox(self):
        code, out = self.run_tool("move", "b-2-systemic-comparison", "--section", "inbox")
        self.assertEqual(code, 1)
        code, out = self.run_tool("move", "b-2-systemic-comparison", "--section", "inbox", "--reason", "new evidence")
        self.assertEqual(code, 0, out)
        text = item(self.root, "b-2-systemic-comparison").read_text(encoding="utf-8")
        self.assertIn("reopened: new evidence", text)
        self.assertNotIn("None", text)

    def test_s12_lock_update_records_the_branch(self):
        self.run_tool("lock", "acquire", "--slug", FTP)
        self.assertEqual(self.run_tool("lock", "update", "--slug", "other", "--branch", "x")[0], 1)
        self.assertEqual(self.run_tool("lock", "update", "--slug", FTP, "--branch", "244-ftp")[0], 0)
        self.assertIn("branch 244-ftp", self.run_tool("lock", "status")[1])

    def test_s14_close_without_a_feature(self):
        self.assertEqual(self.run_tool("remove", FTP)[0], 1)  # neither --feature nor --reason
        self.assertEqual(self.run_tool("remove", FTP, "--feature", "244", "--reason", "x")[0], 1)
        self.assertEqual(self.run_tool("remove", "archive-pack-refuses-a-long-folder-silently", "--reason", "x")[0], 1)
        code, out = self.run_tool("remove", FTP, "--reason", "fixed by feature 230")
        self.assertEqual(code, 0, out)
        self.assertFalse((self.root / "backlog" / "items" / FTP).exists())
        self.assertIn(f"dependency {FTP} closed: fixed by feature 230", item(self.root, DISK).read_text(encoding="utf-8"))
        self.assertEqual(self.findings(), [])

    def test_remove_cleans_related_too(self):
        code, out = self.run_tool("remove", "archive-pack-refuses-a-long-folder-silently", "--feature", "243")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.header(FTP)["related"], [])
        self.assertIn("related item archive-pack-refuses-a-long-folder-silently done in feature 243",
                      item(self.root, FTP).read_text(encoding="utf-8"))

    def test_n8_remove_with_a_read_only_file(self):
        note = self.root / "backlog" / "items" / DISK / "evidence" / "note.txt"
        os.chmod(note, 0o444)
        self.run_tool("unblock", DISK)
        self.run_tool("block", DISK, "--reason", "x")
        code, out = self.run_tool("remove", DISK, "--reason", "obsolete")
        self.assertEqual(code, 0, out)
        self.assertFalse(note.parent.parent.exists())

    def test_start_refuses_an_ineligible_item(self):
        self.assertEqual(self.run_tool("start", DISK, "--feature", "250")[0], 1)
        self.assertEqual(self.header(DISK)["status"], "blocked")

    def test_sync_refuses_duplicates(self):
        _dup_row(self.root)
        before = overview(self.root).stat().st_mtime_ns
        code, out = self.run_tool("sync")
        self.assertEqual(code, 1)
        self.assertTrue(out.startswith("refused:"), out)
        self.assertIn("more than once", out)
        self.assertEqual(overview(self.root).stat().st_mtime_ns, before)

    def test_decision_with_who_person_stays_in_decisions(self):
        code, out = self.run_tool("set", "ship-network-plugin", "who=person")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.section_of("ship-network-plugin")[0], "Decisions for the maintainer")

    def test_inbox_is_sorted_by_created(self):
        os.environ["TANDEM_BACKLOG_NOW"] = "2026-10-01T09:00:00"
        self.run_tool("new", "--title", "Older item", "--type", "bug", "--severity", "1", "--area", "tooling")
        text = overview(self.root).read_text(encoding="utf-8")
        older = text.index("items/older-item/")
        newer = text.index("items/typed-path-with-a-pipe-brackets/")
        self.assertLess(older, newer)

    def test_n5_next_unknown_slug_json(self):
        import json
        code, out = self.run_tool("next", "--slug", "no-such-item", "--json")
        self.assertEqual(code, 1)
        self.assertEqual(json.loads(out)["refused"], "no-such-item")

    def test_n6_validated_before_writing(self):
        before = item(self.root, FTP).read_text(encoding="utf-8")
        self.assertEqual(self.run_tool("verify", FTP, "--commit", "ABCDEF1")[0], 1)
        self.assertEqual(self.run_tool("set", FTP, "depends-on=b-2-systemic-comparison")[0], 1)
        self.assertEqual(self.run_tool("set", FTP, f"depends-on={DISK}")[0], 1)  # DISK depends on FTP: a cycle
        self.assertEqual(item(self.root, FTP).read_text(encoding="utf-8"), before)

    def test_n6_type_change_adds_its_sections(self):
        code, out = self.run_tool("set", FTP, "type=decision")
        self.assertEqual(code, 0, out)
        self.assertIn("## Question", item(self.root, FTP).read_text(encoding="utf-8"))
        self.assertEqual(self.section_of(FTP)[0], "Decisions for the maintainer")
        self.assertEqual(self.findings(), [])

    def test_list_needs_and_related_to(self):
        import json
        code, out = self.run_tool("list", "--needs", FTP, "--json")
        self.assertEqual([r["slug"] for r in json.loads(out)], [DISK])
        code, out = self.run_tool("list", "--related-to", "archive-pack-refuses-a-long-folder-silently", "--json")
        self.assertEqual([r["slug"] for r in json.loads(out)], [FTP])

    def test_position_below_one_refused(self):
        self.assertEqual(self.run_tool("move", "typed-path-with-a-pipe-brackets", "--section", "next", "--position", "0")[0], 1)

    def test_person_step_needs_who_person(self):
        code, out = self.run_tool("new", "--title", "A check by hand", "--type", "person-step", "--who", "agent",
                                  "--severity", "2", "--area", "tooling")
        self.assertEqual(code, 1)
        self.assertIn("who: person", out)

    def test_n9_title_ending_in_backslash(self):
        code, out = self.run_tool("new", "--title", "Ends with a backslash \\", "--slug", "ends-with-backslash",
                                  "--type", "bug", "--severity", "1", "--area", "tooling")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.findings(), [])
        self.assertEqual(self.section_of("ends-with-backslash")[0], "Inbox")


class ImportGithubTests(Base):
    def setUp(self):
        super().setUp()
        self.calls = []
        self.saved = backlog.fetch_json

        def fake(url):
            self.calls.append(url)
            if url.endswith("/issues/9"):
                return {"number": 9, "title": "Crash on F5 é", "body": "First para.\r\n\r\nSecond.",
                        "html_url": "https://github.com/x/9", "user": {"login": "rep"},
                        "created_at": "2026-10-10T08:00:00Z", "comments": 2}
            if "/issues/9/comments" in url:
                return [{"user": {"login": "a"}, "created_at": "2026-10-11T00:00:00Z", "body": "c1"},
                        {"user": {"login": "b"}, "created_at": "2026-10-12T00:00:00Z", "body": "c2"}]
            if url.endswith("/issues/10"):
                return {"number": 10, "title": "Many comments", "body": "## Describe the bug\nCopy crashes.\n\nMore.",
                        "html_url": "https://github.com/x/10", "user": {"login": "rep"},
                        "created_at": "2026-10-10T08:00:00Z", "comments": 105}
            if "/issues/10/comments" in url:
                page = int(url.rsplit("page=", 1)[1])
                n = 100 if page == 1 else 5 if page == 2 else 0
                return [{"user": {"login": f"u{page}-{i}"}, "created_at": "2026-10-11T00:00:00Z", "body": f"p{page}c{i}"}
                        for i in range(n)]
            if url.endswith("/issues/11"):
                return {"number": 11, "title": "Count differs", "body": "x", "html_url": "u", "comments": 3}
            if "/issues/11/comments" in url:
                return [{"user": {"login": "a"}, "body": "only one"}]
            raise backlog.urllib.error.URLError("offline")

        backlog.fetch_json = fake

    def tearDown(self):
        backlog.fetch_json = self.saved
        super().tearDown()

    def test_import_creates_item_with_issue_text(self):
        code, out = self.run_tool("import-github", "9", "--area", "file-ops")
        self.assertEqual(code, 0, out)
        slug = out.split("\n")[0]
        folder = self.root / "backlog" / "items" / slug
        issue = (folder / "issue.md").read_text(encoding="utf-8")
        self.assertTrue(issue.startswith("number: 9\n"))
        self.assertIn("First para.\n\nSecond.", issue)
        self.assertIn("### b, 2026-10-12", issue)
        self.assertTrue((folder / "reply.md").read_text(encoding="utf-8").startswith("state: not-sent"))
        h = self.header(slug)
        self.assertEqual((h["source"], h["status"], h["title"]), ("github#9", "new", "Crash on F5 é"))
        self.assertEqual(self.findings(), [])

    def test_all_comment_pages_and_heading_body(self):
        code, out = self.run_tool("import-github", "10", "--area", "file-ops")
        self.assertEqual(code, 0, out)
        slug = out.split("\n")[0]
        issue = (self.root / "backlog" / "items" / slug / "issue.md").read_text(encoding="utf-8")
        self.assertIn("p2c4", issue)
        self.assertEqual(issue.count("\n### "), 105)
        self.assertIn("> Copy crashes.", item(self.root, slug).read_text(encoding="utf-8"))
        self.assertEqual(self.findings(), [])

    def test_comment_count_mismatch_refused(self):
        code, out = self.run_tool("import-github", "11", "--area", "file-ops")
        self.assertEqual(code, 1)
        self.assertIn("comments", out)
        self.assertFalse((self.root / "backlog" / "items" / "count-differs").exists())

    def test_second_import_refused(self):
        self.run_tool("import-github", "9", "--area", "file-ops")
        code, out = self.run_tool("import-github", "9", "--area", "file-ops")
        self.assertEqual(code, 1)
        self.assertIn("already imported", out)

    def test_already_imported_via_fixture(self):
        code, out = self.run_tool("import-github", "5", "--area", "file-ops")
        self.assertEqual(code, 1)
        self.assertIn("ship-network-plugin", out)

    def test_network_error_writes_nothing(self):
        before = sorted(p.name for p in (self.root / "backlog" / "items").iterdir())
        code, out = self.run_tool("import-github", "77", "--area", "file-ops")
        self.assertEqual(code, 1)
        self.assertIn("cannot read issue", out)
        self.assertEqual(sorted(p.name for p in (self.root / "backlog" / "items").iterdir()), before)


def _issue(num, title, labels, comments=0, **extra):
    return {"number": num, "title": title, "body": f"Body of {num}.", "html_url": f"https://github.com/x/{num}",
            "user": {"login": "rep"}, "created_at": "2026-10-10T08:00:00Z", "comments": comments,
            "labels": [{"name": n} for n in labels], **extra}


class ImportLabelledTests(Base):
    LIST = [
        _issue(25, "Paste fails in a folder with an exclamation mark", ["bug", "ai backlog"]),
        _issue(5, "Already in the backlog", ["bug", "ai backlog"]),
        _issue(20, "A pull request", ["ai backlog"], pull_request={}),
        _issue(21, "Fixed already", ["bug", "ai backlog", "fixed"]),
        _issue(22, "Paste fails in a folder with an exclamation mark", ["bug", "ai backlog"], comments=1),
        _issue(23, "Compare folders by content", ["enhancement", "ai backlog"]),
        _issue(24, "Explain the plug-in list", ["documentation", "ai backlog"]),
    ]

    def setUp(self):
        super().setUp()
        self.calls = []
        self.saved = backlog.fetch_json

        def fake(url):
            self.calls.append(url)
            if "/issues?" in url:
                return list(self.LIST) if url.endswith("page=1") else []
            if "/issues/22/comments" in url:
                return [{"user": {"login": "a"}, "created_at": "2026-10-11T00:00:00Z", "body": "me too"}]
            if url.endswith("/issues/23"):
                return self.LIST[5]
            raise backlog.urllib.error.URLError("offline")

        backlog.fetch_json = fake

    def tearDown(self):
        backlog.fetch_json = self.saved
        super().tearDown()

    def items(self):
        return sorted(p.name for p in (self.root / "backlog" / "items").iterdir())

    def test_list_request_is_open_issues_with_the_label(self):
        self.run_tool("import-github", "--label", "ai backlog", "--dry-run")
        self.assertIn("/issues?state=open&labels=ai%20backlog&per_page=100&page=1", self.calls[0])

    def test_dry_run_writes_nothing(self):
        before = self.items()
        code, out = self.run_tool("import-github", "--label", "ai backlog", "--dry-run")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.items(), before)
        self.assertIn("would import #23 [enhancement, ai backlog] as feature, panels-ui", out)
        self.assertIn("would import #24 [documentation, ai backlog] as improvement, help-docs", out)
        self.assertIn("skipped #5: already imported as 'ship-network-plugin'", out)
        self.assertTrue(out.rstrip().endswith("would import 4, skipped 3, failed 0"))

    def test_import_skips_and_types_from_labels(self):
        code, out = self.run_tool("import-github", "--label", "ai backlog")
        self.assertEqual(code, 1, out)  # #25 has the title of #22: its slug exists
        self.assertIn("skipped #20: a pull request", out)
        self.assertIn("skipped #21: labelled fixed", out)
        self.assertIn("failed #25: item 'paste-fails-in-a-folder-with-an-exclamation-mark' already exists", out)
        self.assertIn("imported 3, skipped 3, failed 1", out)
        got = {ln.split()[1]: ln.split()[2] for ln in out.split("\n") if ln.startswith("imported #")}
        self.assertEqual(sorted(got), ["#22", "#23", "#24"])
        h = {n: self.header(s) for n, s in got.items()}
        self.assertEqual((h["#22"]["type"], h["#22"]["area"], h["#22"]["source"], h["#22"]["status"]),
                         ("bug", "panels-ui", "github#22", "new"))
        self.assertEqual((h["#23"]["type"], h["#24"]["type"], h["#24"]["area"]), ("feature", "improvement", "help-docs"))
        issue = (self.root / "backlog" / "items" / got["#22"] / "issue.md").read_text(encoding="utf-8")
        self.assertIn("\nlabels: bug, ai backlog\n", issue)
        self.assertIn("me too", issue)
        self.assertEqual(self.findings(), [])
        code, out = self.run_tool("import-github", "--label", "ai backlog", "--dry-run")
        self.assertIn("skipped #22: already imported as", out)

    def test_issue_removed_earlier_is_not_imported_again(self):
        if not shutil.which("git"):
            self.skipTest("git not installed")
        import subprocess

        def g(*a):
            subprocess.run(["git", "-C", str(self.root), "-c", "user.name=t", "-c", "user.email=t@t", *a],
                           check=True, capture_output=True)
        g("init", "-q")
        g("add", "-A")
        g("commit", "-q", "-m", "fixture")
        code, out = self.run_tool("import-github", "23", "--area", "panels-ui")
        self.assertEqual(code, 0, out)
        slug = out.split("\n")[0]
        g("add", "-A")
        g("commit", "-q", "-m", "import")
        code, out = self.run_tool("remove", slug, "--reason", "fixed by feature 244; maintainer 2026-10-17")
        self.assertEqual(code, 0, out)
        g("add", "-A")
        g("commit", "-q", "-m", "closed")
        code, out = self.run_tool("import-github", "--label", "ai backlog", "--dry-run")
        self.assertRegex(out, r"skipped #23: imported before; its item left the backlog \(commit [0-9a-f]{7,}\)")

    def test_repository_without_commits_has_no_history(self):
        if not shutil.which("git"):
            self.skipTest("git not installed")
        import subprocess
        subprocess.run(["git", "-C", str(self.root), "init", "-q"], check=True, capture_output=True)
        code, out = self.run_tool("import-github", "--label", "ai backlog", "--dry-run")
        self.assertEqual(code, 0, out)
        self.assertIn("would import #23", out)

    def test_broken_read_of_one_issue_fails_only_that_issue(self):
        fake = backlog.fetch_json

        def broken(url):
            if "/issues/22/comments" in url:
                raise backlog.http.client.IncompleteRead(b"")
            return fake(url)

        backlog.fetch_json = broken
        code, out = self.run_tool("import-github", "--label", "ai backlog")
        self.assertEqual(code, 1, out)
        self.assertIn("failed #22: cannot read the comments of issue #22", out)
        self.assertIn("imported #23 ", out)
        self.assertIn("imported 3, skipped 3, failed 1", out)  # #25 takes the slug #22 did not
        self.assertEqual(self.findings(), [])

    def test_invalid_values_refused_before_github_is_asked(self):
        for args in (["--area", "bogus"], ["--severity", "42"]):
            code, out = self.run_tool("import-github", "--label", "ai backlog", "--dry-run", *args)
            self.assertEqual(code, 1, args)
            self.assertTrue(out.startswith("refused: invalid values"), out)
        self.assertEqual(self.calls, [])

    def test_single_number_takes_type_from_labels(self):
        code, out = self.run_tool("import-github", "23", "--area", "panels-ui")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.header(out.split("\n")[0])["type"], "feature")

    def test_argument_combinations_refused(self):
        for args in (["import-github", "--area", "panels-ui"],
                     ["import-github", "23", "--label", "ai backlog"],
                     ["import-github", "23"],
                     ["import-github", "23", "--area", "panels-ui", "--dry-run"],
                     ["import-github", "--label", "ai backlog", "--slug", "x"]):
            code, out = self.run_tool(*args)
            self.assertEqual(code, 1, args)
            self.assertTrue(out.startswith("refused:"), out)
        self.assertEqual(self.calls, [])

    def test_list_error_writes_nothing(self):
        backlog.fetch_json = lambda url: (_ for _ in ()).throw(backlog.urllib.error.URLError("offline"))
        before = self.items()
        code, out = self.run_tool("import-github", "--label", "ai backlog")
        self.assertEqual(code, 1)
        self.assertIn("cannot list the issues labelled 'ai backlog'", out)
        self.assertEqual(self.items(), before)


# ---------------------------------------------------------------------------
# Feature 344: read commands with JSON, --ref, --input-json, --json results,
# reorder, set --position, body, step, decide, reply
# (specs/344-backlog-web-app/contracts/backlog-cli-additions.md)

import hashlib  # noqa: E402
import json  # noqa: E402

PERSON = "release-0-1-10-person-checks"
DECISION = "ship-network-plugin"
INBOX = "typed-path-with-a-pipe-brackets"
ARCHIVE = "archive-pack-refuses-a-long-folder-silently"
RESULT_KEYS = ["ok", "refused", "slugs", "section", "position", "notices", "findings", "written"]
# the text a web app sends: shell syntax, quotes, backslashes, Czech letters, many lines
NASTY = ("Backticks `rm -rf /` and $(rm -rf x) and ${HOME} and 'single' \"double\" quotes;\n"
         "back\\slash \\\\server\\share\\ and a tab\there; Žluťoučký kůň úpěl ďábelské ódy.\n"
         "    indented code line\n"
         "> a quote | with a pipe [and brackets](not/a/link)\n")


def tree_bytes(root: Path) -> dict:
    return {p.relative_to(root).as_posix(): p.read_bytes() for p in root.rglob("*")
            if p.is_file() and ".git" not in p.relative_to(root).parts}


def changed_paths(before: dict, after: dict) -> set:
    return {k for k in set(before) | set(after) if before.get(k) != after.get(k)}


class F344(Base):
    def run_json(self, *args, stdin=None):
        code, out = self.run_tool(*args, stdin=stdin)
        try:
            return code, json.loads(out)
        except ValueError:
            self.fail(f"not one JSON object (exit {code}): {out!r}")

    def assert_result(self, obj):
        self.assertEqual(list(obj), RESULT_KEYS)


class BoardJsonTests(F344):
    def test_board_sections_rows_and_revision(self):
        code, b = self.run_json("board", "--json")
        self.assertEqual(code, 0)
        self.assertEqual(b["revision"], hashlib.sha256(overview(self.root).read_bytes()).hexdigest())
        self.assertEqual(b["last_triaged"], "2026-10-17")
        self.assertEqual([s["name"] for s in b["sections"]], backlog.SECTIONS)
        self.assertEqual([s["ordered"] for s in b["sections"]], [True, True, True, True, False, False, False])
        nxt = b["sections"][1]["rows"]
        self.assertEqual([(r["position"], r["slug"]) for r in nxt], [(1, DISK), (2, FTP)])
        self.assertEqual(nxt[0]["title"], "Disk Map context menu crash")
        self.assertIs(type(nxt[0]["severity"]), int)
        self.assertEqual(nxt[0]["severity"], 8)
        self.assertEqual(nxt[0]["depends-on"], [FTP])
        self.assertIsNone(nxt[1]["verified"])
        self.assertIsNone(nxt[1]["reason"])
        inbox = b["sections"][4]["rows"]
        self.assertEqual(inbox[0]["title"], "Typed path with a | pipe [brackets]")
        self.assertIsNone(inbox[0]["position"])
        self.assertEqual(b["unreadable"], [])
        self.assertNotIn("body", nxt[0])

    def test_note_rows_and_unreadable_items(self):
        SEEDED_MORE["hand-written-row"][1](self.root)
        SEEDED["header"](self.root)  # FTP loses 'who'
        code, b = self.run_json("board", "--json")
        self.assertEqual(code, 0)
        self.assertEqual(b["sections"][5]["rows"][0], {"note": "| a note by hand | - | - |"})  # Parked, file order
        self.assertEqual([u["slug"] for u in b["unreadable"]], [FTP])
        self.assertEqual(b["unreadable"][0]["path"], f"backlog/items/{FTP}/desc.md")
        self.assertIn("missing keys", b["unreadable"][0]["finding"])
        row = b["sections"][1]["rows"][1]
        self.assertEqual((row["position"], row["slug"], row["title"]), (2, FTP, None))

    def test_with_body_adds_body_and_issue(self):
        code, b = self.run_json("board", "--json", "--with-body")
        self.assertEqual(code, 0)
        rows = {r["slug"]: r for s in b["sections"] for r in s["rows"]}
        text = item(self.root, FTP).read_text(encoding="utf-8")
        self.assertEqual(rows[FTP]["body"], text.split("\n---\n", 1)[1])
        self.assertIsNone(rows[FTP]["issue"])
        issue = (self.root / "backlog" / "items" / DECISION / "issue.md").read_text(encoding="utf-8")
        self.assertEqual(rows[DECISION]["issue"], issue)

    def test_board_text(self):
        code, out = self.run_tool("board")
        self.assertEqual(code, 0)
        self.assertIn(FTP, out)


class ShowJsonTests(F344):
    def test_every_field(self):
        code, s = self.run_json("show", FTP, "--json")
        self.assertEqual(code, 0)
        self.assertEqual(s["slug"], FTP)
        self.assertEqual(s["revision"], hashlib.sha256(item(self.root, FTP).read_bytes()).hexdigest())
        for key in backlog.HEADER_KEYS:
            self.assertIn(key, s)
        self.assertEqual((s["severity"], s["verified"], s["effort"], s["feature"], s["reason"]), (3, None, None, None, None))
        self.assertEqual((s["related"], s["depends-on"]), ([ARCHIVE], []))
        self.assertEqual((s["section"], s["position"]), ("Next", 2))
        self.assertEqual([b["name"] for b in s["body"]], ["Problem", "Evidence", "Expected", "Log"])
        self.assertEqual(s["body"][0]["markdown"], "(to be written)")
        self.assertEqual(s["log"], [{"date": "2026-10-17", "text": "created (source leftover:224)"},
                                    {"date": "2026-10-17", "text": "moved to Next"}])
        self.assertEqual((s["steps"], s["options"]), ([], []))
        self.assertEqual(s["files"], {"issue": None, "reply": None, "evidence": [], "attachments": []})
        self.assertEqual(s["dependents"], [DISK])
        self.assertEqual(s["findings"], [])
        self.assertEqual(s["eligibility"], {"eligible": True, "reason": None})

    def test_files_eligibility_and_steps(self):
        s = self.run_json("show", DISK, "--json")[1]
        self.assertEqual(s["eligibility"], {"eligible": False, "reason": "status blocked"})
        self.assertEqual(s["files"]["evidence"], ["note.txt"])
        s = self.run_json("show", DECISION, "--json")[1]
        self.assertEqual(s["files"]["issue"]["number"], 5)
        self.assertEqual(s["files"]["issue"]["head"]["author"], "someone")
        self.assertEqual(s["files"]["reply"], {"state": "not-sent"})
        self.assertEqual(s["section"], "Decisions for the maintainer")
        replace_once(item(self.root, PERSON), "- [ ] (to be written)", "- [x] build it\n- [ ] sign it\n  more words")
        s = self.run_json("show", PERSON, "--json")[1]
        self.assertEqual(s["steps"], [{"index": 1, "done": True, "text": "build it"},
                                      {"index": 2, "done": False, "text": "sign it"}])

    def test_options_forms(self):
        replace_once(item(self.root, DECISION), "## Options\n\n(to be written)",
                     "## Options\n\nIntro text.\n\n### A - keep it\n\nSome text.\n\n- **B - drop it.** Cheaper.\n  continued\n"
                     "- C - something else\n- **D**: last")
        s = self.run_json("show", DECISION, "--json")[1]
        self.assertEqual([o["key"] for o in s["options"]], ["A", "B", "C", "D"])
        self.assertEqual(s["options"][0]["text"], "A - keep it\n\nSome text.")
        self.assertEqual(s["options"][1]["text"], "**B - drop it.** Cheaper.\n  continued")

    def test_unknown_slug_and_own_findings(self):
        code, out = self.run_tool("show", "no-such-item", "--json")
        self.assertEqual((code, out.strip()), (1, "refused: no item 'no-such-item'"))
        SEEDED["value"](self.root)  # FTP severity 11
        s = self.run_json("show", FTP, "--json")[1]
        self.assertIsNone(s["severity"])
        self.assertIn("value", {f["rule"] for f in s["findings"]})
        self.assertTrue(all(set(f) == {"path", "line", "rule", "message"} for f in s["findings"]))
        self.assertEqual(self.run_json("show", DISK, "--json")[1]["findings"], [])


class CheckLegendJsonTests(F344):
    def test_check_json(self):
        self.assertEqual(self.run_json("check", "--json"), (0, {"total": 0, "findings": []}))
        SEEDED["runs"](self.root)
        code, c = self.run_json("check", "--json")
        self.assertEqual(code, 1)
        self.assertEqual(c["total"], len(c["findings"]))
        self.assertEqual(c["findings"][0]["rule"], "runs")
        self.assertEqual(self.run_json("--json", "check")[0], 1)  # the global form

    def test_legend_json(self):
        code, lg = self.run_json("legend", "--json")
        self.assertEqual(code, 0)
        self.assertEqual(list(lg), ["types", "statuses", "areas", "who", "efforts", "sources", "severity"])
        self.assertEqual([t["value"] for t in lg["types"]][:2], ["bug", "feature"])
        self.assertEqual(lg["types"][0]["meaning"], "the program does something wrong")
        self.assertEqual(len(lg["areas"]), 18)
        self.assertEqual([e["value"] for e in lg["efforts"]], ["S", "M", "L", "?"])
        self.assertEqual(lg["sources"][1], {"form": "github#N", "meaning": "GitHub issue N (`issue.md` holds its text)"})
        self.assertEqual([s["range"] for s in lg["severity"]], ["9–10", "7–8", "4–6", "1–3", "0"])
        self.assertEqual(self.run_tool("legend")[0], 0)


class RefTests(F344):
    def setUp(self):
        super().setUp()
        if not shutil.which("git"):
            self.skipTest("git not installed")

        def g(*a):
            subprocess.run(["git", "-C", str(self.root), "-c", "user.name=t", "-c", "user.email=t@t",
                            "-c", "core.autocrlf=false", *a], check=True, capture_output=True)
        # LF in the tree as in the objects, so that a revision (hash of the bytes) is the same in both
        for path in self.root.rglob("*"):
            if path.is_file():
                path.write_bytes(path.read_bytes().replace(b"\r\n", b"\n"))
        g("init", "-q")
        g("symbolic-ref", "HEAD", "refs/heads/main")
        g("add", "-A")
        g("commit", "-q", "-m", "fixture")
        self.reads = [("board", "--json", "--with-body"), ("list", "--json"), ("show", DISK, "--json"),
                      ("next", "--json"), ("legend", "--json"), ("show", DECISION, "--json")]
        self.expected = [self.run_tool(*r) for r in self.reads]
        # the working tree moves on: a run's branch state, an edited legend
        self.assertEqual(self.run_tool("move", FTP, "--section", "parked", "--reason", "later")[0], 0)
        replace_once(overview(self.root), "| `tooling` |", "| `tools` |")
        replace_once(item(self.root, DISK), "## Problem\n", "## Problem\n\nchanged in the tree\n")

    def test_read_commands_give_the_ref(self):
        self.assertNotEqual(self.run_tool(*self.reads[0]), self.expected[0])  # the tree differs
        for r, want in zip(self.reads, self.expected):
            with self.subTest(r=r):
                self.assertEqual(self.run_tool(*r, "--ref", "main"), want)
        self.assertEqual(self.run_tool("--ref", "main", "board", "--json", "--with-body"), self.expected[0])

    def test_no_working_tree_file_is_opened(self):
        shutil.rmtree(self.root / "backlog")  # gone from the tree, present in the commit
        for r, want in zip(self.reads, self.expected):
            self.assertEqual(self.run_tool(*r, "--ref", "main"), want, r)

    @unittest.skipUnless(os.name == "nt", "a byte-range lock is a Windows test")
    def test_a_locked_working_tree_file_does_not_matter(self):
        import msvcrt
        path = overview(self.root)
        with open(path, "r+b") as f:
            msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, path.stat().st_size)
            try:
                with self.assertRaises(PermissionError):  # negative control: the tree is unreadable
                    self.run_tool("board", "--json")
                self.assertEqual(self.run_tool("board", "--json", "--with-body", "--ref", "main"), self.expected[0])
            finally:
                f.seek(0)
                msvcrt.locking(f.fileno(), msvcrt.LK_UNLCK, path.stat().st_size)

    def test_ref_refused_for_changing_commands_and_check(self):
        before = tree_bytes(self.root)
        for args in (["check", "--ref", "main"], ["--ref", "main", "check"], ["--ref", "main", "log", FTP, "x"],
                     ["--ref", "main", "move", INBOX, "--section", "next"], ["sync", "--ref", "main"]):
            self.assertEqual(self.run_tool(*args)[0], 2, args)
        self.assertEqual(tree_bytes(self.root), before)

    def test_unknown_ref_refused(self):
        code, out = self.run_tool("board", "--json", "--ref", "no-such-branch")
        self.assertEqual(code, 1)
        self.assertTrue(out.startswith("refused:"), out)


class InputJsonTests(F344):
    def test_new_takes_every_text_field(self):
        data = {"title": "Ünïcode title from JSON", "problem": NASTY, "evidence": "ev", "expected": "exp",
                "decisions": "- dec", "approach": "appr", "notes": "nts", "question": "q?", "options": "- A - one", "recommendation": "A",
                "steps": "- [ ] a step"}
        code, out = self.run_tool("--input-json", "-", "new", "--type", "bug", "--severity", "5", "--area", "viewer",
                                  stdin=json.dumps(data))
        self.assertEqual(code, 0, out)
        slug = out.split("\n")[0]
        s = self.run_json("show", slug, "--json")[1]
        self.assertEqual(s["title"], data["title"])
        got = {b["name"]: b["markdown"] for b in s["body"]}
        self.assertEqual(list(got), backlog.KNOWN_HEADINGS)
        self.assertEqual(got["Problem"], NASTY.rstrip("\n"))
        self.assertEqual((got["Approach"], got["Notes"], got["Steps"]), ("appr", "nts", "- [ ] a step"))
        self.assertEqual(self.findings(), [])

    def test_twenty_thousand_characters_round_trip_byte_exact(self):
        text = (NASTY * 100)[:20000].rstrip("\n ") + " end"
        self.assertGreaterEqual(len(text), 19990)
        data = json.dumps({"title": "Long problem", "problem": text})
        code, out = self.run_tool("--input-json", "-", "new", "--type", "bug", "--severity", "5", "--area", "viewer", stdin=data)
        self.assertEqual(code, 0, out)
        s = self.run_json("show", "long-problem", "--json")[1]
        self.assertEqual(s["body"][0]["markdown"], text)
        self.assertIn(text.encode("utf-8"), item(self.root, "long-problem").read_bytes())

    def test_round_trip_through_a_real_pipe(self):
        text = NASTY * 3 + "last line"
        env = dict(os.environ, TANDEM_BACKLOG_NOW=NOW, PYTHONIOENCODING="cp1250")  # a hostile console encoding
        tool = str(HERE / "backlog.py")
        r = subprocess.run([sys.executable, tool, "--root", str(self.root), "--input-json", "-", "new", "--type", "bug",
                            "--severity", "5", "--area", "viewer", "--json"],
                           input=json.dumps({"title": "Piped", "problem": text}, ensure_ascii=False).encode("utf-8"),
                           capture_output=True, env=env)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(json.loads(r.stdout.decode("utf-8"))["slugs"], ["piped"])
        r = subprocess.run([sys.executable, tool, "--root", str(self.root), "show", "piped", "--json"],
                           capture_output=True, env=env)
        self.assertNotIn(b"\r\n", r.stdout)
        self.assertEqual(json.loads(r.stdout.decode("utf-8"))["body"][0]["markdown"], text)

    def test_keys_per_command(self):
        cases = [
            (["set", FTP, "severity=4"], {"title": "New FTP title", "log": "retitled"}, "title: New FTP title"),
            (["log", FTP], {"text": "from json"}, "— from json"),
            (["verify", FTP, "--commit", "abcdef1"], {"note": "seen"}, "verified at abcdef1: seen"),
            (["move", INBOX, "--section", "parked"], {"reason": "not now"}, "reason: not now"),
            (["block", FTP], {"reason": "waiting for x"}, "reason: waiting for x"),
        ]
        for args, data, want in cases:
            with self.subTest(args=args):
                code, out = self.run_tool("--input-json", "-", *args, stdin=json.dumps(data))
                self.assertEqual(code, 0, out)
                slug = args[1]
                self.assertIn(want, item(self.root, slug).read_text(encoding="utf-8"))
        self.assertEqual(self.run_tool("--input-json", "-", "unblock", FTP, stdin='{"note": "free"}')[0], 0)
        self.assertIn("unblocked: free", item(self.root, FTP).read_text(encoding="utf-8"))
        code, out = self.run_tool("--input-json", "-", "remove", FTP, stdin='{"reason": "done elsewhere"}')
        self.assertEqual(code, 0, out)
        self.assertIn(f"dependency {FTP} closed: done elsewhere", item(self.root, DISK).read_text(encoding="utf-8"))

    def test_refusals_write_nothing(self):
        before = tree_bytes(self.root)
        refused = [
            (["log", FTP, "on the line"], {"text": "and in json"}, "text given twice"),
            (["block", FTP, "--reason", "a"], {"reason": "b"}, "reason given twice"),
            (["set", FTP, "title=A"], {"title": "B"}, "title given twice"),
            (["log", FTP], {"text": "x", "colour": "red"}, "unknown key 'colour'"),
            (["move", INBOX, "--section", "next"], {"title": "x"}, "unknown key 'title'"),
            (["log", FTP], {"text": 5}, "must be a string"),
            (["block", FTP], {"reason": "two\nlines"}, "one line"),
            (["set", FTP], {"title": "two\nlines"}, "one line"),
            (["new", "--type", "bug", "--severity", "1", "--area", "tooling"], {"title": "t\tab"}, "one line"),
            (["log", FTP], '{"text": "a", "text": "b"}', "text given twice"),
        ]
        for args, data, want in refused:
            with self.subTest(args=args, data=data):
                code, out = self.run_tool("--input-json", "-", *args, stdin=data if isinstance(data, str) else json.dumps(data))
                self.assertEqual(code, 1, out)
                self.assertTrue(out.startswith("refused:"), out)
                self.assertIn(want, out)
        for bad in ("{not json", "", "[1, 2]", '"text"'):
            with self.subTest(bad=bad):
                self.assertEqual(self.run_tool("--input-json", "-", "log", FTP, stdin=bad)[0], 2)
        self.assertEqual(self.run_tool("--input-json", "-", "check", stdin="{}")[0], 2)
        self.assertEqual(self.run_tool("--input-json", "file.json", "log", FTP)[0], 2)
        self.assertEqual(tree_bytes(self.root), before)

    def test_required_text_still_required(self):
        self.assertEqual(self.run_tool("log", FTP)[0], 2)
        self.assertEqual(self.run_tool("block", FTP)[0], 2)
        self.assertEqual(self.run_tool("new", "--type", "bug", "--severity", "1", "--area", "tooling")[0], 2)
        self.assertEqual(self.run_tool("set", FTP)[0], 2)
        self.assertEqual(self.run_tool("--input-json", "-", "log", FTP, stdin="{}")[0], 2)

    def test_new_body_validated_before_writing(self):
        code, out = self.run_tool("--input-json", "-", "new", "--type", "bug", "--severity", "1", "--area", "tooling",
                                  stdin=json.dumps({"title": "Bad body", "problem": "x\n\n## Log\n\n- nothing"}))
        self.assertEqual(code, 1)
        self.assertTrue(out.startswith("refused:"), out)
        self.assertFalse((self.root / "backlog" / "items" / "bad-body").exists())


class JsonResultTests(F344):
    def changing(self, args, stdin=None, want_code=0):
        before = tree_bytes(self.root)
        code, obj = self.run_json(*args, stdin=stdin)
        self.assertEqual(code, want_code, obj)
        self.assert_result(obj)
        after = tree_bytes(self.root)
        # every change is listed; a listed file was written (maybe with the same bytes) or deleted
        self.assertLessEqual(changed_paths(before, after), set(obj["written"]), args)
        self.assertTrue(all(w in before or w in after for w in obj["written"]), obj["written"])
        self.assertEqual(len(obj["written"]), len(set(obj["written"])))
        return obj

    def test_every_changing_command(self):
        (self.root / "specs" / "244-ftp").mkdir()
        o = self.changing(["--json", "new", "--title", "Fresh one", "--type", "bug", "--severity", "2", "--area", "viewer"])
        self.assertEqual((o["ok"], o["refused"], o["slugs"], o["section"], o["position"]), (True, None, ["fresh-one"], "Inbox", None))
        self.assertEqual(o["written"], ["backlog/items/fresh-one/desc.md", "backlog/BACKLOG.md"])
        o = self.changing(["set", DECISION, "type=feature", "--json"])
        self.assertEqual((o["section"], o["position"]), ("Next", 3))
        self.assertEqual(o["notices"], ["moved to 'Next' (type / who changed)"])
        o = self.changing(["--json", "move", "fresh-one", "--section", "next", "--position", "1"])
        self.assertEqual((o["section"], o["position"]), ("Next", 1))
        self.changing(["--json", "log", FTP, "a note"])
        self.changing(["--json", "verify", FTP, "--commit", "abcdef1"])
        self.changing(["--json", "block", "fresh-one", "--reason", "x"])
        self.changing(["--json", "unblock", "fresh-one"])
        o = self.changing(["--json", "start", FTP, "--feature", "244"])
        self.assertEqual(o["section"], "In progress")
        o = self.changing(["--json", "remove", FTP, "--feature", "244"])
        self.assertEqual((o["slugs"], o["section"], o["position"]), ([FTP], None, None))
        self.assertIn(f"backlog/items/{FTP}/desc.md", o["written"])
        self.assertIn(f"backlog/items/{DISK}/desc.md", o["written"])
        self.assertEqual(o["written"][-1], "backlog/BACKLOG.md")
        o = self.changing(["--json", "block", DISK, "--reason", "x"], want_code=1)
        self.assertEqual((o["ok"], o["written"]), (False, []))
        self.assertIn("only an open item", o["refused"])
        o = self.changing(["--json", "remove", DISK, "--reason", "gone"])
        self.assertIn(f"backlog/items/{DISK}/evidence/note.txt", o["written"])
        self.changing(["--json", "sync"])
        o = self.changing(["--json", "run-log", "--outcome", "closed", "--slug", FTP])
        self.assertEqual(o["written"], ["backlog/RUNS.md"])

    def test_findings_after_the_write(self):
        SEEDED["runs"](self.root)
        o = self.changing(["--json", "log", FTP, "x"], want_code=1)
        self.assertTrue(o["ok"])
        self.assertEqual(o["findings"][0]["rule"], "runs")
        self.assertTrue(o["written"])

    def test_refused_json_and_lock_not_json(self):
        o = self.changing(["--json", "log", "no-such", "x"], want_code=1)
        self.assertEqual((o["ok"], o["refused"], o["written"]), (False, "no item 'no-such'", []))
        o = self.changing(["--json", "--input-json", "-", "log", FTP], stdin='{"bad": "x"}', want_code=1)
        self.assertFalse(o["ok"])
        self.assertEqual(self.run_tool("--json", "lock", "status")[0], 2)

    def test_import_github_json(self):
        saved = backlog.fetch_json
        backlog.fetch_json = lambda url: {"number": 9, "title": "Crash on F5", "body": "Text.", "html_url": "u",
                                          "user": {"login": "r"}, "created_at": "2026-10-10T08:00:00Z", "comments": 0}
        try:
            o = self.changing(["--json", "import-github", "9", "--area", "file-ops"])
        finally:
            backlog.fetch_json = saved
        self.assertEqual(o["slugs"], ["crash-on-f5"])
        self.assertIn("backlog/items/crash-on-f5/issue.md", o["written"])


class ReorderAndPositionTests(F344):
    def setUp(self):
        super().setUp()
        os.environ["TANDEM_BACKLOG_NOW"] = "2026-10-20T09:00:00"

    def test_reorder(self):
        items_before = {s: item(self.root, s).read_bytes() for s in (FTP, DISK)}
        code, out = self.run_tool("--input-json", "-", "reorder", "--section", "next", stdin=json.dumps({"order": [FTP, DISK]}))
        self.assertEqual(code, 0, out)
        self.assertIn("reordered 'Next': 2 rows", out)
        self.assertEqual((self.section_of(FTP), self.section_of(DISK)), (("Next", 0), ("Next", 1)))
        self.assertEqual({s: item(self.root, s).read_bytes() for s in (FTP, DISK)}, items_before)  # no log line
        self.assertIn("Last triaged: 2026-10-20", overview(self.root).read_text(encoding="utf-8"))
        self.assertEqual(self.findings(), [])

    def test_reorder_keeps_note_rows_after_their_item(self):
        replace_once(overview(self.root), "| blocked |\n", "| blocked |\n| a note under Disk Map |\n")
        code, o = self.run_json("--json", "--input-json", "-", "reorder", "--section", "Next", stdin=json.dumps({"order": [FTP, DISK]}))
        self.assertEqual(code, 1)  # the note row is a finding, but the order is written
        self.assertEqual(o["written"], ["backlog/BACKLOG.md"])
        lines = overview(self.root).read_text(encoding="utf-8").split("\n")
        i = next(k for k, ln in enumerate(lines) if f"items/{DISK}/" in ln)
        self.assertEqual(lines[i + 1], "| a note under Disk Map |")
        self.assertIn(f"items/{FTP}/", lines[i - 1])

    def test_reorder_refusals(self):
        before = tree_bytes(self.root)
        for section, order in (("next", [FTP]), ("next", [FTP, DISK, DISK]), ("next", [FTP, DISK, INBOX]),
                               ("next", [FTP, "ghost"]), ("inbox", [INBOX])):
            code, out = self.run_tool("--input-json", "-", "reorder", "--section", section, stdin=json.dumps({"order": order}))
            self.assertEqual(code, 1, (section, order))
            self.assertTrue(out.startswith("refused:"), out)
        self.assertIn("the order must name exactly the rows of 'Next'",
                      self.run_tool("--input-json", "-", "reorder", "--section", "next", stdin='{"order": []}')[1])
        self.assertEqual(self.run_tool("reorder", "--section", "next")[0], 2)  # the order comes from stdin
        self.assertEqual(self.run_tool("--input-json", "-", "reorder", "--section", "next", stdin='{"order": "x"}')[0], 1)
        self.assertEqual(tree_bytes(self.root), before)

    def test_set_position(self):
        code, out = self.run_tool("set", DECISION, "type=feature", "--position", "1")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.section_of(DECISION), ("Next", 0))
        self.assertEqual(self.findings(), [])
        before = tree_bytes(self.root)
        code, out = self.run_tool("set", FTP, "severity=5", "--position", "1")
        self.assertEqual(code, 1)
        self.assertIn("use move", out)
        self.assertEqual(self.run_tool("set", PERSON, "type=bug", "who=agent", "--position", "0")[0], 1)
        self.assertEqual(tree_bytes(self.root), before)


class BodyStepTests(F344):
    def body(self, slug, section, data, *extra):
        return self.run_tool("--input-json", "-", "body", slug, "--section", section, *extra, stdin=json.dumps(data))

    def sections(self, slug):
        return [b["name"] for b in self.run_json("show", slug, "--json")[1]["body"]]

    def test_replace_add_remove(self):
        code, out = self.body(FTP, "Problem", {"markdown": "The real problem.\n\n" + NASTY})
        self.assertEqual(code, 0, out)
        s = self.run_json("show", FTP, "--json")[1]
        self.assertEqual(s["body"][0]["markdown"], "The real problem.\n\n" + NASTY.rstrip("\n"))
        self.assertEqual(s["log"][-1]["text"], "edited Problem")
        self.assertEqual(self.body(FTP, "Notes", {"markdown": "a note", "log": "noted"})[0], 0)
        self.assertEqual(self.body(FTP, "approach", {"markdown": "do it"})[0], 0)
        self.assertEqual(self.sections(FTP), ["Problem", "Evidence", "Expected", "Approach", "Notes", "Log"])
        self.assertEqual(self.run_json("show", FTP, "--json")[1]["log"][-2]["text"], "noted")
        self.assertEqual(self.body(FTP, "Notes", {"remove": True})[0], 0)
        self.assertEqual(self.sections(FTP), ["Problem", "Evidence", "Expected", "Approach", "Log"])
        self.assertEqual(self.findings(), [])

    def test_body_refusals(self):
        before = tree_bytes(self.root)
        for slug, section, data in ((FTP, "Log", {"markdown": "x"}), (FTP, "Problem", {"remove": True}),
                                    (DECISION, "Question", {"remove": True}), (PERSON, "Steps", {"remove": True}),
                                    (FTP, "Notes", {"remove": True}),  # absent
                                    (FTP, "Problem", {"markdown": "x\n\n## Log\n\n- 2026-10-17 — fake"}),
                                    (FTP, "Problem", {"markdown": "```\nunclosed fence"}),
                                    (PERSON, "Steps", {"markdown": "no checklist"}),
                                    (FTP, "Problem", {"markdown": "x", "remove": True}),
                                    (FTP, "Problem", {"markdown": "  \n"}),
                                    (FTP, "Elsewhere", {"markdown": "x"})):
            with self.subTest(section=section, data=data):
                code, out = self.body(slug, section, data)
                self.assertEqual(code, 1, out)
                self.assertTrue(out.startswith("refused:"), out)
        self.assertEqual(self.run_tool("body", FTP, "--section", "Notes")[0], 2)  # the text comes from stdin
        self.assertEqual(tree_bytes(self.root), before)

    def test_remove_question_of_a_bug(self):
        replace_once(item(self.root, FTP), "## Log\n", "## Question\n\nWhy?\n\n## Log\n")
        self.assertEqual(self.body(FTP, "Question", {"remove": True})[0], 0)
        self.assertEqual(self.findings(), [])

    def test_step(self):
        replace_once(item(self.root, PERSON), "- [ ] (to be written)", "- [ ] build it\n- [ ] sign it")
        code, out = self.run_tool("--input-json", "-", "step", PERSON, "2", "--done", stdin='{"note": "signed on the box"}')
        self.assertEqual(code, 0, out)
        s = self.run_json("show", PERSON, "--json")[1]
        self.assertEqual([st["done"] for st in s["steps"]], [False, True])
        self.assertEqual(s["log"][-1]["text"], "step 2 done: signed on the box")
        self.assertEqual(self.run_tool("step", PERSON, "2", "--undone")[0], 0)
        s = self.run_json("show", PERSON, "--json")[1]
        self.assertEqual([st["done"] for st in s["steps"]], [False, False])
        self.assertEqual(s["log"][-1]["text"], "step 2 reopened")
        before = tree_bytes(self.root)
        for args in (["step", PERSON, "3", "--done"], ["step", PERSON, "0", "--done"], ["step", FTP, "1", "--done"],
                     ["step", PERSON, "1", "--undone"]):
            code, out = self.run_tool(*args)
            self.assertEqual(code, 1, args)
            self.assertTrue(out.startswith("refused:"), out)
        self.assertEqual(self.run_tool("step", PERSON, "1")[0], 2)
        self.assertEqual(tree_bytes(self.root), before)
        self.assertEqual(self.findings(), [])

    def test_reply(self):
        reply = self.root / "backlog" / "items" / DECISION / "reply.md"
        code, o = self.run_json("--json", "reply", DECISION, "--state", "sent")
        self.assertEqual(code, 0, o)
        self.assertEqual(reply.read_text(encoding="utf-8"), "state: sent 2026-10-17\n\nDraft.\n")
        self.assertEqual(o["written"], [f"backlog/items/{DECISION}/reply.md", f"backlog/items/{DECISION}/desc.md", "backlog/BACKLOG.md"])
        self.assertIn("— reply marked sent", item(self.root, DECISION).read_text(encoding="utf-8"))
        self.assertEqual(self.run_tool("reply", DECISION, "--state", "not-sent")[0], 0)
        self.assertTrue(reply.read_text(encoding="utf-8").startswith("state: not-sent\n"))
        code, out = self.run_tool("reply", FTP, "--state", "sent")
        self.assertEqual(code, 1)
        self.assertIn("reply.md", out)
        self.assertEqual(self.findings(), [])


class DecideTests(F344):
    def decide(self, *args, decision="Ship it in 0.3.", slug=DECISION):
        return self.run_tool("--input-json", "-", "decide", slug, *args, stdin=json.dumps({"decision": decision}))

    def log_texts(self, slug=DECISION):
        return [e["text"] for e in self.run_json("show", slug, "--json")[1]["log"]]

    def test_keep(self):
        code, out = self.decide("--option", "A", "--then", "keep")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.log_texts()[-1], "maintainer decision 2026-10-17: option A - Ship it in 0.3.")
        self.assertEqual(self.section_of(DECISION)[0], "Decisions for the maintainer")

    def test_move_with_type(self):
        code, out = self.decide("--option", "B", "--then", "move:next@1", "--type", "feature")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.section_of(DECISION), ("Next", 0))
        h = self.header(DECISION)
        self.assertEqual((h["type"], h["status"]), ("feature", "open"))
        self.assertEqual(self.log_texts()[-3:], ["maintainer decision 2026-10-17: option B - Ship it in 0.3.",
                                                 "set type=feature", "moved to Next position 1"])
        self.assertEqual(self.findings(), [])
        # feature 429: the decided item is work now - its run gets the decision in ## Decisions
        body = {b["name"]: b["markdown"] for b in self.run_json("show", DECISION, "--json")[1]["body"]}
        self.assertEqual(body["Decisions"], "- Option B: Ship it in 0.3. (2026-10-17)")

    def test_keep_adds_no_decisions_section(self):
        self.assertEqual(self.decide("--option", "A", "--then", "keep")[0], 0)
        self.assertNotIn("## Decisions", item(self.root, DECISION).read_text(encoding="utf-8"))

    def test_set_type_with_who_and_position(self):
        code, out = self.decide("--option", "A", "--then", "set-type:person-step,who:person@1")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.section_of(DECISION), ("Person steps", 0))
        self.assertIn("## Steps", item(self.root, DECISION).read_text(encoding="utf-8"))
        self.assertEqual(self.findings(), [])

    def test_park_and_close(self):
        code, out = self.decide("--option", "C", "--then", "park", decision="Not before 1.0.")
        self.assertEqual(code, 0, out)
        h = self.header(DECISION)
        self.assertEqual((h["status"], h["reason"]), ("parked", "Not before 1.0."))
        self.assertEqual(self.findings(), [])
        self.tearDown()
        self.setUp()
        replace_once(item(self.root, FTP), "related: [archive-pack-refuses-a-long-folder-silently]",
                     f"related: [{ARCHIVE}, {DECISION}]")
        code, out = self.run_tool("--json", "--input-json", "-", "decide", DECISION, "--option", "A", "--then", "close",
                                  stdin='{"decision": "Shipped already."}')
        self.assertEqual(code, 0, out)
        self.assertFalse((self.root / "backlog" / "items" / DECISION).exists())
        self.assertIn(f"related item {DECISION} closed: Shipped already.", item(self.root, FTP).read_text(encoding="utf-8"))
        self.assertEqual(self.findings(), [])

    def test_refusals(self):
        before = tree_bytes(self.root)
        for args, slug in ((["--option", "A", "--then", "keep"], FTP),
                           (["--option", "A", "--then", "explode"], DECISION),
                           (["--option", "A", "--then", "move:in-progress"], DECISION),
                           (["--option", "A", "--then", "move:next"], DECISION),  # a decision does not go to Next
                           (["--option", "A", "--then", "set-type:decision"], DECISION),
                           (["--option", "A", "--then", "set-type:nonsense"], DECISION),
                           (["--option", "A", "--then", "park", "--type", "bug"], DECISION)):
            with self.subTest(args=args):
                code, out = self.decide(*args, slug=slug)
                self.assertEqual(code, 1, out)
                self.assertTrue(out.startswith("refused:"), out)
        self.assertEqual(tree_bytes(self.root), before)
        replace_once(item(self.root, DECISION), "## Options\n\n(to be written)", "## Options\n\n- **A** - one\n- **B** - two")
        before = tree_bytes(self.root)
        code, out = self.decide("--option", "Z", "--then", "keep")
        self.assertEqual(code, 1)
        self.assertIn("option 'Z'", out)
        self.assertEqual(self.run_tool("decide", DECISION, "--option", "A", "--then", "keep")[0], 2)  # no decision text
        self.assertEqual(tree_bytes(self.root), before)


def git_bash():
    """Git's bash (on Windows `bash` on PATH may be WSL's)."""
    if os.name != "nt":
        return shutil.which("bash")
    exe = shutil.which("git")
    if exe:
        for up in Path(exe).resolve().parents[:3]:
            cand = up / "bin" / "bash.exe"
            if cand.is_file():
                return str(cand)
    return None


class BinTests(Base):
    """bin/backlog.sh runs this tool (feature 342); the loop is bin/backlog-loop.sh."""

    BIN = HERE.parents[1] / "bin" / "backlog.sh"

    def sh(self, *args):
        bash = git_bash()
        if not bash:
            self.skipTest("needs Git Bash")
        env = dict(os.environ)
        env.pop("TANDEM_BACKLOG_NOW", None)
        r = subprocess.run([bash, str(self.BIN), *args], capture_output=True, text=True, encoding="utf-8", env=env)
        return r.returncode, r.stdout, r.stderr

    def snapshot(self):
        return {p.relative_to(self.root).as_posix(): p.read_bytes() for p in self.root.rglob("*") if p.is_file()}

    def test_help_lists_every_command_and_names_the_loop(self):
        for args in (["--help"], ["-h"], ["help"]):
            code, out, _ = self.sh(*args)
            self.assertEqual(code, 0, args)
            self.assertTrue(out.startswith("Usage: bin/backlog.sh"), out)
            self.assertIn("bin/backlog-loop.sh", out)
            sub = next(a for a in backlog.build_parser()._actions if isinstance(a, argparse._SubParsersAction))
            for command in sub.choices:
                self.assertIn(command, out)
            self.assertIn("usage: bin/backlog.sh", out)  # the tool names the script, not backlog.py
        code, out, err = self.sh()
        self.assertEqual(code, 2)
        self.assertEqual(out, "")
        self.assertIn("Usage: bin/backlog.sh", err)
        code, out, _ = self.sh("list", "--help")
        self.assertEqual(code, 0)
        self.assertIn("usage: bin/backlog.sh list", out)

    def test_a_command_gives_what_the_tool_gives(self):
        code, out, _ = self.sh("--root", str(self.root), "list", "--json")
        self.assertEqual(code, 0)
        os.environ.pop("TANDEM_BACKLOG_NOW", None)
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            self.assertEqual(backlog.main(["--root", str(self.root), "list", "--json"]), 0)
        self.assertEqual(out, buf.getvalue())
        self.assertEqual(self.sh("--root", str(self.root), "check")[:2], (0, "TOTAL: 0\n"))

    def test_the_former_loop_words_are_usage_errors_and_change_nothing(self):
        """Clarification Q3: no alias and no hint - the tool's own usage error."""
        before = self.snapshot()
        for args in (["pause"], ["resume"], ["stop"], ["status"], ["start"], ["start", "--auto-triage"]):
            code, out, err = self.sh("--root", str(self.root), *args)
            self.assertEqual(code, 2, args)
            self.assertIn("usage: bin/backlog.sh", err)
        self.assertEqual(self.snapshot(), before)


@unittest.skipUnless(os.name == "nt", "an open file blocks a replace or a delete only on Windows")
class LockHeldOpenTests(Base):
    """Feature 411: lock commands while another process has the run lock open."""

    def setUp(self):
        super().setUp()
        self.lock = self.lock_dir / backlog.LOCK_NAME
        saved = (backlog.LOCK_RETRY_ATTEMPTS, backlog.LOCK_RETRY_DELAY)
        self.addCleanup(lambda: setattr(backlog, "LOCK_RETRY_ATTEMPTS", saved[0]))
        self.addCleanup(lambda: setattr(backlog, "LOCK_RETRY_DELAY", saved[1]))
        self.assertEqual(self.run_tool("lock", "acquire", "--slug", FTP)[0], 0)

    def tearDown(self):
        self.doCleanups()  # review 2: end the holders and close handles before the folder goes
        super().tearDown()

    def run_tool(self, *args, stdin=None):
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf), contextlib.redirect_stderr(io.StringIO()):
            code = backlog.main(["--root", str(self.root), "--lock-dir", str(self.lock_dir), *args])
        return code, buf.getvalue()

    def hold_open(self, seconds: float) -> None:
        """Another process opens the lock as Python's open does (no delete sharing) and keeps it
        open for SECONDS; returns once the handle is open."""
        code = ("import sys, time\n"
                "f = open(sys.argv[1], 'rb')\n"
                "print('open', flush=True)\n"
                "time.sleep(float(sys.argv[2]))\n")
        p = subprocess.Popen([sys.executable, "-c", code, str(self.lock), str(seconds)],
                             stdout=subprocess.PIPE, text=True)
        self.addCleanup(p.wait)
        self.addCleanup(p.kill)
        self.assertEqual(p.stdout.readline().strip(), "open")
        p.stdout.close()

    def timed(self, *args):
        t = time.monotonic()
        code, out = self.run_tool(*args)
        return code, out, time.monotonic() - t

    def leftovers(self):
        return sorted(p.name for p in self.lock_dir.iterdir() if p.name != backlog.LOCK_NAME)

    # US1: a short hold is waited out

    def test_update_waits_for_the_reader(self):
        self.hold_open(0.5)
        code, out, took = self.timed("lock", "update", "--slug", FTP, "--branch", "411-x")
        self.assertEqual((code, out.strip()), (0, "lock updated: branch 411-x"))
        self.assertGreater(took, 0.3)  # the holder really blocked it
        self.assertEqual(backlog.read_lock(self.lock)["branch"], "411-x")
        self.assertEqual(self.leftovers(), [])

    def test_release_waits_for_the_reader(self):
        self.hold_open(0.5)
        code, out, took = self.timed("lock", "release", "--slug", FTP)
        self.assertEqual((code, out.strip()), (0, "lock released"))
        self.assertGreater(took, 0.3)
        self.assertFalse(self.lock.exists())

    def test_release_force_waits_for_the_reader(self):
        self.hold_open(0.5)
        self.assertEqual(self.run_tool("lock", "release", "--force")[:2], (0, "lock released\n"))
        self.assertFalse(self.lock.exists())

    def test_negative_control_without_retries_the_reader_wins(self):
        backlog.LOCK_RETRY_ATTEMPTS = 1
        self.hold_open(2)
        code, out = self.run_tool("lock", "update", "--slug", FTP, "--branch", "411-x")
        self.assertEqual(code, 1)
        self.assertTrue(out.startswith("refused: the run lock "), out)
        self.assertEqual(self.run_tool("lock", "release", "--slug", FTP)[0], 1)
        self.assertTrue(self.lock.exists())

    def test_no_reader_no_wait(self):
        real, slept = time.sleep, []
        time.sleep = lambda s: slept.append(s)
        try:
            outs = [self.run_tool("lock", "status"),
                    self.run_tool("lock", "update", "--slug", FTP, "--branch", "411-x"),
                    self.run_tool("lock", "release", "--slug", FTP),
                    self.run_tool("lock", "acquire", "--slug", FTP)]
        finally:
            time.sleep = real
        self.assertEqual([c for c, _ in outs], [0, 0, 0, 0], outs)
        self.assertEqual(slept, [])  # no retry, no delay without a reader

    # review 1 S1: a retry must not act on a lock another run took meanwhile

    def taken_meanwhile(self, name: str):
        """Make the first os.NAME on the lock fail as a reader would, after another run took the
        lock over (released and acquired by item 'new')."""
        real, state = getattr(os, name), {"done": False}

        def stub(*a, **kw):
            if not state["done"] and Path(a[-1] if name == "replace" else a[0]) == self.lock:
                state["done"] = True
                self.lock.write_text(backlog.lock_text({"started": "2026-10-17T10:00:00", "slug": "new",
                                                        "branch": "-", "host": "h"}),
                                     encoding="utf-8", newline="\n")
                raise PermissionError(13, "held open", str(self.lock))
            return real(*a, **kw)
        setattr(os, name, stub)
        self.addCleanup(setattr, os, name, real)
        return state

    def test_release_of_a_lock_gone_during_the_retries_is_released(self):
        real, state = os.unlink, {"done": False}

        def stub(p, *a, **kw):
            if not state["done"] and Path(p) == self.lock:
                state["done"] = True
                real(p)  # another hand removed it while this call waited
                raise PermissionError(13, "held open", str(p))
            return real(p, *a, **kw)
        os.unlink = stub
        self.addCleanup(setattr, os, "unlink", real)
        self.assertEqual(self.run_tool("lock", "release", "--slug", FTP), (0, "lock released\n"))
        self.assertTrue(state["done"])
        self.assertFalse(self.lock.exists())

    def test_update_does_not_overwrite_a_lock_taken_meanwhile(self):
        state = self.taken_meanwhile("replace")
        code, out = self.run_tool("lock", "update", "--slug", FTP, "--branch", "411-x")
        self.assertTrue(state["done"])
        self.assertEqual(code, 1)
        self.assertTrue(out.startswith("refused: the lock changed while waiting"), out)
        self.assertEqual(backlog.read_lock(self.lock)["slug"], "new")
        self.assertEqual(self.leftovers(), [])

    def test_release_does_not_delete_a_lock_taken_meanwhile(self):
        for args in (("--slug", FTP), ("--force",)):
            with self.subTest(args=args):
                if backlog.read_lock(self.lock)["slug"] != FTP:
                    self.lock.unlink()
                    self.assertEqual(self.run_tool("lock", "acquire", "--slug", FTP)[0], 0)
                state = self.taken_meanwhile("unlink")
                code, out = self.run_tool("lock", "release", *args)
                self.assertTrue(state["done"])
                self.assertEqual(code, 1, out)
                self.assertTrue(out.startswith("refused: the lock changed while waiting"), out)
                self.assertEqual(backlog.read_lock(self.lock)["slug"], "new")

    # US2: a long hold is a clear refusal, nothing changed

    def test_update_refused_when_held_long_nothing_changed(self):
        backlog.LOCK_RETRY_ATTEMPTS = 3
        before = self.lock.read_bytes()
        self.hold_open(3)
        code, out = self.run_tool("lock", "update", "--slug", FTP, "--branch", "411-x")
        self.assertEqual(code, 1)
        self.assertEqual(len(out.strip().splitlines()), 1, out)
        self.assertTrue(out.startswith(f"refused: the run lock {self.lock} could not be updated: "
                                       "another process holds it open"), out)
        self.assertIn("nothing changed", out)
        self.assertEqual(self.lock.read_bytes(), before)
        self.assertEqual(self.leftovers(), [])

    def test_release_refused_when_held_long_lock_kept(self):
        backlog.LOCK_RETRY_ATTEMPTS = 3
        self.hold_open(3)
        code, out = self.run_tool("lock", "release", "--slug", FTP)
        self.assertEqual(code, 1)
        self.assertTrue(out.startswith(f"refused: the run lock {self.lock} could not be released: "), out)
        self.assertTrue(self.lock.exists())

    # US3: the reads

    def test_status_waits_for_a_briefly_unreadable_lock(self):
        import msvcrt
        import threading
        size = self.lock.stat().st_size
        f = open(self.lock, "r+b")
        self.addCleanup(f.close)
        msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, size)

        def unlock():
            f.seek(0)
            msvcrt.locking(f.fileno(), msvcrt.LK_UNLCK, size)
        timer = threading.Timer(0.3, unlock)
        timer.start()
        self.addCleanup(timer.join)
        code, out = self.run_tool("lock", "status")
        self.assertEqual(code, 0)
        self.assertIn(FTP, out)

    def test_lock_gone_between_check_and_read_is_no_lock(self):
        real = backlog.read_lock

        def vanishing(path):
            Path(path).unlink(missing_ok=True)  # a release lands between the check and the read
            return real(path)
        for args, want in ((("lock", "status"), (0, "free\n")),
                           (("lock", "update", "--slug", FTP, "--branch", "b"), (1, "no lock to update\n")),
                           (("lock", "release", "--slug", FTP), (1, "no lock to release\n"))):
            with self.subTest(args=args):
                if not self.lock.exists():
                    self.assertEqual(self.run_tool("lock", "acquire", "--slug", FTP)[0], 0)
                backlog.read_lock = vanishing
                try:
                    self.assertEqual(self.run_tool(*args), want)
                finally:
                    backlog.read_lock = real

    def test_acquire_retries_a_briefly_refused_create(self):
        self.assertEqual(self.run_tool("lock", "release", "--slug", FTP)[0], 0)
        real, calls = os.open, []

        def refusing(path, *a, **kw):
            if Path(path) == self.lock and len(calls) < 3:
                calls.append(path)
                raise PermissionError(13, "delete pending", str(path))
            return real(path, *a, **kw)
        os.open = refusing
        try:
            code, out = self.run_tool("lock", "acquire", "--slug", "other")
        finally:
            os.open = real
        self.assertEqual((code, len(calls)), (0, 3), out)
        self.assertEqual(backlog.read_lock(self.lock)["slug"], "other")

    def test_acquire_against_a_vanishing_holder_creates_the_lock(self):
        real, gone = backlog.read_lock, []

        def vanishing(path):
            if not gone:
                gone.append(path)
                Path(path).unlink()
            return real(path)
        backlog.read_lock = vanishing
        try:
            code, out = self.run_tool("lock", "acquire", "--slug", "other")
        finally:
            backlog.read_lock = real
        self.assertEqual(code, 0, out)
        self.assertEqual(backlog.read_lock(self.lock)["slug"], "other")


# ---------------------------------------------------------------------------
# Feature 429: Decisions, body append, attachments, github-issues

import base64  # noqa: E402


def b64(data: bytes) -> str:
    return json.dumps({"base64": base64.b64encode(data).decode("ascii")})


class DecisionsTests(F344):
    def body(self, slug):
        return {b["name"]: b["markdown"] for b in self.run_json("show", slug, "--json")[1]["body"]}

    def test_decisions_is_placed_after_expected(self):
        code, out = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Decisions",
                                  stdin=json.dumps({"markdown": "- Keep the dialog modal (2026-11-29)"}))
        self.assertEqual(code, 0, out)
        names = list(self.body(DISK))
        self.assertEqual(names.index("Decisions"), names.index("Expected") + 1)
        self.assertEqual(self.findings(), [])
        self.assertIn("edited Decisions", item(self.root, DISK).read_text(encoding="utf-8"))

    def test_a_misplaced_decisions_section_is_a_finding(self):
        replace_once(item(self.root, DISK), "## Evidence\n", "## Decisions\n\n- early\n\n## Evidence\n")
        rules = [f[2] for f in self.findings()]
        self.assertIn("body", rules)

    def test_a_second_decisions_section_is_a_finding(self):
        replace_once(item(self.root, DISK), "## Log\n", "## Decisions\n\n- one\n\n## Decisions\n\n- two\n\n## Log\n")
        self.assertTrue(any("more than once" in f[3] for f in self.findings()))

    def test_append_creates_then_extends_a_list(self):
        for text in ("- first", "- second"):
            code, out = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Decisions",
                                      stdin=json.dumps({"append": text}))
            self.assertEqual(code, 0, out)
        self.assertEqual(self.body(DISK)["Decisions"], "- first\n- second")
        log = item(self.root, DISK).read_text(encoding="utf-8")
        self.assertIn("added to Decisions", log)

    def test_append_a_paragraph_after_a_paragraph_keeps_a_blank_line(self):
        self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Notes", stdin=json.dumps({"markdown": "Old note."}))
        self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Notes", stdin=json.dumps({"append": "New note."}))
        self.assertEqual(self.body(DISK)["Notes"], "Old note.\n\nNew note.")

    def test_append_a_list_after_a_paragraph_keeps_a_blank_line(self):
        self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Notes", stdin=json.dumps({"markdown": "Intro."}))
        self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Notes", stdin=json.dumps({"append": "- item"}))
        self.assertEqual(self.body(DISK)["Notes"], "Intro.\n\n- item")

    def test_append_refusals(self):
        for data, why in (({"append": "  "}, "empty"), ({"append": "x", "markdown": "y"}, "exactly one")):
            before = item(self.root, DISK).read_bytes()
            code, obj = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Decisions", stdin=json.dumps(data))
            self.assertEqual(code, 1)
            self.assertIn(why, obj["refused"])
            self.assertEqual(item(self.root, DISK).read_bytes(), before)

    def test_append_with_a_heading_line_is_refused(self):
        before = item(self.root, DISK).read_bytes()
        code, obj = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Decisions",
                                  stdin=json.dumps({"append": "- a\n\n## Approach\n\nsneaky"}))
        self.assertEqual(code, 1, obj)
        self.assertIn("heading line", obj["refused"])
        self.assertEqual(item(self.root, DISK).read_bytes(), before)
        for text in ("# Title", "##", "## Notes"):
            code, obj = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Notes",
                                      stdin=json.dumps({"markdown": "ok\n" + text}))
            self.assertEqual(code, 1, text)
        code, obj = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Notes",
                                  stdin=json.dumps({"markdown": "ok\n### A sub-heading\n#hashtag"}))
        self.assertEqual(code, 0, obj)
        # inside a fenced code block a '#' line is code, not a heading (item-format contract)
        code, obj = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Approach",
                                  stdin=json.dumps({"markdown": "Run:\n\n```sh\n# a comment\n## also code\n```\n\n~~~\n# x\n~~~"}))
        self.assertEqual(code, 0, obj)
        self.assertEqual(self.findings(), [])

    def test_log_cannot_be_appended_through_body(self):
        code, obj = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Log", stdin=json.dumps({"append": "- x"}))
        self.assertEqual(code, 1)

    def test_new_takes_decisions(self):
        code, out = self.run_tool("--input-json", "-", "new", "--type", "bug", "--severity", "4", "--area", "viewer",
                                  stdin=json.dumps({"title": "With decisions", "decisions": "- d1"}))
        self.assertEqual(code, 0, out)
        self.assertEqual(self.body("with-decisions")["Decisions"], "- d1")

    def test_board_counts_decisions(self):
        self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Decisions",
                      stdin=json.dumps({"markdown": "- one\n- two\n  continued\n- three"}))
        board = self.run_json("board", "--json")[1]
        row = next(r for s in board["sections"] for r in s["rows"] if r.get("slug") == DISK)
        self.assertEqual((row["decisions"], row["attachments"]), (3, 0))


class AttachTests(F344):
    def attach(self, name, data=b"hello", *extra):
        return self.run_json("--json", "--input-json", "-", "attach", DISK, "--name", name, *extra, stdin=b64(data))

    def adir(self):
        return self.root / "backlog" / "items" / DISK / "attachments"

    def test_attach_stores_bytes_unchanged(self):
        data = bytes(range(256)) * 10 + b"\r\n\x00end"
        code, obj = self.attach("dump.bin", data)
        self.assertEqual(code, 0, obj)
        self.assertEqual((self.adir() / "dump.bin").read_bytes(), data)
        self.assertEqual(obj["attachment"], "dump.bin")
        self.assertIn("backlog/items/" + DISK + "/attachments/dump.bin", obj["written"])
        self.assertIn("backlog/items/" + DISK + "/desc.md", obj["written"])
        self.assertIn("attached dump.bin", item(self.root, DISK).read_text(encoding="utf-8"))
        self.assertEqual(self.findings(), [])

    def test_show_and_board_list_attachments(self):
        self.attach("b.png", b"\x89PNG")
        self.attach("A.txt", b"text")
        files = self.run_json("show", DISK, "--json")[1]["files"]
        self.assertEqual(files["attachments"], [{"name": "A.txt", "size": 4}, {"name": "b.png", "size": 4}])
        board = self.run_json("board", "--json")[1]
        row = next(r for s in board["sections"] for r in s["rows"] if r.get("slug") == DISK)
        self.assertEqual(row["attachments"], 2)

    def test_unicode_names_are_allowed(self):
        code, obj = self.attach("snímek obrazovky – voilà.png")
        self.assertEqual(code, 0, obj)
        self.assertTrue((self.adir() / "snímek obrazovky – voilà.png").is_file())

    def test_bad_names_are_refused(self):
        bad = {"": "empty", "a/b.png": "forbids", "a" + chr(92) + "b.png": "forbids", "x.": "end with",
               "x ": "end with", ".hidden": "start with a dot", "CON": "reserved", "con.txt": "reserved",
               "Lpt1.log": "reserved", "a:b": "forbids", "a\tb": "control", "a?b": "forbids",
               "x" * 121: "longer", "e" + chr(0x301) + ".txt": "normal form", " lead": "start with a space"}
        for name, why in bad.items():
            code, obj = self.attach(name)
            self.assertEqual(code, 1, name)
            self.assertIn(why, obj["refused"], name)
        self.assertFalse(self.adir().exists())

    def test_size_limits(self):
        code, obj = self.attach("big.bin", b"x" * (backlog.ATTACH_MAX_FILE + 1))
        self.assertEqual(code, 1)
        self.assertIn("10 MB", obj["refused"])
        self.assertEqual(self.attach("exact.bin", b"x" * backlog.ATTACH_MAX_FILE)[0], 0)
        self.assertEqual(self.attach("two.bin", b"x" * backlog.ATTACH_MAX_FILE)[0], 0)
        code, obj = self.attach("three.bin", b"x" * (backlog.ATTACH_MAX_ITEM - 2 * backlog.ATTACH_MAX_FILE + 1))
        self.assertEqual(code, 1)
        self.assertIn("25 MB", obj["refused"])
        self.assertEqual(self.attach("fits.bin", b"x" * (backlog.ATTACH_MAX_ITEM - 2 * backlog.ATTACH_MAX_FILE))[0], 0)

    def test_count_limit(self):
        saved = backlog.ATTACH_MAX_COUNT
        backlog.ATTACH_MAX_COUNT = 2
        try:
            self.assertEqual(self.attach("1.txt")[0], 0)
            self.assertEqual(self.attach("2.txt")[0], 0)
            code, obj = self.attach("3.txt")
            self.assertEqual(code, 1)
            self.assertIn("limit is 2", obj["refused"])
        finally:
            backlog.ATTACH_MAX_COUNT = saved

    def test_empty_and_invalid_base64(self):
        code, obj = self.attach("e.txt", b"")
        self.assertEqual(code, 1)
        self.assertIn("empty", obj["refused"])
        code, obj = self.run_json("--json", "--input-json", "-", "attach", DISK, "--name", "x.txt", stdin=json.dumps({"base64": "@@@"}))
        self.assertEqual(code, 1)
        self.assertIn("base64", obj["refused"])

    def test_collision_refuse_replace_number(self):
        self.attach("Shot.png", b"one")
        code, obj = self.attach("shot.PNG", b"two")
        self.assertEqual(code, 1)
        self.assertIn("Shot.png", obj["refused"])
        code, obj = self.attach("shot.PNG", b"two", "--on-collision", "number")
        self.assertEqual(code, 0, obj)
        self.assertEqual(obj["attachment"], "shot (2).PNG")
        self.assertTrue(any("stored as shot (2).PNG" in n for n in obj["notices"]))
        code, obj = self.attach("SHOT.png", b"three", "--on-collision", "replace")
        self.assertEqual(code, 0, obj)
        # replace keeps the existing spelling (review 429, round 2)
        names = sorted(p.name for p in self.adir().iterdir())
        self.assertEqual(names, ["Shot.png", "shot (2).PNG"])
        self.assertEqual((self.adir() / "Shot.png").read_bytes(), b"three")
        self.assertEqual(obj["attachment"], "Shot.png")
        self.assertTrue(any("kept the name Shot.png" in n for n in obj["notices"]))
        self.assertIn("backlog/items/" + DISK + "/attachments/Shot.png", obj["written"])
        self.assertEqual(self.findings(), [])

    def test_number_without_extension(self):
        self.attach("README")
        code, obj = self.attach("readme", b"x", "--on-collision", "number")
        self.assertEqual((code, obj["attachment"]), (0, "readme (2)"))

    def test_detach(self):
        self.attach("a.txt")
        self.attach("b.txt")
        code, obj = self.run_json("--json", "detach", DISK, "--name", "A.TXT")
        self.assertEqual(code, 0, obj)
        self.assertEqual(obj["attachment"], "a.txt")
        self.assertEqual([p.name for p in self.adir().iterdir()], ["b.txt"])
        self.run_json("--json", "detach", DISK, "--name", "b.txt")
        self.assertFalse(self.adir().exists())
        self.assertIn("removed attachment b.txt", item(self.root, DISK).read_text(encoding="utf-8"))
        code, obj = self.run_json("--json", "detach", DISK, "--name", "b.txt")
        self.assertEqual(code, 1)
        self.assertEqual(self.findings(), [])

    def test_attach_to_a_missing_item_is_refused(self):
        code, obj = self.run_json("--json", "--input-json", "-", "attach", "no-such-item", "--name", "a.txt", stdin=b64(b"x"))
        self.assertEqual(code, 1)

    def test_attach_needs_base64(self):
        code, _ = self.run_tool("attach", DISK, "--name", "a.txt")
        self.assertEqual(code, 2)

    def test_check_reports_bad_attachments(self):
        self.adir().mkdir()
        (self.adir() / "CON.txt").write_bytes(b"x")
        (self.adir() / "sub").mkdir()
        (self.adir() / "big.bin").write_bytes(b"x" * (backlog.ATTACH_MAX_FILE + 1))
        msgs = [f[3] for f in self.findings() if f[2] == "attachment"]
        self.assertTrue(any("reserved" in m for m in msgs), msgs)
        self.assertTrue(any("files only" in m for m in msgs), msgs)
        self.assertTrue(any("10 MB" in m for m in msgs), msgs)

    def test_check_reports_an_empty_attachments_folder_and_a_stray_folder(self):
        self.adir().mkdir()
        self.assertTrue(any(f[2] == "attachment" and "empty" in f[3] for f in self.findings()))
        (self.root / "backlog" / "items" / DISK / "other").mkdir()
        self.assertTrue(any(f[2] == "layout" for f in self.findings()))

    def test_remove_of_the_item_removes_its_attachments(self):
        self.attach("a.txt")
        code, obj = self.run_json("--json", "--input-json", "-", "remove", DISK, stdin=json.dumps({"reason": "done elsewhere"}))
        self.assertEqual(code, 0, obj)
        self.assertFalse((self.root / "backlog" / "items" / DISK).exists())


class AttachReviewTests(AttachTests):
    """Findings of the independent review of feature 429 (each a test that failed before its fix)."""

    def test_a_refused_replace_keeps_the_old_spelling(self):
        mb = 1024 * 1024
        self.attach("a.bin", b"a" * (5 * mb))
        self.attach("b.bin", b"b" * (10 * mb))
        self.attach("c.bin", b"c" * (10 * mb))
        code, obj = self.attach("A.BIN", b"x" * (6 * mb), "--on-collision", "replace")
        self.assertEqual(code, 1)
        self.assertIn("25 MB", obj["refused"])
        self.assertEqual((self.adir() / "a.bin").read_bytes(), b"a" * (5 * mb))

    def test_a_replace_that_changes_case_keeps_the_spelling(self):
        self.attach("f5.txt", b"old")
        code, obj = self.attach("F5.TXT", b"new", "--on-collision", "replace")
        self.assertEqual(code, 0, obj)
        written = [p for p in obj["written"] if "/attachments/" in p]
        self.assertEqual(written, [f"backlog/items/{DISK}/attachments/f5.txt"])
        self.assertEqual([p.name for p in self.adir().iterdir()], ["f5.txt"])
        self.assertEqual((self.adir() / "f5.txt").read_bytes(), b"new")

    def test_a_failed_write_keeps_the_old_bytes(self):
        self.attach("Log.txt", b"precious")
        real = backlog.write_bytes

        def failing(path, data):
            raise PermissionError(13, "denied")
        backlog.write_bytes = failing
        try:
            code, obj = self.attach("log.txt", b"new", "--on-collision", "replace")
        finally:
            backlog.write_bytes = real
        self.assertEqual(code, 1)
        self.assertIn("cannot write", obj["refused"])
        self.assertEqual((self.adir() / "Log.txt").read_bytes(), b"precious")

    def test_a_surrogate_in_a_name_is_a_refusal_on_the_real_console(self):
        # in a real process (not a StringIO): printing the refusal must not raise (review 429)
        res = subprocess.run([sys.executable, str(HERE / "backlog.py"), "--root", str(self.root), "--json",
                              "--input-json", "-", "attach", DISK, "--name=a\ud800.txt"],
                             input=b64(b"x").encode("utf-8"), capture_output=True,
                             env={**os.environ, "PYTHONIOENCODING": "utf-8", "PYTHONUTF8": "1"})
        self.assertEqual(res.returncode, 1, res.stderr)
        self.assertIn(b"surrogate", res.stdout)
        self.assertNotIn(b"Traceback", res.stderr)

    def test_bidi_controls_in_a_section_are_refused(self):
        for text in ("Edited ‮evil text.", "```\n⁦x\n```"):
            code, obj = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Decisions",
                                      stdin=json.dumps({"markdown": text}))
            self.assertEqual(code, 1, repr(text))
            self.assertIn("bidi", obj["refused"])

    def test_a_list_continuation_before_a_rule_is_no_heading(self):
        code, obj = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Notes",
                                  stdin=json.dumps({"markdown": "- one\n  continued\n---"}))
        self.assertEqual(code, 0, obj)

    def test_short_names_and_invisible_characters_are_refused(self):
        for name, why in {"LONGFI~1.TXT": "short name", "a‮txt.exe": "invisible", "a​b.txt": "invisible",
                          "﻿a.txt": "invisible", "a\ud800.txt": "surrogate", "COM0.txt": "reserved",
                          "LPT¹": "reserved", "\U0001F600" * 61: "longer"}.items():
            code, obj = self.attach(name)
            self.assertEqual(code, 1, name)
            self.assertIn(why, obj["refused"], name)
        self.assertEqual(self.attach("\U0001F600" * 60)[0], 0)
        self.assertEqual(self.attach("draft~a.txt")[0], 0)

    def test_another_name_of_an_existing_file_is_never_overwritten(self):
        self.attach("keep.txt", b"precious")
        real_exists = Path.exists

        def alias_exists(path):
            # the file system resolves 'alias.txt' to keep.txt (as Windows does for a short name)
            return True if path.name == "alias.txt" else real_exists(path)
        Path.exists = alias_exists
        try:
            code, obj = self.attach("alias.txt", b"other")
        finally:
            Path.exists = real_exists
        self.assertEqual(code, 1, obj)
        self.assertIn("another name", obj["refused"])
        self.assertEqual((self.adir() / "keep.txt").read_bytes(), b"precious")

    def test_replacing_a_read_only_attachment_works(self):
        self.attach("ro.txt", b"one")
        os.chmod(self.adir() / "ro.txt", 0o444)
        code, obj = self.attach("RO.txt", b"two", "--on-collision", "replace")
        self.assertEqual(code, 0, obj)
        self.assertEqual((self.adir() / "ro.txt").read_bytes(), b"two")

    def test_attachments_that_is_a_file_is_a_refusal_not_a_traceback(self):
        (self.root / "backlog" / "items" / DISK / "attachments").write_bytes(b"x")
        code, obj = self.attach("a.txt")
        self.assertEqual(code, 1)
        self.assertIn("is a file", obj["refused"])

    def test_wrapped_and_unpadded_base64_is_accepted(self):
        data = bytes(range(200))
        enc = base64.b64encode(data).decode("ascii")
        wrapped = "\n".join(enc[i:i + 76] for i in range(0, len(enc), 76))
        code, obj = self.run_json("--json", "--input-json", "-", "attach", DISK, "--name", "w.bin",
                                  stdin=json.dumps({"base64": wrapped}))
        self.assertEqual(code, 0, obj)
        code, obj = self.run_json("--json", "--input-json", "-", "attach", DISK, "--name", "u.bin",
                                  stdin=json.dumps({"base64": base64.b64encode(b"ab").decode("ascii").rstrip("=")}))
        self.assertEqual(code, 0, obj)
        self.assertEqual((self.adir() / "w.bin").read_bytes(), data)
        self.assertEqual((self.adir() / "u.bin").read_bytes(), b"ab")

    def test_a_refused_numbered_attach_has_no_stored_as_notice(self):
        saved = backlog.ATTACH_MAX_COUNT
        backlog.ATTACH_MAX_COUNT = 1
        try:
            self.attach("f.txt")
            code, obj = self.attach("F.txt", b"x", "--on-collision", "number")
        finally:
            backlog.ATTACH_MAX_COUNT = saved
        self.assertEqual(code, 1)
        self.assertEqual(obj["notices"], [])

    def test_new_refuses_a_text_that_holds_a_section(self):
        code, obj = self.run_json("--json", "--input-json", "-", "new", "--type", "bug", "--severity", "3", "--area", "viewer",
                                  stdin=json.dumps({"title": "Injected", "expected": "x\n\n## Decisions\n\n- injected"}))
        self.assertEqual(code, 1, obj)
        self.assertIn("heading", obj["refused"])
        self.assertFalse((self.root / "backlog" / "items" / "injected").exists())

    def test_heading_variants_markdown_shows_are_refused(self):
        for text in ("- a\r## Approach", " ## Approach", "   # T", "Approach\n---", "Title\n===="):
            code, obj = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Notes",
                                      stdin=json.dumps({"markdown": text}))
            self.assertEqual(code, 1, repr(text))
        for text in ("- a\n---", "| a |\n|---|", "para\n\n---", "    ## indented code"):
            code, obj = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Notes",
                                      stdin=json.dumps({"markdown": text}))
            self.assertEqual(code, 0, repr(text))

    def test_an_unclosed_fence_is_refused(self):
        # it would turn every later section into code: Approach and Notes would vanish
        before = item(self.root, DISK).read_bytes()
        code, obj = self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Decisions",
                                  stdin=json.dumps({"append": "- a\n\n```\nunclosed"}))
        self.assertEqual(code, 1, obj)
        self.assertIn("unclosed", obj["refused"])
        self.assertEqual(item(self.root, DISK).read_bytes(), before)

    def test_decision_count_skips_code(self):
        self.run_json("--json", "--input-json", "-", "body", DISK, "--section", "Decisions",
                      stdin=json.dumps({"markdown": "- one\n\n```\n- not\n* not\n```"}))
        board = self.run_json("board", "--json")[1]
        row = next(r for s in board["sections"] for r in s["rows"] if r.get("slug") == DISK)
        self.assertEqual(row["decisions"], 1)

    def test_removed_imports_ignore_the_users_color_config(self):
        if not shutil.which("git"):
            self.skipTest("git not installed")

        def g(*a):
            subprocess.run(["git", "-C", str(self.root), "-c", "user.name=t", "-c", "user.email=t@t",
                            "-c", "core.autocrlf=false", *a], check=True, capture_output=True)
        for path in self.root.rglob("*"):
            if path.is_file():
                path.write_bytes(path.read_bytes().replace(b"\r\n", b"\n"))
        g("init", "-q")
        g("add", "-A")
        g("commit", "-q", "-m", "fixture")
        slug = backlog.imported_item(backlog.Backlog(self.root), 5)
        self.run_json("--json", "--input-json", "-", "remove", slug, stdin=json.dumps({"reason": "gone"}))
        g("add", "-A")
        g("commit", "-q", "-m", "removed")
        g("config", "color.ui", "always")
        self.assertIn(5, backlog.removed_imports(self.root))


class AttachRefTests(F344):
    """Attachments read from git objects (--ref main): listed with sizes, bytes only on demand."""

    def setUp(self):
        super().setUp()
        if not shutil.which("git"):
            self.skipTest("git not installed")
        adir = self.root / "backlog" / "items" / DISK / "attachments"
        adir.mkdir()
        (adir / "pic.png").write_bytes(b"\x89PNG" + b"\x00" * 100)

        def g(*a):
            subprocess.run(["git", "-C", str(self.root), "-c", "user.name=t", "-c", "user.email=t@t",
                            "-c", "core.autocrlf=false", *a], check=True, capture_output=True)
        g("init", "-q")
        g("symbolic-ref", "HEAD", "refs/heads/main")
        g("add", "-A")
        g("commit", "-q", "-m", "fixture")

    def test_show_from_the_ref_lists_sizes(self):
        files = self.run_json("--ref", "main", "show", DISK, "--json")[1]["files"]
        self.assertEqual(files["attachments"], [{"name": "pic.png", "size": 104}])

    def test_attachment_blobs_are_not_prefetched(self):
        src = backlog.GitSource(self.root, "main")
        path = f"backlog/items/{DISK}/attachments/pic.png"
        self.assertNotIn(src.files[path], src.blobs)
        self.assertEqual(src.read_bytes(self.root / path)[:4], b"\x89PNG")

    def test_attach_with_a_ref_is_refused(self):
        code, out = self.run_tool("--json", "--ref", "main", "--input-json", "-", "attach", DISK, "--name", "a.txt", stdin=b64(b"x"))
        self.assertEqual(code, 2, out)


class GithubIssuesTests(F344):
    LIST = [
        _issue(30, "New one", ["bug"]),
        _issue(5, "Already in the backlog", ["bug"]),
        _issue(31, "A pull request", [], pull_request={}),
        _issue(32, "Duplicate", ["duplicate"]),
        _issue(33, "Docs", ["documentation"]),
        _issue(34, "Idea", ["enhancement"]),
    ]

    def setUp(self):
        super().setUp()
        self.fixture = self.tmp / "gh"
        self.fixture.mkdir()
        page = "repos_tandemcommander_tandemcommander_issues_state_open_per_page_100_page_1.json"
        (self.fixture / page).write_text(json.dumps(self.LIST), encoding="utf-8")
        os.environ["BACKLOG_GITHUB_FIXTURE"] = str(self.fixture)

    def tearDown(self):
        os.environ.pop("BACKLOG_GITHUB_FIXTURE", None)
        super().tearDown()

    def test_lists_every_open_issue_with_the_import_decision(self):
        code, obj = self.run_json("github-issues", "--json")
        self.assertEqual(code, 0, obj)
        rows = {r["number"]: r for r in obj["issues"]}
        self.assertEqual(sorted(rows), [5, 30, 31, 32, 33, 34])
        self.assertIsNone(rows[30]["skip"])
        self.assertEqual((rows[30]["type"], rows[30]["area"]), ("bug", "panels-ui"))
        self.assertIsNotNone(rows[5]["imported"])
        self.assertIn("already imported", rows[5]["skip"])
        self.assertEqual(rows[31]["skip"], "a pull request")
        self.assertTrue(rows[31]["pullRequest"])
        self.assertEqual(rows[32]["skip"], "labelled duplicate")
        self.assertEqual((rows[33]["type"], rows[33]["area"]), ("improvement", "help-docs"))
        self.assertEqual(rows[34]["type"], "feature")
        self.assertEqual(rows[30]["author"], "rep")
        self.assertEqual(rows[30]["url"], "https://github.com/x/30")

    def test_list_equals_the_label_dry_run(self):
        """One rule set: what the list calls new is what a --label dry run would import."""
        labelled = [dict(i, labels=i["labels"] + [{"name": "triage"}]) for i in self.LIST]
        page = "repos_tandemcommander_tandemcommander_issues_state_open_labels_triage_per_page_100_page_1.json"
        (self.fixture / page).write_text(json.dumps(labelled), encoding="utf-8")
        code, obj = self.run_json("github-issues", "--json")
        new = sorted(r["number"] for r in obj["issues"] if r["skip"] is None)
        code, out = self.run_tool("import-github", "--label", "triage", "--dry-run")
        self.assertEqual(code, 0, out)
        would = sorted(int(ln.split("#")[1].split(" ")[0]) for ln in out.split("\n") if ln.startswith("would import #"))
        self.assertEqual(new, would)

    def test_offline_is_a_refusal(self):
        for p in self.fixture.iterdir():
            p.unlink()
        code, out = self.run_tool("github-issues", "--json")
        self.assertEqual(code, 1)
        self.assertIn("cannot list the open issues", out)

    def test_text_output(self):
        code, out = self.run_tool("github-issues")
        self.assertEqual(code, 0, out)
        self.assertIn("#30", out)
        self.assertIn("skip: a pull request", out)

    def test_removed_imports_one_pass(self):
        if not shutil.which("git"):
            self.skipTest("git not installed")

        def g(*a):
            subprocess.run(["git", "-C", str(self.root), "-c", "user.name=t", "-c", "user.email=t@t",
                            "-c", "core.autocrlf=false", *a], check=True, capture_output=True)
        for path in self.root.rglob("*"):  # LF blobs, as the repository has them
            if path.is_file():
                path.write_bytes(path.read_bytes().replace(b"\r\n", b"\n"))
        g("init", "-q")
        g("add", "-A")
        g("commit", "-q", "-m", "fixture")
        slug = backlog.imported_item(backlog.Backlog(self.root), 5)
        self.assertEqual(self.run_json("--json", "--input-json", "-", "remove", slug, stdin=json.dumps({"reason": "gone"}))[0], 0)
        g("add", "-A")
        g("commit", "-q", "-m", "removed")
        removed = backlog.removed_imports(self.root)
        self.assertIn(5, removed)
        self.assertEqual(removed[5], backlog.removed_import(self.root, 5))
        rows = {r["number"]: r for r in self.run_json("github-issues", "--json")[1]["issues"]}
        self.assertIn("imported before", rows[5]["skip"])


if __name__ == "__main__":
    unittest.main()
