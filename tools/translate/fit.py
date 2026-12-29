"""Lays out a translated dialog so that its texts fit (feature 549).

:mod:`translate.layout` ``widen`` only lets a control grow to the right into free space, by an estimated width. That
leaves hundreds of clipped labels in a language with long words. This pass does more, from the English geometry of the template and with widths measured by GDI:

* the line behind a heading starts later;
* a text pushes what stands right (or left) of it: an edit, a combo or a list gives up a part of its width, a text the
  room it does not need, and what cannot shrink moves into a free gap. Controls that start in one column stay in one
  column, and buttons that stand above each other keep one width;
* a text of several lines may also grow downwards into free space;
* a dialog that is a window of its own (no page of a settings window) gets wider when that is not enough.

The texts the program writes into a control at run time (``runtime_texts.tsv``) count like the text of the resource.

Nothing leaves the dialog or the group box it stands in, nothing overlaps that did not before (such a step is undone),
and what still does not fit is reported for a shorter wording. Off Windows nothing can be measured: the caller then
falls back to ``widen``.
"""

from __future__ import annotations

import ctypes
import re
import sys
from dataclasses import dataclass, replace
from functools import lru_cache
from pathlib import Path

from . import runtime_texts
from .config import TRANSLATIONS_DIR, Module
from .slt import Section, load

#: The font of every dialog template (feature 570). Letters it does not have (Chinese) come from the font Windows links to it, one em wide in each.
FACE = "Segoe UI"
#: Every scaling Windows offers from 100 % to 350 %: the letters do not grow evenly with it.
DPIS = (96, 120, 144, 168, 192, 216, 240, 288, 336)
#: Points: 9 to 13 follow the text size of Windows (100 to 150 %), 7 and 8 are for a dialog that would not fit its screen (src/common/saluitext.h).
POINTS = (7, 8, 9, 10, 11, 12, 13)
#: What the program never uses: its letters are too wide for its dialog units (SalUiNextPoints).
SKIPPED = ((8, 96), (8, 120))
SIZES = tuple((p, d) for p in POINTS for d in DPIS if (p, d) not in SKIPPED)
MARGIN = 4
PAGE_MARGIN = 1  #: of a page inside another window, which has a margin of its own
GAP = 2

_STMT = re.compile(r"^\s*(CONTROL|LTEXT|RTEXT|CTEXT|EDITTEXT|COMBOBOX|LISTBOX|PUSHBUTTON|DEFPUSHBUTTON|GROUPBOX|ICON|"
                   r"AUTOCHECKBOX|AUTORADIOBUTTON|CHECKBOX|RADIOBUTTON|STATE3|AUTO3STATE|SCROLLBAR)\b")
_DIALOG = re.compile(r"^(\w+)\s+DIALOG(?:EX)?\b")
_DEFINE = re.compile(r"#define\s+(\w+)\s+(\d+)")
#: CButton of the core, AttachButton of the plug-ins. Its part for the arrow: CButton::PaintFace in src/gui.cpp
_ARROW = re.compile(r"(?:new CButton|->AttachButton)\(\s*\w+\s*,\s*(\w+)\s*,[^;]*BTF_(DROPDOWN|RIGHTARROW|MORE)\b")
ARROW_PIXELS = 16


@dataclass(frozen=True)
class Kind:
    """What a control is: text / right / center (a static with a text), line, check, push, group, edit, combo, other."""
    name: str
    wraps: bool = False  # a static or a field without a scroll bar that breaks its text into lines
    arrow: int = 0       # a button the program draws with an arrow behind its text: the pixels of that part at 96 DPI
    dummy: bool = False  # its text in the resource is only a place holder
    closed: str = ""     # the name of a drop-down list without an edit: it shows whole texts of the program


class Controls(list):
    """The kinds of the controls of one dialog; ``child`` = a page of a fixed size inside another window."""
    child = False
    runtime: dict[int, list] = {}  #: control id -> what runtime_texts.for_dialog says
    names: dict[str, int] = {}


