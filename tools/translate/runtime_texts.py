"""The texts the program writes into the controls of a dialog at run time (feature 549).

A dialog of a ``.slt`` file shows only what its resource holds. The code puts other texts of the string tables into some
of the controls - "it is not secure" becomes "protected by your Windows account" - and those need room as well.
``runtime_texts.tsv`` names them: module, dialog (``*`` = each one with that control), control, texts, where the text may
reach. The texts are alternatives separated by `` | ``; an alternative is a sum of parts::

    IDS_COPYTO(IDS_PLURAL_X_FILES("9999"))     a string of the table; %s, %d ... are filled in from the brackets
    @("FTP Client")                            the text of the control itself, filled in the same way
    "\\n"                                       a literal text
    IDS_ONE + " " + IDS_TWO                    joined

``-`` in the place of the texts: looked at and left out, the last column says why. The last column ``edge`` = the code
gives the control the room to the right side of the dialog.

:func:`written` finds in the sources what a control gets; the test ``test_every_written_text_is_in_the_table`` compares.
"""

from __future__ import annotations

import re
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path

TABLE = Path(__file__).with_name("runtime_texts.tsv")
_DEFINE = re.compile(r"#define\s+(\w+)\s+(\d+)")
_TOKEN = re.compile(r'\s*("(?:\\.|[^"\\])*"|\w+|[@(),+|])')
_FORMAT = re.compile(r"%(?:%|[-+0# ]*\d*(?:\.\d+)?(?:I64|ll|l|h)?[sduxXc])")
_PLURAL = re.compile(r"\{([^{}]*)\}")


@dataclass(frozen=True)
class Entry:
    module: str
    dialog: str
    control: str
    texts: tuple    # the alternatives, each a tuple of parts; () = left out
    note: str


def _parse(source: str) -> tuple:
    tokens, at = [], 0
    while source[at:].strip():
        m = _TOKEN.match(source, at)
        if not m:
            raise ValueError(f"not understood: {source[at:]!r}")
        tokens.append(m[1])
        at = m.end()
    tokens.append("")

    def total():
        parts = [part()]
        while tokens[0] == "+":
            tokens.pop(0)
            parts.append(part())
        return tuple(parts)

    def part():
        name, args = tokens.pop(0), []
        if name[:1] == '"':
            return name[1:-1].replace("\\n", "\n").replace('\\"', '"')
        if not re.fullmatch(r"@|IDS_\w+", name):
            raise ValueError(f"not a text: {name!r} in {source!r}")
        if tokens[0] == "(":
            while tokens.pop(0) in ("(", ","):
                args.append(total())
        return name, tuple(args)

    out = [total()]
    while tokens[0] == "|":
        tokens.pop(0)
        out.append(total())
    if tokens != [""]:
        raise ValueError(f"not understood: {tokens} in {source!r}")
    return tuple(out)


@lru_cache(None)
def entries(module: str) -> tuple[Entry, ...]:
    out = []
    for line in TABLE.read_text(encoding="utf-8").splitlines():
        if line.strip() and not line.startswith("#"):
            mod, dialog, control, texts, note = (line.split("\t") + [""])[:5]
            if mod == module:
                out.append(Entry(mod, dialog, control, () if texts == "-" else _parse(texts), note))
    return tuple(out)


def _longest(text: str) -> str:
    """``{!}%d file{s|0||1|s}`` -> the longest of its forms."""
    return _PLURAL.sub(lambda m: "" if m[1] == "!" else max(m[1].split("|")[::2], key=len), text)


def make(alternative: tuple, strings, own: str) -> str:
    """The text of one alternative. ``strings`` = symbol -> text, ``own`` = the text of the control."""
    out = ""
    for part in alternative:
        if isinstance(part, str):
            out += part
            continue
        name, args = part
        text, values = own if name == "@" else strings(name), [make(a, strings, own) for a in args]
        if text.startswith("{!}"):
            text = _longest(text)
        out += _FORMAT.sub(lambda m: "%" if m[0] == "%%" else values.pop(0) if values else m[0], text) if args else text
    return out


@lru_cache(None)
def symbols(lang_dir: Path) -> dict[str, int]:
    out = {"IDOK": 1, "IDCANCEL": 2}
    for p in sorted([*lang_dir.glob("*.rh*"), *lang_dir.parent.glob("*.rh*")]):
        out.update((m[1], int(m[2])) for m in _DEFINE.finditer(p.read_text(encoding="utf-8-sig", errors="replace")))
    return out


def for_dialog(module: str, lang_dir: Path, dialog: int) -> dict[int, list[tuple[tuple, str]]]:
    """Control id -> its alternatives with their note, for one dialog of a module."""
    ids, out = symbols(lang_dir), {}
    for e in entries(module):
        if e.dialog == "*" or ids[e.dialog] == dialog:
            out.setdefault(ids[e.control], []).extend((t, e.note) for t in e.texts)
    return out


# ---------------------------------------------------------------------------
# What the sources write
# ---------------------------------------------------------------------------

_CALL = re.compile(r"\b(?:Sal|Spl)?(?:SetDlgItemText|SetWindowText)(?:U8|W|A)?\s*\(")


def _arguments(text: str, at: int) -> list[str]:
    depth, quote, out, i = 0, "", [""], at
    while i < len(text):
        c = text[i]
        if quote:
            out[-1] += c
            if c == "\\":
                i += 1
                out[-1] += text[i]
            elif c == quote:
                quote = ""
        elif c in "\"'":
            quote = c
            out[-1] += c
        elif c in "([{":
            depth += 1
            out[-1] += c if depth > 1 else ""
        elif c in ")]}":
            depth -= 1
            if not depth:
                break
            out[-1] += c
        elif c == "," and depth == 1:
            out.append("")
        else:
            out[-1] += c
        i += 1
    return [a.strip() for a in out]


def written(source_dir: Path, deep: bool) -> set[tuple[str, str]]:
    """(control, string) of each call that names both: SetDlgItemText*(dlg, IDC_X, LoadStr*(IDS_Y))."""
    out = set()
    for p in sorted(source_dir.glob("**/*.cpp" if deep else "*.cpp")):
        text = re.sub(r'"(?:\\.|[^"\\\n])*"|/\*.*?\*/|//[^\n]*', lambda m: m[0] if m[0][0] == '"' else " ",
                      p.read_text(encoding="utf-8-sig", errors="replace"), flags=re.S)
        for m in _CALL.finditer(text):
            a = _arguments(text, m.end() - 1)
            item = "DlgItem" in m[0]
            if len(a) != (3 if item else 2):
                continue
            control = a[1] if item else (re.search(r"GetDlgItem\(\s*[^,]+,\s*(\w+)", a[0]) or [""] * 2)[1]
            if re.fullmatch(r"ID\w+", control):
                out |= {(control, s) for s in re.findall(r"\bIDS_\w+", a[-1]) if "LoadStr" in a[-1]}
    return out
