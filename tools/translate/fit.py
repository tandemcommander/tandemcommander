"""Lays out a translated dialog so that its texts fit (feature 549).

:mod:`translate.layout` ``widen`` only lets a control grow to the right into free space, by an estimated width. That
leaves hundreds of clipped labels in a language with long words. For the languages of :data:`FIT_LANGUAGES` this pass
does more, from the English geometry of the template and with widths measured by GDI:

* the line behind a heading starts later;
* a text pushes what stands right (or left) of it: an edit, a combo or a list gives up a part of its width, a text the
  room it does not need, and what cannot shrink moves into a free gap. Controls that start in one column stay in one
  column, and buttons that stand above each other keep one width;
* a text of several lines may also grow downwards into free space;
* a dialog that is a window of its own (no page of a settings window) gets wider when that is not enough.

Nothing leaves the dialog or the group box it stands in, nothing overlaps that did not before (such a step is undone),
and what still does not fit is reported for a shorter wording. Off Windows nothing can be measured: the caller then
falls back to ``widen``.
"""

from __future__ import annotations

import ctypes
import re
import sys
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path

from .slt import Section

#: Languages laid out by this pass; the others keep the geometry of ``widen``.
FIT_LANGUAGES = {"russian", "ukrainian", "chinesesimplified"}
#: A Chinese Windows draws the dialog font with SimSun.
#: DS_SHELLFONT turns "MS Shell Dlg" into "MS Shell Dlg 2" (Tahoma, wider than the Microsoft Sans Serif of the other name)
SHELL_FACES = ("MS Shell Dlg", "MS Shell Dlg 2")
FACES = {"chinesesimplified": (*SHELL_FACES, "SimSun")}
DPIS = (96, 120, 144, 192)
MARGIN = 4
GAP = 2

_STMT = re.compile(r"^\s*(CONTROL|LTEXT|RTEXT|CTEXT|EDITTEXT|COMBOBOX|LISTBOX|PUSHBUTTON|DEFPUSHBUTTON|GROUPBOX|ICON|"
                   r"AUTOCHECKBOX|AUTORADIOBUTTON|CHECKBOX|RADIOBUTTON|STATE3|AUTO3STATE|SCROLLBAR)\b")
_DIALOG = re.compile(r"^(\w+)\s+DIALOG(?:EX)?\b")
_DEFINE = re.compile(r"#define\s+(\w+)\s+(\d+)")


@dataclass(frozen=True)
class Kind:
    """What a control is: text / right / center (a static with a text), line, check, push, group, edit, combo, other."""
    name: str
    wraps: bool = False  # a static that breaks its text into lines


class Controls(list):
    """The kinds of the controls of one dialog; ``child`` = a page of a fixed size inside another window."""
    child = False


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
    return {"EDITTEXT": Kind("edit"), "COMBOBOX": Kind("combo"), "PUSHBUTTON": Kind("push"), "DEFPUSHBUTTON": Kind("push"),
            "GROUPBOX": Kind("group")}.get(word) or (Kind("check") if "BOX" in word and word != "LISTBOX" or
                                                     "BUTTON" in word or "STATE" in word else Kind("other"))