def _kind(stmt: str) -> Kind:
    word = _STMT.match(stmt).group(1)
    if word in ("LTEXT", "RTEXT", "CTEXT"):
        name = {"L": "text", "R": "right", "C": "center"}[word[0]]
        if re.search(r"SS_\w*ELLIPSIS", stmt):
            return Kind("other")
        return Kind(name, "SS_LEFTNOWORDWRAP" not in stmt)
    if word == "CONTROL":
        body = re.sub(r'"(?:[^"]|"")*"', lambda m: m.group(0) if m.group(0) in
                      ('"Static"', '"Button"', '"STATIC"', '"BUTTON"') else '""', stmt)
        if '"static"' in body.lower():
            if "SS_ETCHEDHORZ" in body or "SS_BLACKFRAME" in body or "SS_GRAY" in body:
                return Kind("line")
            if re.search(r"SS_(OWNERDRAW|ICON|BITMAP|ETCHED\w*|\w*ELLIPSIS|\w*RECT|SUNKEN)", body) and "SS_SUNKEN" not in body:
                return Kind("other")
            return Kind("right" if "SS_RIGHT" in body else "center" if "SS_CENTER" in body and "SS_CENTERIMAGE" not in body
                        else "text", "SS_LEFTNOWORDWRAP" not in body and "SS_SIMPLE" not in body)
        if '"button"' in body.lower():
            if "BS_OWNERDRAW" in body:
                return Kind("other")
            if "BS_GROUPBOX" in body:
                return Kind("group")
            if re.search(r"BS_(AUTO)?(CHECKBOX|RADIOBUTTON|3STATE)", body):
                return Kind("push" if "BS_PUSHLIKE" in body else "check", "BS_MULTILINE" in body)
            return Kind("push")
        return Kind("other")
    return {"EDITTEXT": Kind("edit", "ES_MULTILINE" in stmt and "WS_VSCROLL" not in stmt), "COMBOBOX": Kind("combo", closed=re.split(r"[\s,]+", stmt.strip())[1] if "CBS_DROPDOWNLIST" in stmt else ""),
            "PUSHBUTTON": Kind("push"), "DEFPUSHBUTTON": Kind("push"), "GROUPBOX": Kind("group")}.get(word) or (Kind("check") if "BOX" in word and word != "LISTBOX" or
                                                     "BUTTON" in word or "STATE" in word else Kind("other"))


def load_kinds(lang_dir: Path, module: str = "") -> dict[int, Controls]:
    """Dialog id -> the kinds of its controls in the order of the resource (the order of the ``.slt`` rows)."""
    def text(paths) -> str:
        return "\n".join(p.read_text(encoding="utf-8-sig", errors="replace") for p in sorted(paths))

    arrows = arrow_buttons(lang_dir.parent)
    ids = {m[1]: int(m[2]) for m in _DEFINE.finditer(text([*lang_dir.glob("*.rh*"), *lang_dir.parent.glob("*.rh*")]))}
    out: dict[int, Controls] = {}
    dialog, stmts, child = None, [], False
    source = re.sub(r'"(?:[^"\n]|"")*"|/\*.*?\*/|//[^\n]*', lambda m: m[0] if m[0][0] == '"' else "",
                    text([*lang_dir.glob("*.rc"), *lang_dir.glob("*.rc2")]), flags=re.S)
    for line in source.splitlines():
        m = _DIALOG.match(line)
        if m:
            dialog, stmts = ids.get(m[1]) if not m[1].isdigit() else int(m[1]), None
            child = False
        elif dialog is None:
            continue
        elif stmts is None:
            child = child or line.startswith("STYLE") and "WS_CHILD" in line
            if line.strip() in ("BEGIN", "{"):
                stmts = []
        elif line.strip() in ("END", "}"):
            out[dialog] = Controls(_with_arrow(_kind(s), s, arrows) for s in stmts)
            out[dialog].child = child
            if module:
                out[dialog].runtime = runtime_texts.for_dialog(module, lang_dir, dialog)
                out[dialog].names = runtime_texts.symbols(lang_dir)
            dialog = None
        elif _STMT.match(line):
            stmts.append(line)
        elif stmts and line.strip():
            stmts[-1] += " " + line.strip()
    return out


