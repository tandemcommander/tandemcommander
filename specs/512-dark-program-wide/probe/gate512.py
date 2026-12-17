"""Feature 512 gates before any verification round (maintainer rules 2, 4 and the performance rule).

    python gate512.py <before label> <after label> [--perf-threshold 0.10] [--perf-floor 1.0]

Reads specs/512-dark-program-wide/probe/captures_<label>/ (index.tsv, the PNG files, inventory/*.tsv
and inventory/perf.tsv written by dark512_core.ps1 / dark512_plugins.ps1) and writes
captures_<after>/gate.md with the FULL lists:

  BLANK      every capture pair (same id and theme) whose content - the edge density (pixels whose
             grey differs from the right or the lower neighbour by more than 24) - is under 70 % of
             before's, or whose largest single colour covers more than 98 % of the image while
             before's did not
  INVENTORY  every pair whose visible child windows (class, control id) of the program's windows
             differ: a control visible before and missing or hidden after, or a different count;
             changed texts and changed rectangles (a control moved or resized) are listed
             (InternalGetWindowText; checker round 1)
  PERF       every pair whose paint time (median RDW_UPDATENOW of the captured window) is above
             before * (1 + threshold) and more than 'floor' ms slower
  MISSING    captures present before and missing after (a NOT DRIVEN entry is listed separately)

Exit code: 0 all gates clean, 1 a gate failed, 2 bad input. Pure ASCII, standard library + PIL.
"""
import argparse
import collections
import csv
import os
import sys

from PIL import Image, ImageChops

HERE = os.path.dirname(os.path.abspath(__file__))


def load_index(label):
    # index.tsv (the core probe; it merges the other probes' index files present when it ran) and
    # index_plugins.tsv (the plug-ins probe, which may have run after the core probe)
    rows = {}
    for name in ('index.tsv', 'index_plugins.tsv'):
        path = os.path.join(HERE, 'captures_' + label, name)
        if not os.path.exists(path):
            continue
        with open(path, encoding='utf-8-sig', newline='') as f:
            for r in csv.DictReader(f, delimiter='\t'):
                if r.get('id') and r.get('theme'):
                    rows[(r['id'], r['theme'].lower())] = r
    return rows


def edge_density(path):
    rgb = Image.open(path).convert('RGB')
    im = rgb.convert('L')
    w, h = im.size
    if w < 2 or h < 2:
        return 0, 1.0
    base = im.crop((0, 0, w - 1, h - 1))
    right = im.crop((1, 0, w, h - 1))
    down = im.crop((0, 1, w - 1, h))
    lut = [0] * 25 + [255] * 231
    e1 = ImageChops.difference(base, right).point(lut)
    e2 = ImageChops.difference(base, down).point(lut)
    edges = ImageChops.lighter(e1, e2).histogram()[255]
    colours = rgb.getcolors(1 << 24) or []
    top = max(c for c, _ in colours) if colours else 0
    return edges, (top / float(w * h)) if w * h else 1.0


def load_inventory(label, cid, theme):
    path = os.path.join(HERE, 'captures_' + label, 'inventory', '%s__%s.tsv' % (cid, theme))
    if not os.path.exists(path):
        return None
    vis = collections.Counter()
    texts = {}
    rects = {}
    with open(path, encoding='utf-8', newline='') as f:
        rd = csv.reader(f, delimiter='\t')
        next(rd, None)
        for row in rd:
            if len(row) < 6 or row[0] != 'child' or row[3] != '1':
                continue
            key = (row[1], row[2])
            vis[key] += 1
            texts.setdefault(key, []).append(row[4])
            rects.setdefault(key, []).append(row[5])
    return vis, texts, rects