def load_kinds(lang_dir: Path) -> dict[int, Controls]:
    """Dialog id -> the kinds of its controls in the order of the resource (the order of the ``.slt`` rows)."""
    def text(paths) -> str:
        return "\n".join(p.read_text(encoding="utf-8-sig", errors="replace") for p in sorted(paths))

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
            out[dialog] = Controls(_kind(s) for s in stmts)
            out[dialog].child = child
            dialog = None
        elif _STMT.match(line):
            stmts.append(line)
        elif stmts and line.strip():
            stmts[-1] += " " + line.strip()
    return out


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

    def use(self, face: str, dpi: int) -> tuple[int, int]:
        if (face, dpi) not in self.fonts:
            f = self.g.CreateFontW(-((8 * dpi * 2 + 72) // 144), 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 0, face)
            self.g.SelectObject(self.dc, f)
            size = (ctypes.c_long * 2)()
            self.g.GetTextExtentPoint32W(self.dc, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", 52, size)
            tm = (ctypes.c_long * 20)()
            self.g.GetTextMetricsW(self.dc, tm)
            self.fonts[(face, dpi)] = (f, (size[0] // 26 + 1) // 2, tm[0])
        f, bx, by = self.fonts[(face, dpi)]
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
_PAD = {"check": 17, "push": 8, "group": 18}


def _plain(text: str) -> str:
    return text.replace("\\r", "\r").replace("\\n", "\n").replace("\\t", "\t")


@lru_cache(None)
def need_width(text: str, kind: str, faces: tuple[str, ...]) -> int:
    """Dialog units one line of ``text`` needs, at the worst scaling."""
    worst = 0
    for face in faces:
        for dpi in DPIS:
            bx, _ = _gdi().use(face, dpi)
            px = _gdi().draw(_plain(text), 1, 0x20)[0] + -(-_PAD.get(kind, 0) * dpi // 96)
            worst = max(worst, -(-px * 4 // bx))
    return worst + (1 if kind not in _PAD else 0)


@lru_cache(None)
def need_height(text: str, cx: int, faces: tuple[str, ...]) -> int:
    """Dialog units the wrapped ``text`` needs downwards in a static ``cx`` wide; 9999 = a word is wider."""
    worst = 0
    for face in faces:
        for dpi in DPIS:
            bx, by = _gdi().use(face, dpi)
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
    text: str
    edge: int = 0     # its right side in the English layout
    width0: int = 0   # and its width there
    need: int = 0     # the width of its text on one line, 0 = no text of its own
    floor: int = 0    # it may shrink to this width

    @property
    def right(self) -> int:
        return self.x + self.cx

    @property
    def high(self) -> int:  # a drop-down list stores the height of its open list
        return min(self.cy, 14) if self.kind.name == "combo" else self.cy

    def beside(self, o: "_Box") -> bool:
        return self.y < o.y + max(o.high, 1) and o.y < self.y + max(self.high, 1)


class _Dialog:
    def __init__(self, section: Section, kinds: Controls, faces: tuple[str, ...]) -> None:
        self.section, self.faces = section, faces
        self.width, self.height = section.rows[0].numbers[0], section.rows[0].numbers[1]
        self.boxes: list[_Box] = []
        for i, (row, kind) in enumerate(zip(section.rows[1:], kinds), 1):
            _, x, y, cx, cy = row.numbers[:5]
            b = _Box(i, kind, x, y, cx, cy, row.text, x + cx, cx)
            if row.text.strip() and kind.name in ("text", "right", "center", "check", "push", "group"):
                b.need = need_width(row.text, kind.name, faces)
            if kind.name == "edit" or kind.name == "combo":
                b.floor = min(cx, max(26 if cx < 60 else 40, cx * 55 // 100))
            elif kind.name in ("text", "right") and not b.need:  # a value the program shows: it may do with less
                b.floor = min(cx, max(40, cx * 70 // 100))
            elif kind.name == "other":
                b.floor = min(cx, max(60, cx * 80 // 100))
            elif kind.name == "line":
                b.floor = min(cx, 8)
            else:
                b.floor = min(cx, b.need) if b.need else cx
            self.boxes.append(b)

    def mirror(self) -> None:
        for b in self.boxes:
            b.x = self.width - b.x - b.cx
            b.edge = self.width - (b.edge - b.width0)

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
        edge = max(self.width - MARGIN, min(b.edge, self.width))
        for g in self.boxes:
            if g.kind.name == "group" and g is not b and g.x < b.x < g.right and g.y < b.y + 1 and b.y + b.high <= g.y + g.cy + 1:
                edge = min(edge, max(g.right - MARGIN, b.edge if b.edge < g.right else 0))
        return edge

    def push(self, b: _Box, d: int, seen: set[int], start: int | None = None) -> bool:
        """Moves the left edge of ``b`` right by ``d``: it shrinks as far as it may, the rest is a move of its right edge."""
        fields = ("edit", "combo", "value")
        name = lambda v: "value" if v.kind.name == "text" and not v.need else v.kind.name  # noqa: E731
        column = [o for o in self.boxes if o is b or (name(o) == name(b) and name(b) in ("push", "check", "other") or
                                                      name(o) in fields and name(b) in fields)
                  and o.x == b.x and o.row not in seen and self.limit(o) == self.limit(b) and not self._between(o, b)]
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
            if o is b or o.kind.name == "group" or o.cx <= 0 or not b.beside(o):
                continue
            if o.x + min(o.cx, 3) > b.x and o.right > b.x and o.x < b.right + GAP:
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
            if not b.need or b.kind.name == "group" and b.need <= b.cx:
                continue
            tall = b.kind.wraps and b.cy >= 15  # a text of several lines already in English
            if b.need <= b.cx or tall and self.fits(b):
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
                if tall and self.fits(b) or b.need <= b.cx:
                    break
            if b.kind.name == "text" and not self.fits(b):
                self.from_field(b)
            if b.kind.wraps and not self.fits(b):
                self.taller(b)
        return [b for b in self.boxes if b.need and not self.fits(b)]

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
        """Gives the whole dialog ``w`` more units: what reaches to its right side follows it, the buttons below keep
        their place in the row (in the middle or at the right side)."""
        old = self.width
        self.width += w
        low = [b for b in self.boxes if b.kind.name == "push" and b.y + b.cy > self.height - 24]
        left, right = min((b.x for b in low), default=0), old - max((b.right for b in low), default=0)
        for b in self.boxes:
            if b in low:
                b.x += w if left > 2 * right + 8 else w // 2 if left + 8 > right else 0
            elif b.right >= old - 16:
                if b.kind.name in ("line", "group", "edit", "combo", "other", "text", "check") and b.cx > old // 4:
                    b.cx += w
                else:
                    b.x += w
            b.edge = max(b.edge, b.right)

    def fits(self, b: _Box) -> bool:
        if b.need <= b.cx:
            return True
        return b.kind.wraps and b.cy >= 14 and need_height(b.text, b.cx, self.faces) <= b.cy + 1

    def taller(self, b: _Box) -> None:
        h = need_height(b.text, b.cx, self.faces)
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


def fit_dialog(section: Section, kinds: dict[int, Controls], language: str) -> int | None:
    """Lays the dialog out in place. Returns the number of changed controls, None = this pass does not apply."""
    if language not in FIT_LANGUAGES or section.kind != "DIALOG" or not section.rows or _gdi() is None:
        return None
    k = kinds.get(section.number)
    if k is None or len(k) != len(section.rows) - 1 or any(len(r.numbers) != 6 for r in section.rows[1:]):
        return None
    return lay_out(section, k, FACES.get(language, SHELL_FACES)).store()


def lay_out(section: Section, kinds: Controls, faces: tuple[str, ...]) -> _Dialog:
    """The dialog laid out; a window of its own gets as much wider as its texts need, up to a quarter."""
    best = _Dialog(section, kinds, faces)
    left = best.fit()
    if left and not kinds.child:
        for w in range(8, max(24, best.width // 4) + 1, 8):
            d = _Dialog(section, kinds, faces)
            before = d.collisions()
            d.wider(w)
            now = d.fit()
            if len(now) < len(left) and d.collisions() <= before:
                best, left = d, now
            if not left:
                break
    return best
