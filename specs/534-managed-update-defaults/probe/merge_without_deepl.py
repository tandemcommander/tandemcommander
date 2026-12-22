"""Feature 534 (copy of 531): the merge of a module with the DeepL quota exhausted (HTTP 456).
The project's own merge runs unchanged; only its client is replaced by one that never uses the
network: it answers a text that the module's committed .slt already translates and leaves the rest
to the pins of translations/ui-overrides.json. Run from tools/: python <this file> <templates> <module>"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path.cwd()))
from translate import merge  # noqa: E402
from translate.slt import load  # noqa: E402

FOLDERS = {v: k for k, v in merge.TARGET_CODES.items()}
templates = Path(sys.argv[1])
module = sys.argv[2]


class Local:
    sent_chars = 0

    def usage(self):
        return type("U", (), {"remaining": 0, "limit": 0})()

    def translate_all(self, gaps, code, progress=None):
        old = load(Path("../translations") / FOLDERS[code] / (module + ".slt"))
        tpl = load(templates / (module + ".slt"))
        english = {(s.kind, s.number, r.entry_id): r.text for s in tpl.sections for r in s.rows}
        known = {}
        for s in old.sections:
            for r in s.rows:
                e = english.get((s.kind, s.number, r.entry_id))
                if e and r.text and r.text != e:
                    known.setdefault(e, r.text)
        out = {g: known[g[1]] for g in gaps if g[1] in known}
        print("\n  local:", {g[1]: known.get(g[1], "- (pin)") for g in gaps})
        return out


merge.Client = lambda **k: Local()
merge.load_key = lambda *a: ""
sys.argv = ["merge", "--module", module, "--templates", str(templates), "--formality", "prefer_more", "--budget", "6064"]
sys.exit(merge.main())
