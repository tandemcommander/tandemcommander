"""Check: a translated menu never gives two popups one caption whose English differs.

Feature 517. The merge once keyed every menu popup by the id 0 they all carry,
so every popup of a menu received the caption of the last one - the Czech
internal viewer had seven menus called "Nápověda". A user cannot tell such
menus apart, so this is checked wherever translations are produced or consumed:

* ``translate.merge`` reports it per section and exits 1 (after writing, so a
  pin in ``translations/ui-overrides.json`` can resolve it);
* ``python -m translate.menucheck`` checks committed translations (every
  language folder, also the disabled ones) or a folder of ``.slt`` files
  exported from built ``.slg`` modules;
* ``src/vcxproj/build_langs.ps1`` runs it on every language-module build.

The English captions come from the exported English templates
(``build_langs.cmd --export-templates``); a missing template is an error, never
a pass. Contract: ``specs/517-menu-popup-captions/contracts/menucheck-cli.md``.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

from . import REPO_ROOT, TRANSLATIONS_DIR
from .match import section_slots
from .slt import Section, SltError, load

DEFAULT_TEMPLATES = REPO_ROOT / "build" / "tandemcommander" / "translator" / "templates"


def normalize(caption: str) -> str:
    """A caption as a user reads it: no accelerator marker, case-insensitive."""
    return caption.replace("&&", "\0").replace("&", "").replace("\0", "&").strip().casefold()


def _popups(section: Section) -> dict[object, str]:
    """``{popup slot: caption}`` - a popup's identity is the merge's (feature 517)."""
    slots = section_slots(section)
    return {slots[i]: row.text for i, row in enumerate(section.rows) if row.entry_id == 0}


def repeated_popup_captions(template: Section, translated: Section) -> list[str]:
    """Findings for one ``[MENU n]`` section (empty when it is fine).

    Popups are paired with their English by identity (anchor + rank), not by
    position. Two popups whose translated captions are equal while their
    English captions differ are a finding. A translated popup the template does
    not have (a stale translation of a disabled language, which is never
    merged) cannot be paired and is not compared.
    """
    english = _popups(template)
    local = [(slot, text) for slot, text in _popups(translated).items() if slot in english]
    out: list[str] = []
    first_by_caption: dict[str, object] = {}
    for slot, text in local:
        first = first_by_caption.setdefault(normalize(text), slot)
        if first != slot and normalize(english[first]) != normalize(english[slot]):
            out.append(f'[MENU {translated.number}]: "{text}" for "{english[first]}" and "{english[slot]}"')
    return out


def check_file(template_path: Path, translated_path: Path) -> list[str]:
    """Findings for one translated module file against its English template."""
    template = load(template_path)
    translated = load(translated_path)
    english = {s.number: s for s in template.sections if s.kind == "MENU"}
    out: list[str] = []
    for section in translated.sections:
        if section.kind != "MENU":
            continue
        tpl = english.get(section.number)
        if tpl is not None:  # a menu the template no longer has is stale, not compared
            out += repeated_popup_captions(tpl, section)
    return out


def _enabled_module_names() -> list[str]:
    from .config import load_enabled_modules
    return [m.name for m in load_enabled_modules()]


def safe_output() -> None:
    """Never die printing a finding: a redirected stream (build_langs.ps1 captures this output)
    uses the ANSI code page, which cannot encode most captions - write those as escapes."""
    for stream in (sys.stdout, sys.stderr):
        try:
            stream.reconfigure(errors="backslashreplace")
        except (AttributeError, ValueError):
            pass


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(
        prog="translate-menucheck",
        description="Fail when a translated menu gives two popups the same caption although "
                    "their English captions differ (feature 517).",
    )
    ap.add_argument("--templates", type=Path, default=None,
                    help="folder of English <module>.slt templates "
                         "(default build/tandemcommander/translator/templates)")
    ap.add_argument("--translations", type=Path, default=None,
                    help="root of <language>/<module>.slt (default translations/; a folder "
                         "exported from built .slg modules works too)")
    ap.add_argument("--module", action="append", default=[],
                    help="restrict to a module (repeatable; default every enabled module)")
    ap.add_argument("--language", action="append", default=[],
                    help="restrict to a language folder (repeatable; default every folder)")
    args = ap.parse_args(argv)
    safe_output()

    templates = args.templates or DEFAULT_TEMPLATES
    root = args.translations or TRANSLATIONS_DIR
    if not root.is_dir():
        print(f"menucheck: error: no translations folder {root}", file=sys.stderr)
        return 2
    modules = args.module or _enabled_module_names()
    languages = args.language or sorted(p.name for p in root.iterdir() if p.is_dir())

    findings: list[str] = []
    files = 0
    missing: list[str] = []
    for module in modules:
        template_path = templates / f"{module}.slt"
        if not template_path.is_file():
            missing.append(module)
            continue
        for language in languages:
            path = root / language / f"{module}.slt"
            if not path.is_file():
                continue
            files += 1
            try:
                found = check_file(template_path, path)
            except (SltError, UnicodeDecodeError, ValueError) as e:
                found = [f"unreadable: {e}"]
            findings += [f"{language}/{module} {f}" for f in found]

    for line in findings:
        print(line)
    print(f"menucheck: {len(findings)} finding(s) in {files} file(s)")
    if missing:
        print(f"menucheck: error: no English template for {', '.join(missing)} in {templates} "
              "(run src\\vcxproj\\build_langs.cmd --export-templates)", file=sys.stderr)
        return 2
    return 1 if findings else 0


if __name__ == "__main__":
    raise SystemExit(main())
