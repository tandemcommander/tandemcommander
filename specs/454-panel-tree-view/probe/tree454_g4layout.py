"""Feature 454 test phase G4: the Tree View configuration page (dialog 6306) in every enabled language.

    python tree454_g4layout.py [--neg]

specs/166-translation-layout/probe/layout_check.py measures single-line controls only (height <= 12
DLU); the page's mask label is two lines high (16 DLU). This check measures every text control of
dialog 6306 in each translations/<lang>/salamand.slt of an enabled language with DrawTextW
(DT_WORDBREAK | DT_CALCRECT, MS Shell Dlg 8 pt at 96 DPI, dialog units as Windows computes them):
CLIPPED when the wrapped text needs more lines than the control is high, or (a single-line control)
when it is wider than the control (minus 16 px for a check box). OVERLAP when two controls of the page
overlap. --neg shrinks every control to half its width (a negative control: it must report CLIPPED).
"""
import ctypes
import sys
from ctypes import wintypes
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO / 'tools'))
from translate.config import load_enabled_modules  # noqa: E402
from translate.slt import load  # noqa: E402

gdi32 = ctypes.WinDLL('gdi32')
user32 = ctypes.WinDLL('user32')


class SIZE(ctypes.Structure):
    _fields_ = [('cx', ctypes.c_long), ('cy', ctypes.c_long)]


class RECT(ctypes.Structure):
    _fields_ = [('left', ctypes.c_long), ('top', ctypes.c_long), ('right', ctypes.c_long), ('bottom', ctypes.c_long)]


gdi32.CreateFontW.restype = wintypes.HANDLE
gdi32.CreateCompatibleDC.restype = wintypes.HANDLE
gdi32.SelectObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
gdi32.GetTextExtentPoint32W.argtypes = [wintypes.HANDLE, wintypes.LPCWSTR, ctypes.c_int, ctypes.POINTER(SIZE)]
user32.DrawTextW.argtypes = [wintypes.HANDLE, wintypes.LPCWSTR, ctypes.c_int, ctypes.POINTER(RECT), ctypes.c_uint]
dc = gdi32.CreateCompatibleDC(None)
font = gdi32.CreateFontW(-11, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 0, 'MS Shell Dlg')
gdi32.SelectObject(dc, font)


def width(s):
    sz = SIZE()
    gdi32.GetTextExtentPoint32W(dc, s, len(s), ctypes.byref(sz))
    return sz.cx


BASE_X = (width('ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz') // 26 + 1) // 2
BASE_Y = 13  # MS Shell Dlg 8 pt at 96 DPI: tmHeight 13 (as Windows' GdiGetCharDimensions)


def pxx(d):
    return (d * BASE_X + 2) // 4


def pxy(d):
    return (d * BASE_Y + 4) // 8


def label(text):
    return text.replace('&&', '\x01').replace('&', '').replace('\x01', '&').split('\\t')[0]


CHECKBOXES = {6309, 6310, 6315}
DT_WORDBREAK, DT_CALCRECT, DT_NOPREFIX = 0x10, 0x400, 0x800


def main():
    neg = '--neg' in sys.argv
    enabled = {m.name for m in load_enabled_modules()}
    if 'salamand' not in enabled:
        print('the salamand module is not enabled - nothing to check')
        return 2
    total = 0
    found = 0
    for lang in sorted(p for p in (REPO / 'translations').iterdir() if p.is_dir()):
        slt = lang / 'salamand.slt'
        if not slt.exists():
            continue
        f = load(slt)
        secs = [s for s in f.sections if s.kind == 'DIALOG' and s.number == 6306]
        if not secs:
            print('%-18s no dialog 6306 (language not translated for this page)' % lang.name)
            continue
        found += 1
        rows = [r for r in secs[0].rows[1:] if len(r.numbers) == 6]
        bad = []
        for r in rows:
            cid, x, y, cx, cy = r.numbers[:5]
            if neg:
                cx = cx // 2
            t = label(r.text)
            if not t.strip():
                continue
            avail = pxx(cx) - (16 if cid in CHECKBOXES else 0)
            rc = RECT(0, 0, avail, 0)
            user32.DrawTextW(dc, t, len(t), ctypes.byref(rc), DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX)
            lines_need = max(1, round(rc.bottom / BASE_Y))
            lines_have = max(1, pxy(cy) // BASE_Y)
            if cy <= 12:
                if width(t) > avail:
                    bad.append('CLIPPED #%d needs %d px, has %d: %s' % (cid, width(t), avail, t))
            elif lines_need > lines_have:
                bad.append('CLIPPED #%d needs %d lines, has %d (%d px wide): %s' % (cid, lines_need, lines_have, avail, t))
        for i, a in enumerate(rows):
            for b in rows[i + 1:]:
                ax, ay, acx, acy = a.numbers[1:5]
                bx, by, bcx, bcy = b.numbers[1:5]
                if ax < bx + bcx and bx < ax + acx and ay < by + bcy and by < ay + acy:
                    bad.append('OVERLAP #%d and #%d' % (a.numbers[0], b.numbers[0]))
        total += len(bad)
        print('%-18s %s' % (lang.name, 'OK (%d controls)' % len(rows) if not bad else '%d problem(s)' % len(bad)))
        for b in bad:
            print('    ' + b)
    print('TOTAL %d problem(s) in %d translated page(s)%s' % (total, found, ' [negative control]' if neg else ''))
    return 1 if total else 0


sys.exit(main())
