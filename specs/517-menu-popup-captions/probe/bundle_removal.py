"""Feature 517, real-data check of the bundle re-key: remove one [STRINGTABLE n] section from the
salamand English template (renumbering the later sections as the Translator would) and match every
enabled language's committed salamand.slt + .origin against it.

Before 517 (`python bundle_removal.py <tools dir of main> <templates dir>`) every string of every later
bundle is a gap; after it 0 gaps, and the removed bundle's rows are discarded.

Usage: python specs/517-menu-popup-captions/probe/bundle_removal.py <tools dir> <templates dir> [<section ordinal to remove>]
"""

import json
import sys
from pathlib import Path

sys.path.insert(0, sys.argv[1])
from translate.match import match  # noqa: E402
from translate.slt import load  # noqa: E402

ROOT = Path(__file__).resolve().parents[3]
template = load(Path(sys.argv[2]) / "salamand.slt")
remove = int(sys.argv[3]) if len(sys.argv) > 3 else 40
strings = [s for s in template.sections if s.kind == "STRINGTABLE"]
gone = next(s for s in strings if s.number == remove)
template.sections.remove(gone)
for s in template.sections:
    if s.kind == "STRINGTABLE" and s.number > remove:
        s.number -= 1
later = sum(len(s.rows) for s in template.sections if s.kind == "STRINGTABLE" and s.number >= remove)
print(f"removed [STRINGTABLE {remove}] ({len(gone.rows)} rows); {later} rows in later bundles renumbered")
for lang in ["czech", "german", "french", "dutch", "hungarian", "romanian", "slovak", "spanish"]:
    legacy = load(ROOT / "translations" / lang / "salamand.slt")
    origin = json.loads((ROOT / "translations" / lang / "salamand.origin").read_text(encoding="utf-8"))
    plan, stats = match(template, legacy, origin)
    print(f"{lang:10} {stats.as_row()}")