def load_perf(label):
    path = os.path.join(HERE, 'captures_' + label, 'inventory', 'perf.tsv')
    perf = {}
    if os.path.exists(path):
        with open(path, encoding='utf-8') as f:
            for line in f:
                p = line.rstrip('\n').split('\t')
                if len(p) >= 3:
                    try:
                        perf[(p[0], p[1])] = float(p[2])  # the last line of an id wins
                    except ValueError:
                        pass
    return perf


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('before')
    ap.add_argument('after')
    ap.add_argument('--perf-threshold', type=float, default=0.10)
    ap.add_argument('--perf-floor', type=float, default=1.0)
    a = ap.parse_args()
    try:
        bi, ai = load_index(a.before), load_index(a.after)
    except OSError as e:
        print('bad input: %s' % e)
        return 2
    bdir, adir = os.path.join(HERE, 'captures_' + a.before), os.path.join(HERE, 'captures_' + a.after)
    blank, inv, perf_bad, missing, notdriven, noinv = [], [], [], [], [], 0
    bperf, aperf = load_perf(a.before), load_perf(a.after)
    pairs = 0
    for key in sorted(bi):
        b = bi[key]
        if b['file'] in ('', '-') or not os.path.exists(os.path.join(bdir, b['file'])):
            continue
        r = ai.get(key)
        if r is None or r['file'] in ('', '-') or not os.path.exists(os.path.join(adir, r['file'])):
            (notdriven if r is not None else missing).append((key, (r or {}).get('notes', '')))
            continue
        pairs += 1
        eb, ub = edge_density(os.path.join(bdir, b['file']))
        ea, ua = edge_density(os.path.join(adir, r['file']))
        ratio = (ea / float(eb)) if eb else 1.0
        if (eb >= 50 and ratio < 0.70) or (ua > 0.98 and ub <= 0.98):
            blank.append((key, eb, ea, ratio, ub, ua, r.get('notes', '')))
        ib, ia = load_inventory(a.before, *key), load_inventory(a.after, *key)
        if ib is None or ia is None:
            noinv += 1
        else:
            (vb, tb, rb), (va, ta, ra) = ib, ia
            lost = [(k, vb[k], va.get(k, 0)) for k in vb if va.get(k, 0) < vb[k]]
            extra = [(k, vb.get(k, 0), va[k]) for k in va if vb.get(k, 0) < va[k]]
            changed = [(k, tb[k], ta[k]) for k in vb if k in va and sorted(tb[k]) != sorted(ta[k])]
            # checker round 1 (N-2): a control moved or resized is a change of content as well
            moved = [(k, rb[k], ra[k]) for k in vb if k in va and vb[k] == va[k] and sorted(rb[k]) != sorted(ra[k])]
            if lost or extra or changed or moved:
                inv.append((key, lost, extra, changed + [(k, ['rect ' + x for x in r1], ['rect ' + x for x in r2]) for k, r1, r2 in moved]))
        if key in bperf and key in aperf:
            pb, pa = bperf[key], aperf[key]
            if pa > pb * (1 + a.perf_threshold) and pa - pb > a.perf_floor:
                perf_bad.append((key, pb, pa))
    out = []
    out.append('# Gates %s -> %s\n' % (a.before, a.after))
    out.append('Pairs compared: %d; without an inventory on one side: %d; paint timings: before %d, after %d.\n'
               % (pairs, noinv, len(bperf), len(aperf)))
    out.append('\n## BLANK (%d)\n' % len(blank))
    for (cid, th), eb, ea, ratio, ub, ua, notes in blank:
        out.append('- %s %s: edges %d -> %d (%.2f); largest colour %.3f -> %.3f; notes: %s\n' % (cid, th, eb, ea, ratio, ub, ua, notes[:200]))
    out.append('\n## INVENTORY (%d)\n' % len(inv))
    for (cid, th), lost, extra, changed in inv:
        out.append('- %s %s: lost %s; extra %s; texts changed %s\n' % (cid, th, lost, extra, [(k, x[:3], y[:3]) for k, x, y in changed][:6]))
    out.append('\n## PERF (%d; threshold +%d %% and > %.1f ms)\n' % (len(perf_bad), int(a.perf_threshold * 100), a.perf_floor))
    for (cid, th), pb, pa in perf_bad:
        out.append('- %s %s: %.2f ms -> %.2f ms (%+.0f %%)\n' % (cid, th, pb, pa, (pa / pb - 1) * 100 if pb else 0))
    out.append('\n## MISSING (%d)\n' % len(missing))
    for (cid, th), _ in missing:
        out.append('- %s %s\n' % (cid, th))
    out.append('\n## NOT DRIVEN after, captured before (%d)\n' % len(notdriven))
    for (cid, th), notes in notdriven:
        out.append('- %s %s: %s\n' % (cid, th, notes[:200]))
    ok = not blank and not inv and not perf_bad and not missing
    out.append('\nVERDICT: %s\n' % ('GATES CLEAN' if ok else 'GATES FAILED'))
    with open(os.path.join(adir, 'gate.md'), 'w', encoding='utf-8', newline='\n') as f:
        f.writelines(out)
    print(''.join(out[:2]).strip())
    print('BLANK %d, INVENTORY %d, PERF %d, MISSING %d, NOT DRIVEN %d -> %s' % (len(blank), len(inv), len(perf_bad), len(missing), len(notdriven), 'GATES CLEAN' if ok else 'GATES FAILED'))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
