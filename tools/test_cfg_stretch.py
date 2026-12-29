"""Test of src/cfgstretch.h (feature 569): the Configuration pages at a greater width.

The table says which controls of a page follow the width of the Configuration window. A layout differs
from language to language, so the table is tried on all of them (src/lang/lang.rc and
translations/*/salamand.slt). At several widths:

- no two controls come nearer to each other or cover each other more than in the design layout,
- what lies in a group box stays in it,
- a field, list, group box or line that reaches the right side of the page in the English layout has a row.

Run: python tools/test_cfg_stretch.py        (exit 0 = all right)
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))
WIDER = (1, 60, 101, 700)
FIELDS = ("EDITTEXT", "COMBOBOX", "LISTBOX", "GROUPBOX", "SysListView32", "SysTreeView32", "SS_ETCHEDHORZ")


def ids():
    out = {}
    for f in [*(ROOT / "src").glob("*.rh*"), *(ROOT / "src/lang").glob("*.rh*")]:
        for m in re.finditer(r"^#define\s+(\w+)\s+(\d+)", f.read_text("utf-8-sig", "replace"), re.M):
            out.setdefault(m.group(1), int(m.group(2)))
    text = (ROOT / "src/plugins/shared/statics.rh2").read_text("utf-8-sig", "replace")
    for m in re.finditer(r"^#define\s+(\w+)\s+\(IDC_STATIC_1\+(\d+)\)", text, re.M):
        out[m.group(1)] = out["IDC_STATIC_1"] + int(m.group(2))
    return out


def english(num):
    """{dialog id: {control id: (kind, x, y, cx, cy)}} of the configuration pages"""
    out = {}
    text = (ROOT / "src/lang/lang.rc").read_text("utf-8-sig")
    for m in re.finditer(r"(?ms)^(IDD_CFGPAGE_\w+) DIALOGEX.*?^BEGIN(.*?)^END", text):
        page = out[num[m.group(1)]] = {}
        body = re.sub(r"\n {9,}", " ", m.group(2))
        for line in body.strip().splitlines():
            line = re.sub(r'"(?:[^"]|"")*"', lambda q: '"' + q.group(0)[1:-1].replace(",", ";").replace('"', "") + '"', line.strip())
            r = re.match(r"(\w+)\s+(?:\"[^\"]*\"\s*,\s*)?(\w+)\s*,(.*)$", line)
            if not r:
                continue
            kind = next((k for k in FIELDS if k in line), r.group(1))
            nums = re.search(r"(?:^|,)\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*(?:,|$)", r.group(3))
            page[num.get(r.group(2), -1)] = (kind,) + tuple(int(v) for v in nums.groups())
    return out


def translated(path, pages):
    """the same with the places of a translation"""
    out, cur = {}, None
    for line in path.read_text("utf-8-sig", "replace").splitlines():
        m = re.match(r"\[(\w+)(?: (\d+))?\]", line)
        if m:
            cur = int(m.group(2)) if m.group(1) == "DIALOG" and int(m.group(2)) in pages else None
            continue
        m = re.match(r"(\d+),(-?\d+),(-?\d+),(\d+),(\d+),\d,\"", line)
        if cur is not None and m:
            v = [int(x) for x in m.groups()]
            if v[0] in pages[cur]:
                out.setdefault(cur, {})[v[0]] = (pages[cur][v[0]][0],) + tuple(v[1:])
    return out


def moved(rect, row, delta):
    edge = lambda v, h: v + (delta if h == 2 else delta // 2 if h == 1 else 0)
    kind, x, y, cx, cy = rect
    left, right = row if row else (0, 0)
    return edge(x, left), y, edge(x + cx, right), y + (12 if kind == "COMBOBOX" else cy)


def check(name, pages, table, names):
    errors = []
    for dlg, ctrls in pages.items():
        rows = table.get(dlg, {})
        for delta in WIDER:
            was = {c: moved(r, None, 0) for c, r in ctrls.items()}
            now = {c: moved(r, rows.get(c), delta) for c, r in ctrls.items()}
            for a in ctrls:
                for b in ctrls:
                    if a == b or was[a][1] >= was[b][3] or was[b][1] >= was[a][3]:
                        continue  # not in one row
                    where = f"{name}: {names[dlg]}, +{delta}: {names.get(a, a)} / {names.get(b, b)}"
                    if "GROUPBOX" == ctrls[a][0]:
                        inside = was[a][0] <= was[b][0] and was[b][2] <= was[a][2]
                        if inside and not (now[a][0] <= now[b][0] and now[b][2] <= now[a][2]):
                            errors.append(where + ": leaves its group box")
                    elif ctrls[b][0] != "GROUPBOX" and was[a][0] < was[b][0]:
                        if now[b][0] - now[a][2] < min(was[b][0] - was[a][2], 2):
                            errors.append(where + ": nearer than in the design layout")
    return errors


def main():
    num = ids()
    names = {}
    for k, v in num.items():
        if k.startswith("ID"):
            names.setdefault(v, k)
    pages = english(num)
    names.update({num[k]: k for k in num if k.startswith("IDD_CFGPAGE_")})
    table, errors, rows = {}, [], 0
    for m in re.finditer(r"^    \{(\w+), (\w+), (\d), (\d), (-?\d+)\},", (ROOT / "src/cfgstretch.h").read_text("utf-8-sig"), re.M):
        dlg, ctrl = num[m.group(1)], num[m.group(2)]
        rows += 1
        if ctrl not in pages[dlg]:
            errors.append(f"{m.group(1)} has no control {m.group(2)}")
        if ctrl in table.setdefault(dlg, {}):
            errors.append(f"{m.group(1)}: {m.group(2)} twice")
        table[dlg][ctrl] = (int(m.group(3)), int(m.group(4)))
    if rows < 100 or len(pages) < 25:
        errors.append(f"only {rows} rows and {len(pages)} pages were read")
    for dlg, ctrls in pages.items():
        for c, (kind, x, y, cx, cy) in ctrls.items():
            if kind in FIELDS and x + cx >= 284 and table.get(dlg, {}).get(c, (0, 0))[1] != 2:
                errors.append(f"{names[dlg]}: {names.get(c, c)} reaches the right side and has no row that grows")
    errors += check("english", pages, table, names)
    slts = sorted((ROOT / "translations").glob("*/salamand.slt"))
    for slt in slts:
        t = translated(slt, pages)
        if len(t) < len(pages) - 1:
            errors.append(f"{slt.parent.name}: only {len(t)} pages were read")
        errors += check(slt.parent.name, t, table, names)
    for e in errors:
        print("FAIL", e)
    print(f"{rows} rows, {len(pages)} pages, English and {len(slts)} translations: {len(errors)} errors")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
