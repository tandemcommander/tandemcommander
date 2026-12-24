"""Access keys that stand twice in a menu or a row of buttons made of strings (feature 549).

Most menus of the program are no ``[MENU]`` resource: the code builds them from the string table and says so in an array
``MENU_TEMPLATE_ITEM Name[] = { {MNTT_PB, ...}, {MNTT_IT, IDS_...}, ..., {MNTT_PE} };`` - used by the program itself, or
written in a comment beside the calls that build the menu (also for the buttons of a message box). This module reads the
arrays of the sources and the calls that add an item to a menu (``calls``: ``SalAppendMenuU8``, the Git Client's ``GcMenuAdd``,
``AddMenuItem`` of a plug-in, ...) and compares the keys of each menu in every language::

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
# one call that adds an item: its first argument is the menu, or the object before "->" or "." is
_CALL = re.compile(r"\b(?:\w*(?:Append|Insert)Menu(?:Text)?(?:U8|W|A)?|GcMenuAdd(?:Sub)?|item)\s*\(\s*(?P<menu>\w+)\s*,(?P<item>[^;{}]*)"
                   r"|\b(?P<plugin>\w+)->Add(?P<kind>MenuItem|SubmenuStart|SubmenuEnd)\w*\s*\((?P<text>[^;{}]*)"
                   r"|\bsub\((?P<sub>IDS_\w+)\)"
                   r"|\b(?P<form>\w+)\.Add(?P<field>[A-Z]\w*)\((?P<label>[^;]*)"
                   r"|\bCGcForm\s+(?P<newform>\w+);"
                   r"|\b(?P<newmenu>\w+)\s*=\s*Create(?:Popup)?Menu\s*\(\s*\)"
                   r"|(?P<end>\bbreak;|\breturn\b[^;]*;|^\})", re.M)
_BUTTONS = re.compile(r"\bDIALOG_\w+\s*,\s*\w*(?:LoadStr\w*|Str)\((IDS_\w+)")
# the standard buttons of a message box (src/msgbox.cpp) and the texts of its check box, which stands with Yes and No
_YESNO = ["IDS_BUTTON_YES", "IDS_BUTTON_NO"]
_BOXES = [_YESNO, ["IDS_BUTTON_ABORT", "IDS_BUTTON_RETRY", "IDS_BUTTON_IGNORE"], ["IDS_BUTTON_TRY", "IDS_BUTTON_CONTINUE"],
          ["IDS_BUTTON_CONTINUE", "IDS_BUTTON_ABORT"]]
_CHECK = re.compile(r"^IDS_\w*(?:DONT_?SHOW|DONOTSHOW|_AGAIN$|_NOASK$|CREATEPATH_CNFRM|ESC_CLOSE2|ALWAYS\w*CLOSE|ALWAYSRECONNECT|WARNWHENCONLOST)")
_LIST = re.compile(r"\b(\w+)\[\w*\]\s*=\s*\{([^{}]*\bIDS_[^{}]*)\}")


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


def calls(text: str) -> list[tuple[str, list[str]]]:
    """``(name of the menu, symbols)`` of the menus, the windows of the Git Client (``CGcForm``: one menu for each page, with the
    buttons of the window) and the rows of own buttons of a message box, all built by calls. A menu ends where its variable
    gets a new one, at the end of the function and at ``break`` / ``return`` (the cases of a ``switch`` build menus of their
    own); a window ends at the end of the function. ``a ? IDS_X : IDS_Y`` gives two menus, one with each."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = "\n".join(line.split("//")[0] for line in text.splitlines())
    lists = {m[1]: re.findall(r"\bIDS_\w+", m[2]) for m in _LIST.finditer(text)}
    out: list[tuple[str, list[list[str]]]] = []  # each item is the list of its alternatives
    open_menus: dict[str, list[list[str]]] = {}
    parents: list[tuple[str, list[list[str]]]] = []  # the menus around a submenu of AddSubmenuStart ... AddSubmenuEnd
    forms: dict[str, tuple[list[list[list[str]]], list[list[str]]]] = {}  # the pages and the buttons

    def close_forms() -> None:
        for name, (pages, buttons) in forms.items():
            out.extend((name, page + buttons) for page in pages)
        forms.clear()

    for m in _CALL.finditer(text):
        items = [s for s in [re.findall(r"\bIDS_\w+", m["item"] or m["text"] or m["label"] or m["sub"] or "")] if s]
        if m["end"]:
            out += [*open_menus.items(), *parents]
            open_menus, parents = {}, []
            if m["end"] == "}":
                close_forms()
        elif m["newform"]:
            if m["newform"] in forms:
                close_forms()
            forms[m["newform"]] = ([[]], [])
        elif m["form"]:
            if m["form"] in forms:
                pages, buttons = forms[m["form"]]
                if m["field"] == "Page":
                    pages.append([])
                else:
                    (buttons if m["field"] == "Button" else pages[-1]).extend([i[:1] for i in items] if m["field"] == "Combo" else items)
        elif m["newmenu"]:
            if m["newmenu"] in open_menus:
                out.append((m["newmenu"], open_menus.pop(m["newmenu"])))
        elif m["kind"] == "SubmenuEnd":
            out.append((m["plugin"], open_menus.pop(m["plugin"], [])))
            if parents:
                open_menus.update([parents.pop()])
        else:
            menu = m["menu"] or m["plugin"] or "bar"
            items += [[s] for name in re.findall(r"\b(\w+)\[", m["item"] or "") for s in lists.get(name, [])]
            open_menus.setdefault(menu, []).extend(items)
            if m["kind"] == "SubmenuStart":
                parents.append((menu, open_menus.pop(menu)))
    out += [*open_menus.items(), *parents]
    close_forms()
    out += [("message box", [[s] for s in _BUTTONS.findall(statement)]) for statement in text.split(";")]
    return [(name, [item[min(n, len(item) - 1)] for item in menu]) for name, menu in out if len(menu) > 1
            for n in range(max(len(item) for item in menu))]