def arrow_buttons(source_dir: Path) -> set[str]:
    """The symbols of the buttons the sources of a module draw with an arrow (IDOK too: then of every dialog of it)."""
    return {m[1] for p in sorted(source_dir.glob("*.cpp"))
            for m in _ARROW.finditer(re.sub(r"//[^\n]*", "", p.read_text(encoding="utf-8-sig", errors="replace")))}


def _with_arrow(kind: Kind, stmt: str, arrows: set[str]) -> Kind:
    if re.search(r'^\s*\w+\s+"dummy"', stmt):
        kind = replace(kind, dummy=True)
    symbol = re.search(r'"\s*,\s*(\w+)', stmt)
    return replace(kind, arrow=ARROW_PIXELS) if kind.name == "push" and symbol and symbol[1] in arrows else kind


# ---------------------------------------------------------------------------
# Measuring
# ---------------------------------------------------------------------------

class _Gdi:
    def __init__(self) -> None:
        self.g, self.u = ctypes.WinDLL("gdi32"), ctypes.WinDLL("user32")
        p = ctypes.c_void_p
        self.g.CreateFontW.restype = self.g.CreateCompatibleDC.restype = self.g.SelectObject.restype = p
        self.g.SelectObject.argtypes = [p, p]
        self.g.GetTextExtentPoint32W.argtypes = [p, ctypes.c_wchar_p, ctypes.c_int, p]
        self.g.GetTextMetricsW.argtypes = [p, p]
        self.u.DrawTextW.argtypes = [p, ctypes.c_wchar_p, ctypes.c_int, p, ctypes.c_uint]
        self.dc = self.g.CreateCompatibleDC(None)
        self.fonts: dict = {}

    def use(self, points: int, dpi: int) -> tuple[int, int]:
        height = _pixels(points, dpi)
        if height not in self.fonts:
            f = self.g.CreateFontW(-height, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 0, FACE)
            self.g.SelectObject(self.dc, f)
            size = (ctypes.c_long * 2)()
            self.g.GetTextExtentPoint32W(self.dc, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", 52, size)
            tm = (ctypes.c_long * 20)()
            self.g.GetTextMetricsW(self.dc, tm)
            self.fonts[height] = (f, (size[0] // 26 + 1) // 2, tm[0])
        f, bx, by = self.fonts[height]
        self.g.SelectObject(self.dc, f)
        return bx, by

    def draw(self, text: str, width: int, flags: int) -> tuple[int, int]:
        r = (ctypes.c_long * 4)(0, 0, max(width, 1), 0)
        self.u.DrawTextW(self.dc, text, -1, r, 0x440 | flags)  # DT_CALCRECT | DT_EXPANDTABS
        return r[2], r[3]


@lru_cache(None)
def _gdi() -> _Gdi | None:
    return _Gdi() if sys.platform == "win32" else None


#: pixels at 96 DPI a control spends besides its text
_PAD = {"check": 17, "push": 8, "group": 18, "edit": 10}


def _plain(text: str) -> str:
    return text.replace("\\r", "\r").replace("\\n", "\n").replace("\\t", "\t")


def _pixels(points: int, dpi: int) -> int:
    return (points * dpi * 2 + 72) // 144


@lru_cache(None)
def _distinct(sizes: tuple[tuple[int, int], ...]) -> tuple[tuple[int, int], ...]:
    """Sizes with letters of one height differ only in the pixels beside the text: the largest scaling needs the most."""
    return tuple({_pixels(p, d): (p, d) for p, d in sorted(sizes, key=lambda s: s[1])}.values())


@lru_cache(None)
def need_width(text: str, kind: str, sizes: tuple[tuple[int, int], ...] = SIZES, more: int = 0) -> int:
    """Dialog units the longest line of ``text`` needs, at the worst size and scaling; ``more`` = further pixels at 96 DPI."""
    worst = 0
    for points, dpi in _distinct(sizes):
        bx, _ = _gdi().use(points, dpi)
        px = max(_gdi().draw(t, 1, 0x20)[0] for t in _plain(text).split("\n")) + -(-(_PAD.get(kind, 0) + more) * dpi // 96)
        worst = max(worst, -(-px * 4 // bx))
    return worst + (1 if kind not in _PAD else 0)


@lru_cache(None)
def need_height(text: str, cx: int, sizes: tuple[tuple[int, int], ...] = SIZES) -> int:
    """Dialog units the wrapped ``text`` needs downwards in a static ``cx`` wide; 9999 = a word is wider."""
    worst = 0
    for points, dpi in _distinct(sizes):
        bx, by = _gdi().use(points, dpi)
        width = cx * bx // 4
        w, h = _gdi().draw(_plain(text), width, 0x10)
        if w > width:
            return 9999
        worst = max(worst, -(-h * 8 // by))
    return worst


# ---------------------------------------------------------------------------
# The dialog
# ---------------------------------------------------------------------------

@dataclass
class _Box:
    row: int
    kind: Kind
    x: int
    y: int
    cx: int
    cy: int
    texts: list[str]  # its own text and those the program writes there
    edge: int = 0     # its right side in the English layout
    width0: int = 0   # and its width there
    need: int = 0     # the width of its text on one line, 0 = no text of its own
    floor: int = 0    # it may shrink to this width
    value: bool = False  # it shows a value of the program, not a text of the resource
    span: tuple[int, int] = (0, 0)  # where it starts and ends in the English layout: what stood behind it stays behind it

    @property
    def right(self) -> int:
        return self.x + self.cx

    @property
    def high(self) -> int:  # a drop-down list stores the height of its open list
        return min(self.cy, 14) if self.kind.name == "combo" else self.cy

    @property
    def lines(self) -> bool:  # it has a text of several lines
        return any("\n" in _plain(t) for t in self.texts)

    def beside(self, o: "_Box") -> bool:
        return self.y < o.y + max(o.high, 1) and o.y < self.y + max(self.high, 1)


class _Dialog:
    def __init__(self, section: Section, kinds: Controls, sizes: tuple[tuple[int, int], ...] = SIZES, closed: int = 75,
                 strings: dict[int, str] | None = None) -> None:
        self.section, self.sizes = section, sizes
        self.margin = PAGE_MARGIN if getattr(kinds, "child", False) else MARGIN
        self.left: list[_Box] = []  # what still does not fit after the pass
        self.width, self.height = section.rows[0].numbers[0], section.rows[0].numbers[1]
        self.boxes: list[_Box] = []
        self.outside: list[_Box] = []
        for i, (row, kind) in enumerate(zip(section.rows[1:], kinds), 1):
            _, x, y, cx, cy = row.numbers[:5]
            real = row.text != "dummy" and not kind.dummy  # a text the program replaces: the room of the English layout is its measure
            texts = [row.text] if real and row.text.strip() and kind.name != "edit" else []
            wide = 0  # how far right a text may reach that the code gives more room than the control has
            for alternative, note in kinds.runtime.get(row.numbers[0], ()) if strings else ():
                text = runtime_texts.make(alternative, lambda s: strings.get(s if ":" in s else kinds.names[s], ""), row.text)
                if note == "edge":
                    wide = max(wide, x + need_width(text, kind.name, sizes))
                else:
                    texts.append(text)
            b = _Box(i, kind, x, y, cx, cy, texts, x + cx, cx, value=not row.text.strip() and kind.name == "text", span=(x, x + cx))
            if wide > self.width - MARGIN:
                self.outside.append(b)
            if texts and x < self.width and kind.name in ("text", "right", "center", "check", "push", "group", "edit"):
                b.need = max(need_width(t, kind.name, sizes, kind.arrow) for t in texts)
            if kind.name == "edit" or kind.name == "combo":
                b.floor = -(-cx * closed // 100) if kind.closed else min(cx, max(26 if cx < 60 else 40, cx * 55 // 100))
                b.floor = cx if kind.wraps else min(cx, max(b.floor, b.need))
            elif not real:
                b.floor = cx
            elif kind.name in ("text", "right") and not row.text.strip():  # a value the program shows: it may do with less
                b.floor = min(cx, max(40, b.need, cx * (88 if cx > 200 else 70) // 100))
            elif kind.name == "other":
                b.floor = min(cx, max(60, cx * 80 // 100))
            elif kind.name == "line":
                b.floor = min(cx, 8)
            else:
                b.floor = min(cx, b.need) if b.need else cx
            self.boxes.append(b)
        self.start = [(b.y, b.cy) for b in self.boxes]
        # Two controls on one place are shown one instead of the other: neither pushes the other away.
        self.instead = {(a.row, b.row) for a in self.boxes for b in self.boxes
                        if a is not b and "group" not in (a.kind.name, b.kind.name) and a.beside(b)
                        and 2 * (min(a.right, b.right) - max(a.x, b.x)) > min(a.cx, b.cx) > 0}

    def mirror(self) -> None:
        for b in self.boxes:
            b.x = self.width - b.x - b.cx
            b.edge = self.width - (b.edge - b.width0)
            b.span = (self.width - b.span[1], self.width - b.span[0])

    def snapshot(self) -> list[tuple[int, int, int, int]]:
        return [(b.x, b.y, b.cx, b.cy) for b in self.boxes]

    def restore(self, s: list[tuple[int, int, int, int]]) -> None:
        for b, v in zip(self.boxes, s):
            b.x, b.y, b.cx, b.cy = v

    def collisions(self) -> set[tuple[int, int]]:
        out = set()
        v = [b for b in self.boxes if b.kind.name != "group" and b.cx > 0 and b.cy > 0]
        for i, a in enumerate(v):
            for b in v[i + 1:]:
                if a.x < b.right and b.x < a.right and a.beside(b):
                    out.add((a.row, b.row))
        return out

    def limit(self, b: _Box) -> int:
        """The right edge ``b`` may reach: the dialog's, or that of the group box it stands in."""
        edge = max(self.width - self.margin, min(b.edge, self.width))
        for g in self.boxes:
            if g.kind.name == "group" and g is not b and g.x < b.x < g.right and g.y < b.y + 1 and b.y + b.high <= g.y + g.cy + 1:
                edge = min(edge, max(g.right - MARGIN, b.edge if b.edge < g.right else 0))
        return edge

    def push(self, b: _Box, d: int, seen: set[int], start: int | None = None) -> bool:
        """Moves the left edge of ``b`` right by ``d``: it shrinks as far as it may, the rest is a move of its right edge."""
        fields = ("edit", "combo", "value")
        name = lambda v: "value" if v.value else v.kind.name  # noqa: E731
        column = [o for o in self.boxes if o is b or o.row not in seen and self.limit(o) == self.limit(b) and
                  (name(o) == name(b) and name(b) in ("push", "check", "other") and o.x == b.x and not self._between(o, b) or
                   name(o) in fields and name(b) in fields and abs(o.x - b.x) <= 2)]  # a field without a border starts 2 units off
        if name(b) in fields:  # the fields that follow each other downwards, however long the column is
            column.sort(key=lambda o: o.y)
            first = last = column.index(b)
            while first and not self._between(column[first - 1], column[first]):
                first -= 1
            while last + 1 < len(column) and not self._between(column[last], column[last + 1]):
                last += 1
            column = column[first:last + 1]
        for o in column:
            seen.add(o.row)
        for o in column:
            give = min(d, max(0, o.cx - o.floor))
            if o.kind.name == "push":
                give = 0
            o.x += d
            o.cx -= give
            if d > give and not self.clear_right(o, seen):
                return False
        return True

    def _between(self, a: _Box, b: _Box) -> bool:
        """TRUE when the two boxes of one column are far apart: another block of the dialog."""
        lo, hi = sorted((a, b), key=lambda v: v.y)
        return hi.y - lo.y - lo.high > 40

    def clear_right(self, b: _Box, seen: set[int]) -> bool:
        """Pushes away what ``b`` now covers on its right side."""
        if b.right > self.limit(b):
            return False
        for o in sorted(self.boxes, key=lambda v: v.x):
            if o is b or o.kind.name == "group" or o.cx <= 0 or not b.beside(o) or (o.row, b.row) in self.instead:
                continue
            behind = o.x + min(o.cx, 3) > b.x and o.right > b.x or o.span[0] >= b.span[1] > b.span[0]
            if behind and o.x < b.right + GAP:
                if o.row in seen and o.x >= b.right:
                    continue
                if o.row in seen or not self.push(o, b.right + GAP - o.x, seen):
                    return False
        return True

    def grow(self, b: _Box, want: int) -> bool:
        """Lets ``b`` grow to the right to the width ``want``, or as near to it as it goes."""
        base, before = self.snapshot(), self.collisions()
        group = [b]
        if b.kind.name == "push":  # buttons above each other keep one width
            group += [o for o in self.boxes if o is not b and o.kind.name == "push" and o.x == b.x and o.cx == b.cx]
        for width in range(want, b.cx, -1):
            seen = {o.row for o in group}
            for o in group:
                o.cx = width
            if all(self.clear_right(o, seen) for o in group) and self.collisions() <= before:
                return True
            self.restore(base)
        return False

    def fit(self) -> list[_Box]:
        """The whole pass; returns the boxes whose text still does not fit."""
        for b in self.boxes:
            for o in self.boxes:  # one that got its room keeps it when the next ones push
                if o.need and o.need <= o.cx:
                    o.floor = max(o.need, o.floor if o.value or o.kind.name == "edit" else 0)
            if not b.need or b.kind.name == "group" and b.need <= b.cx:
                continue
            tall = b.kind.wraps and b.cy >= 15  # a text of several lines already in English
            if self.fits(b):
                continue
            if tall:
                self.taller(b)
                if self.fits(b):
                    continue
            # A text that goes left (right-aligned) grows to the left first, everything else to the right first.
            # The left edge of a left-aligned text stays: labels and check boxes stand in one line above each other.
            for turned in ((True, False) if b.kind.name == "right" else (False, True) if b.kind.name in ("push", "center")
                           else (False,)):
                if turned:
                    self.mirror()
                self.grow(b, b.need)
                if turned:
                    self.mirror()
                if tall and self.fits(b) or b.need <= b.cx and not b.lines:
                    break
            if b.kind.name == "text" and not self.fits(b):
                self.from_field(b)
            # A label that stands in line with nothing (a second column of a row) may start further left.
            if b.kind.name == "text" and not self.fits(b) and not any(o.x == b.x for o in self.boxes if o is not b):
                self.mirror()
                self.grow(b, b.need)
                self.mirror()
            if (b.kind.wraps or b.lines) and not self.fits(b):
                self.taller(b)
        return [b for b in self.boxes if b.need and not self.fits(b)] + self.outside

    def from_field(self, b: _Box) -> None:
        """A label right behind a field that has nowhere to go takes the missing units from that field."""
        d = b.need - b.cx
        for o in self.boxes:
            if o.kind.name in ("edit", "combo") and b.beside(o) and 0 <= b.x - o.right <= 2 * GAP + 6 and o.cx - d >= o.floor:
                o.cx -= d
                b.x -= d
                b.cx += d
                return

    def wider(self, w: int) -> None:
        """Gives the whole dialog ``w`` more units: what reaches to its right side follows it, a field in front of a button
        that follows gets the units, the buttons below keep their place in the row (in the middle or at the right side)."""
        old = self.width
        self.width += w
        low = [b for b in self.boxes if b.kind.name == "push" and b.y + b.cy > self.height - 24]
        left, right = min((b.x for b in low), default=0), old - max((b.right for b in low), default=0)
        was = {b.row: (b.x, b.right) for b in self.boxes}
        for b in self.boxes:
            if b.x >= old:  # parked outside the window: it stays outside
                b.x += w
            elif b in low:
                b.x += w if left > 2 * right + 8 else w // 2 if left + 8 > right else 0
            elif b.right >= old - 16:
                if b.kind.name in ("line", "group", "edit", "combo", "other", "text", "check") and b.cx > old // 4:
                    b.cx += w
                else:
                    b.x += w
        self.follow(w, old, was, low)
        for b in self.boxes:
            b.edge, b.span = max(b.edge, b.right), (b.x, b.right)

    def follow(self, w: int, old: int, was: dict[int, tuple[int, int]], low: list[_Box]) -> None:
        """The second half of ``wider``: a path field stood 5 units before its button and 45 after the button alone had moved.
        A field right before a control that moved grows by ``w`` - it never moves, its label and its column stand on its left -
        and so does what ends in one line with a field that grew. ``was`` = the left and right sides before."""
        def ahead(b: _Box) -> list[_Box]:  # what stands right of it in the English layout
            return [o for o in self.boxes if o is not b and o.kind.name != "group" and o.cx > 0 and was[o.row][0] < old
                    and b.beside(o) and was[o.row][0] >= was[b.row][1]]

        still = [b for b in self.boxes if b not in low and b.kind.name != "group" and b.cx > 0 and was[b.row][0] < old
                 and (b.x, b.right) == was[b.row]]
        grown: list[_Box] = []
        again = True
        while again:
            again = False
            for b in list(still):
                right = ahead(b)
                if any(o in still or o in low and o.x < was[o.row][0] + w for o in right) or any(
                        g.kind.name == "group" and was[g.row][0] < was[b.row][0] < was[g.row][1] and g.y < b.y + 1 and
                        b.y + b.high <= g.y + g.cy + 1 and b.right + w > g.right - 1 for g in self.boxes):
                    continue  # something behind it stays, or the group box around it: there is no room
                gap = min((was[o.row][0] - was[b.row][1] for o in right if o.x > was[o.row][0]), default=99)
                field = b.kind.name in ("edit", "combo", "other") or b.value
                if field and gap <= 12:
                    grown.append(b)
                elif not ((field or b.kind.name in ("line", "text", "check")) and b.cx > old // 4 and any(
                        abs(was[b.row][1] - was[g.row][1]) <= 2 for g in grown)):
                    continue
                b.cx += w
                still.remove(b)
                again = True

    def fits(self, b: _Box) -> bool:
        if b.need <= b.cx and not b.lines:
            return True
        return (b.kind.wraps or b.need <= b.cx) and b.cy >= 14 and self.height_of(b) <= b.cy

    def broken(self) -> int:
        """How many labels of one line in English take two lines now."""
        return sum(b.kind.name == "text" and b.y == y and b.need > b.cx and b.cy >= 14 > cy for b, (y, cy) in zip(self.boxes, self.start))

    def height_of(self, b: _Box) -> int:
        pad = -(-_PAD.get(b.kind.name, 0) * 2 // 3)  # a check box spends a part of its width for the mark
        return max(need_height(t, b.cx - pad, self.sizes) for t in b.texts) + (1 if b.kind.name == "edit" else 0)

    def taller(self, b: _Box) -> None:
        h = self.height_of(b)
        if h == 9999 or h <= b.cy:
            return
        room = self.height - MARGIN
        for g in self.boxes:
            if g.kind.name == "group" and g.x < b.x < g.right and g.y < b.y < g.y + g.cy:
                room = min(room, g.y + g.cy - 3)
        for o in self.boxes:
            if o is not b and o.kind.name != "group" and o.y >= b.y + b.cy and o.x < b.right and b.x < o.right:
                room = min(room, o.y - 1)
        if h <= room - b.y or b.cy >= 15:
            b.cy = max(b.cy, min(h, room - b.y))

    def store(self) -> int:
        self.section.rows[0].numbers[0] = self.width
        n = 0
        for b in self.boxes:
            row = self.section.rows[b.row]
            new = [row.numbers[0], b.x, b.y, b.cx, b.cy, *row.numbers[5:]]
            n += new != row.numbers
            row.numbers = new
        return n


def fit_dialog(section: Section, kinds: dict[int, Controls], language: str,
               strings: dict[int, str] | None = None) -> tuple[int, list[str]] | None:
    """Lays the dialog out in place; ``strings`` = the string tables of the module in this language. Returns the number of changed controls and the texts that still do not fit,
    None = this pass does not apply."""
    if section.kind != "DIALOG" or not section.rows or _gdi() is None:
        return None
    k = kinds.get(section.number)
    if k is None or len(k) != len(section.rows) - 1 or any(len(r.numbers) != 6 for r in section.rows[1:]):
        return None
    if strings:
        strings = strings | strings_elsewhere(k, language)
    d = lay_out(section, k, SIZES, strings)
    return d.store(), [f"dialog {section.number} #{section.rows[b.row].numbers[0]}: needs {b.need} units, has {b.cx} | {' | '.join(b.texts)}"
                       for b in d.left]


def strings_of(sections: list[Section]) -> dict[int, str]:
    return {row.numbers[0]: row.text for s in sections if s.kind == "STRINGTABLE" for row in s.rows}


def strings_elsewhere(kinds: Controls, language: str) -> dict[str, str]:
    """``module:IDS_X`` -> its text, for the strings of other modules the dialog shows (a plug-in's description)."""
    out, modules = {}, {}
    for name in {n for alternatives in kinds.runtime.values() for parts, _ in alternatives for n in runtime_texts.names(parts) if ":" in n}:
        module, symbol = name.split(":")
        path = TRANSLATIONS_DIR / language / f"{module}.slt"
        if module not in modules:
            modules[module] = strings_of(load(path).sections) if path.is_file() else {}
        out[name] = modules[module].get(runtime_texts.symbols(Module(module, False).rh_path.parent)[symbol], "")
    return out


def lay_out(section: Section, kinds: Controls, sizes: tuple[tuple[int, int], ...] = SIZES, strings: dict[int, str] | None = None) -> _Dialog:
    """The dialog laid out; a window of its own gets as much wider as its texts need, up to a quarter.

    This pass does not know the texts of a closed drop-down list, so such a list keeps its width (100 %) and gives up
    a part of it, a quarter at most, only when a text of the dialog has no other room."""
    best, left = None, []
    for closed in (100, 88, 75) if any(k.closed for k in kinds) else (75,):
        first = _Dialog(section, kinds, sizes, closed, strings)
        now = first.fit()
        if best is None or len(now) < len(left):
            best, left = first, now
        if left and not kinds.child:
            for w in range(8, max(24, first.width // 4) + 1, 8):
                d = _Dialog(section, kinds, sizes, closed, strings)
                before = d.collisions()
                d.wider(w)
                now = d.fit()
                if d.collisions() <= before and (len(now) < len(left) or not left and not now and d.broken() < best.broken() and
                                                   all(b.cx >= o.cx for b, o in zip(d.boxes, best.boxes) if o.kind.name in ("edit", "combo"))):
                    best, left = d, now
                if not left and (not best.broken() or w >= best.width - first.width + 8):
                    break  # one more step only for a label that would take two lines, never at the cost of a field
        if not left:
            break
    best.left = left
    return best
