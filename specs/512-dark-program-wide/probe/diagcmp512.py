"""Feature 512: compare diag512_paint.ps1 outputs of alternating runs (HEAD0 vs fixed build).

Usage (from this folder): python diagcmp512.py H1,H2 F1,F2
H* / F* are diag tags (result_diag_<tag>.txt). Per page and theme it prints the whole-page median of
the synchronous repaints (ROW UPDATENOW) and, per child control (ROW CHILD, -Detail) and per child of
the main window (ROW MAINCHILD, -Main), the medians of every run and the ratio of the means F / H.
Children above +10 % and +0.05 ms are marked '<<'. Group lines sum the children by class.
"""
import re
import sys
from collections import defaultdict

H = sys.argv[1].split(',')
F = sys.argv[2].split(',')
num = lambda s: float(s.replace(',', '.'))
page = defaultdict(dict)
child = defaultdict(dict)
for tag in H + F:
    for line in open(f'result_diag_{tag}.txt', encoding='utf-8', errors='replace'):
        m = re.search(r'ROW UPDATENOW \S+ (\w+) (\S+): median ([\d,.]+) ms', line)
        if m:
            page[(m[1], m[2])][tag] = num(m[3])
        m = re.search(r'ROW MAIN \S+ (\w+): median ([\d,.]+) ms', line)
        if m:
            page[(m[1], 'main')][tag] = num(m[2])
        m = re.search(r'ROW CHILD \S+ (\w+) (\S+): (\S+) id (-?\d+) at ([\d,-]+): median ([\d,.]+) ms', line)
        if m:
            child[(m[1], m[2], m[3], m[4], m[5])][tag] = num(m[6])
        m = re.search(r'ROW MAINCHILD \S+ (\w+): (\S+) id (-?\d+) at ([\d,-]+): median ([\d,.]+) ms', line)
        if m:
            child[(m[1], 'main', m[2], m[3], m[4])][tag] = num(m[5])


def mean(v):
    return sum(v) / len(v)


for k, v in sorted(page.items()):
    if all(t in v for t in H + F):
        h = mean([v[t] for t in H])
        f = mean([v[t] for t in F])
        print(f'PAGE {k[0]} {k[1]}: H {[v[t] for t in H]} F {[v[t] for t in F]} ratio {f / h:.3f}')
groups = defaultdict(lambda: [0.0, 0.0, 0])
for k, v in sorted(child.items()):
    if not all(t in v for t in H + F):
        continue
    h = mean([v[t] for t in H])
    f = mean([v[t] for t in F])
    g = groups[(k[0], k[1], k[2])]
    g[0] += h
    g[1] += f
    g[2] += 1
    mark = ' <<' if f > h * 1.1 and f - h > 0.05 else ''
    if max(h, f) >= 0.2 or mark:
        print(f'  {k[0]} {k[1]} {k[2]} {k[3]} {k[4]}: H {[v[t] for t in H]} F {[v[t] for t in F]} ratio {f / h if h else 0:.2f}{mark}')
for k, g in sorted(groups.items()):
    print(f'GROUP {k[0]} {k[1]} {k[2]} x{g[2]}: H {g[0]:.2f} ms F {g[1]:.2f} ms ratio {g[1] / g[0] if g[0] else 0:.3f}')