def check_boxes(text: str) -> list[tuple[str, list[str]]]:
    """The text of a check box in a message box with the buttons around it: its own ones, else Yes and No when it has them."""
    lines = [line.split("//")[0] for line in text.splitlines()]
    out = []
    for i, line in enumerate(lines):
        for check in re.findall(r"\bIDS_\w+", line):
            if _CHECK.search(check):
                shown = [n for n in range(max(i - 12, 0), min(i + 30, len(lines))) if re.search(r"MessageBoxEx\(|\bExecute\(|^\}\s*$", lines[n])]
                first = max([n + 1 for n in shown if n < i], default=max(i - 12, 0))
                around = "\n".join(lines[first : min([n + 1 for n in shown if n >= i], default=i + 1)])
                standard = "AliasBtnNames" not in around and re.search(r"\bM(?:SGBOXEX|B)_YESNO", around)
                box = _BUTTONS.findall(around) or (_YESNO if standard else [])
                out.append(("check box of a message box", [check, *(b for b in box if b != check)]))
    return [(name, menu) for name, menu in out if len(menu) > 1]


@lru_cache(None)
def menus(module: Module) -> list[tuple[str, list[str]]]:
    base = module.rh_path.parent.parent
    out = []
    for path in sorted(p for p in base.rglob("*") if p.suffix in (".cpp", ".h")):
        if not module.is_app or "plugins" not in path.relative_to(base).parts:
            text = path.read_text(encoding="utf-8-sig", errors="replace")
            out += [(f"{path.name} {name}", menu) for name, menu in arrays(text) + calls(text) + check_boxes(text)]
    return out + ([("message box", box) for box in _BOXES] if module.is_app else [])


@lru_cache(None)
def _core() -> Module:
    return next(m for m in load_enabled_modules() if m.is_app)


def strings(module: Module, folder: Path) -> dict[str, str]:
    """The strings of the module by symbol; the standard buttons of a message box come from the program's own module."""
    names = load_symbols(module)
    own = {names[r.numbers[0]]: r.text for s in load(folder / f"{module.name}.slt").sections if s.kind == "STRINGTABLE"
           for r in s.rows if r.numbers[0] in names}
    return own if module.is_app else {k: v for k, v in strings(_core(), folder).items() if k.startswith("IDS_BUTTON_")} | own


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
