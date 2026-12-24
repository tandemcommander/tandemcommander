"""Access keys that stand twice in a menu or a row of buttons made of strings (feature 549).

Most menus of the program are no ``[MENU]`` resource: the code builds them from the string table and says so in an array
``MENU_TEMPLATE_ITEM Name[] = { {MNTT_PB, ...}, {MNTT_IT, IDS_...}, ..., {MNTT_PE} };`` - used by the program itself, or
written in a comment beside the calls that build the menu (also for the buttons of a message box). This module reads the
arrays of the sources and compares the keys of each menu in every language::

    python -m translate.menukeys [language ...] [--free]      (from tools/)

A pair of items is a finding when both have the same key and the two English texts have different ones (some arrays list
alternatives that never show together; the English gives those one key on purpose). ``--free`` adds the letters that no menu
of the text uses. Exit code 1 with a finding. ``tools/test_translate_fit.py`` runs it for all languages.
"""

from __future__ import annotations

import re
import sys
from collections import defaultdict
from functools import lru_cache
from itertools import combinations
from pathlib import Path

from . import TRANSLATIONS_DIR
from .config import Module, load_enabled_modules
from .menucheck import DEFAULT_TEMPLATES
from .slt import load
from .uicontext import load_symbols
from .validate import key_spots, split_accel, split_shortcut

_ARRAY = re.compile(r"MENU_TEMPLATE_ITEM\s+(\w+)\[\]\s*=\s*\{(.*?)\};", re.S)
_ITEM = re.compile(r"\bMNTT_(PB|PE|IT|SP)\b\s*,?\s*(\w*)")


def arrays(text: str) -> list[tuple[str, list[str]]]:
    """``(name of the array, symbols)`` of every menu in ``text``; a submenu is a menu of its own and an item of its parent."""
    out = []
    for m in _ARRAY.finditer(text):
        open_menus: list[list[str]] = []
        body = "\n".join(line for line in m[2].splitlines() if not line.lstrip().startswith("//"))
        for kind, symbol in _ITEM.findall(body):
            if kind == "PE":
                if open_menus:
                    out.append((m[1], open_menus.pop()))
                continue
            if symbol.startswith("IDS_") and open_menus:
                open_menus[-1].append(symbol)
            if kind == "PB":
                open_menus.append([])
        out += [(m[1], menu) for menu in open_menus]
    return [(name, menu) for name, menu in out if len(menu) > 1]


@lru_cache(None)
def menus(module: Module) -> list[tuple[str, list[str]]]:
    base = module.rh_path.parent.parent
    out = []
    for path in sorted(p for p in base.rglob("*") if p.suffix in (".cpp", ".h")):
        if not module.is_app or "plugins" not in path.relative_to(base).parts:
            out += [(f"{path.name} {name}", menu) for name, menu in arrays(path.read_text(encoding="utf-8-sig", errors="replace"))]
    return out


def strings(module: Module, folder: Path) -> dict[str, str]:
    names = load_symbols(module)
    return {names[r.numbers[0]]: r.text for s in load(folder / f"{module.name}.slt").sections if s.kind == "STRINGTABLE"
            for r in s.rows if r.numbers[0] in names}


def key(text: str) -> str:
    return (split_accel(split_shortcut(text)[0])[1] or "").lower()


def doubled(module: Module, folder: Path, templates: Path = DEFAULT_TEMPLATES) -> list[tuple[str, str, str, str]]:
    """``(menu, first symbol, second symbol, key)``."""
    english, local = strings(module, templates), strings(module, folder)
    out = []
    for name, menu in menus(module):
        for a, b in combinations(dict.fromkeys(s for s in menu if s in local and s in english), 2):
            if key(local[a]) and key(local[a]) == key(local[b]) and key(english[a]) != key(english[b]):
                out.append((name, a, b, key(local[a])))
    return out


def free(module: Module, folder: Path, symbol: str) -> str:
    """The letters of the text of ``symbol`` that are no key in any menu it stands in."""
    local = strings(module, folder)
    used = {key(local[s]) for _, menu in menus(module) if symbol in menu for s in menu if s != symbol and s in local}
    clean = split_accel(split_shortcut(local[symbol])[0])[0]
    return "".join(dict.fromkeys(clean[i].lower() for i in key_spots(clean) if clean[i].lower() not in used))


def main(argv: list[str]) -> int:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    languages = [a for a in argv if not a.startswith("-")] or sorted(p.name for p in TRANSLATIONS_DIR.iterdir() if p.is_dir())
    total = 0
    for language in languages:
        folder = TRANSLATIONS_DIR / language
        for module in load_enabled_modules():
            pairs = defaultdict(set)
            for menu, a, b, letter in doubled(module, folder):
                pairs[a, b, letter].add(menu)
            local = strings(module, folder)
            for (a, b, letter), where in pairs.items():
                total += 1
                print(f"{language}/{module.name} {letter!r}: {a} {local[a]!r}, {b} {local[b]!r} ({', '.join(sorted(where))})")
                if "--free" in argv:
                    print("      ", *(f"{s}: {free(module, folder, s)}" for s in (a, b)))
    print(f"menukeys: {total} finding(s)")
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
