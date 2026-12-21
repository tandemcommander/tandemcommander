"""One-off data repair of feature 517: restore the menu popup captions the merge collapsed.

Before 517 the merge keyed every menu popup by the id 0 they all carry, so every popup of a menu got
the caption of the last one (66 menus = 6 menus x 11 language folders). The captions as translated
by people are in 3945ecf7 (the Open Salamander import) under the same paths; the English popup
captions of these menus are identical then and now (fix-log), so popup k of a menu then is popup k now.

For every language folder (also the disabled ones) and every module:

* in each [MENU n] with 2+ popups whose popup count matches 3945ecf7:
  - an original caption that differs from its English (state 1) is restored, provenance `human`;
  - an original equal to its English is no translation (the merge's own rule): the LAST popup keeps
    its current text and provenance (the collapsed text IS the translation of the last popup), any
    other becomes English with state 0, provenance `english_fallback` - the merge translates it for
    an enabled language; a disabled language keeps it untranslated (no DeepL for languages that do not
    ship, feature 039);
* the `.origin` sidecar moves to the popup keys of feature 517: every `MENU:<n>:0` is removed; a menu
  with a single popup keeps its provenance under `MENU:<n>:#popup:<anchor>:0`.

Usage (repository root): python specs/517-menu-popup-captions/probe/restore_popup_captions.py <templates dir> [--dry-run]
"""

import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))

from translate.match import origin_key, section_keys  # noqa: E402
from translate.slt import load, parse  # noqa: E402

ORIGINAL = "3945ecf7"


def original(rel: str):
    r = subprocess.run(["git", "-C", str(ROOT), "show", f"{ORIGINAL}:{rel}"], capture_output=True)
    if r.returncode != 0:
        return None
    data = r.stdout.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
    return parse(data, f"{ORIGINAL}:{rel}")


def main() -> int:
    templates = Path(sys.argv[1])
    dry = "--dry-run" in sys.argv
    report: list[str] = []
    totals = {"restored": 0, "kept": 0, "gap": 0, "single": 0, "removed_keys": 0}
    for lang_dir in sorted(p for p in (ROOT / "translations").iterdir() if p.is_dir()):
        for slt_path in sorted(lang_dir.glob("*.slt")):
            module = slt_path.stem
            rel = f"translations/{lang_dir.name}/{module}.slt"
            cur = load(slt_path)
            origin_path = slt_path.with_suffix(".origin")
            origin = json.loads(origin_path.read_text(encoding="utf-8")) if origin_path.is_file() else None
            old = dict(origin) if origin is not None else {}
            tpl_path = templates / f"{module}.slt"
            tpl = load(tpl_path) if tpl_path.is_file() else None
            orig = None
            changed = False
            new_origin = dict(old)
            for section in cur.sections:
                if section.kind != "MENU":
                    continue
                keys = section_keys(section)
                pop_idx = [i for i, r in enumerate(section.rows) if r.entry_id == 0]
                legacy_key = f"MENU:{section.number}:0"
                had = legacy_key in old
                new_origin.pop(legacy_key, None)
                if had:
                    totals["removed_keys"] += 1
                if not pop_idx:
                    continue
                if len(pop_idx) == 1:
                    if had:
                        new_origin[origin_key(keys[pop_idx[0]])] = old[legacy_key]
                        totals["single"] += 1
                    continue
                if orig is None:
                    orig = original(rel) or "none"
                if tpl is None:
                    report.append(f"SKIP {rel} [MENU {section.number}]: no template")
                    continue
                t_sec = next((s for s in tpl.sections if s.kind == "MENU" and s.number == section.number), None)
                t_pops = [r for r in t_sec.rows if r.entry_id == 0] if t_sec else []
                if orig == "none":
                    # No human translation ever existed (ukrainian was machine-translated from
                    # scratch in 038): every original counts as untranslated English.
                    o_pops = [type(r)(numbers=[0, 0], text=r.text) for r in t_pops]
                else:
                    o_sec = next((s for s in orig.sections if s.kind == "MENU" and s.number == section.number), None)
                    o_pops = [r for r in o_sec.rows if r.entry_id == 0] if o_sec else []
                if not (len(o_pops) == len(t_pops) == len(pop_idx)):
                    report.append(f"SKIP {rel} [MENU {section.number}]: popups now {len(pop_idx)}, "
                                  f"original {len(o_pops)}, template {len(t_pops)}")
                    continue
                parts = []
                for k, i in enumerate(pop_idx):
                    row = section.rows[i]
                    key = origin_key(keys[i])
                    eng = t_pops[k].text
                    o = o_pops[k]
                    if o.state == 1 and o.text and o.text != eng:
                        if row.text != o.text or row.state != 1:
                            changed = True
                        row.text = o.text
                        row.numbers[-1] = 1
                        new_origin[key] = "human"
                        totals["restored"] += 1
                        parts.append(f"{eng!r}->{o.text!r}")
                    elif k == len(pop_idx) - 1:
                        new_origin[key] = old.get(legacy_key, "human")
                        totals["kept"] += 1
                        parts.append(f"{eng!r}=kept {row.text!r} ({new_origin[key]})")
                    else:
                        changed = changed or row.text != eng or row.state != 0
                        row.text = eng
                        row.numbers[-1] = 0
                        new_origin[key] = "english_fallback"
                        totals["gap"] += 1
                        parts.append(f"{eng!r}=GAP (original {o.text!r})")
                report.append(f"{lang_dir.name}/{module} [MENU {section.number}]: " + "; ".join(parts))
            if dry:
                continue
            if changed:
                cur.write(slt_path)
            if origin is not None and new_origin != old:
                origin_path.write_text(json.dumps(new_origin, indent=0, sort_keys=True, ensure_ascii=False),
                                       encoding="utf-8")
    print("\n".join(report))
    print(totals)
    return 1 if any(line.startswith("SKIP") for line in report) else 0


if __name__ == "__main__":
    raise SystemExit(main())
