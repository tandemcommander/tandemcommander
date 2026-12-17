"""Feature 512: compares diag512_paint.ps1 runs (result_diag_<tag>.txt) - HEAD0 tags against fixed tags.

    python diag_compare.py h1,h2 f1,f2

Per page and theme: the median over the runs of each tag group for PAINT (PrintWindow time to 97 %
content), PAINTDC (window-DC time to 97 % content), UPDATECPU (program Mcycles per synchronous
repaint) and UPDATENOW (ms per synchronous repaint). Prints a Markdown table. Pure ASCII.
"""
import os
import re
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PAT = {
    'PAINT': re.compile(r'ROW PAINT \S+ (\w+) ([\w-]+): median (-?\d+) ms'),
    'PAINTDC': re.compile(r'ROW PAINTDC \S+ (\w+) ([\w-]+): median (-?\d+) ms'),
    'UPDATECPU': re.compile(r'ROW UPDATECPU \S+ (\w+) ([\w-]+): median ([\d.,]+) Mcycles'),
    'UPDATENOW': re.compile(r'ROW UPDATENOW \S+ (\w+) ([\w-]+): median ([\d.,]+) ms'),
}


def load(tags):
    data = {}
    for tag in tags:
        with open(os.path.join(HERE, 'result_diag_%s.txt' % tag), encoding='utf-8', errors='replace') as f:
            for line in f:
                for k, p in PAT.items():
                    m = p.search(line)
                    if m:
                        v = float(m.group(3).replace(',', '.'))
                        if v >= 0:
                            data.setdefault((m.group(1), m.group(2), k), []).append(v)
    return data


def main():
    h = load(sys.argv[1].split(','))
    f = load(sys.argv[2].split(','))
    keys = sorted({(t, p) for t, p, _ in list(h) + list(f)})
    print('| theme | page | PAINT ms H / F | PAINTDC ms H / F | UPDATENOW ms H / F | UPDATECPU Mcyc H / F |')
    print('|---|---|---|---|---|---|')
    for t, p in keys:
        cells = []
        for k in ('PAINT', 'PAINTDC', 'UPDATENOW', 'UPDATECPU'):
            a, b = h.get((t, p, k)), f.get((t, p, k))
            fa = '%.1f' % statistics.median(a) if a else '-'
            fb = '%.1f' % statistics.median(b) if b else '-'
            cells.append('%s / %s' % (fa, fb))
        print('| %s | %s | %s |' % (t, p, ' | '.join(cells)))


if __name__ == '__main__':
    main()
