"""Feature 512, N-B: verifies that no PNG blob reachable in base..tip shows the
maintainer's screen.

1. every window-DC capture (the rule of privacy512.py, retakes taken from each
   commit's index notes) in every commit of the range has its frame masked;
2. none of the blobs of the old range (old_base..old_tip) that the rule found
   unmasked is reachable from the new tip;
3. a frame scan of every PNG blob in the range: a whole-window capture whose
   outer 7-px ring carries many colours is listed for a look (PrintWindow
   frames and masked frames carry few).

  python verify_privacy512.py <base> <tip> [<old tip>]
"""
import io, subprocess, sys
import numpy as np
from PIL import Image

sys.path.insert(0, __file__.rsplit('\\', 1)[0].rsplit('/', 1)[0])
from rewrite512 import is_target_name, retakes, git, FEATURE, TOP, SIDE, GREY  # noqa: E402


def blob_img(sha):
    data = subprocess.run(['git', 'cat-file', 'blob', sha], capture_output=True, check=True).stdout
    return np.asarray(Image.open(io.BytesIO(data)).convert('RGB'))


def frame_masked(a):
    h, w, _ = a.shape
    m = np.zeros((h, w), bool)
    m[:TOP] = True; m[:, :SIDE] = True; m[:, w - SIDE:] = True; m[h - SIDE:] = True
    return bool((a[m] == np.array(GREY)).all())


def target_blobs(base, tip):
    out = {}
    for c in git('rev-list', '%s..%s' % (base, tip)).split():
        entries = []
        for line in git('ls-tree', '-r', '--full-tree', c, '--', FEATURE).split('\n'):
            if line:
                meta, path = line.split('\t', 1)
                mode, typ, sha = meta.split()
                entries.append((mode, typ, sha, path))
        rt = retakes(c, entries)
        for mode, typ, sha, path in entries:
            if is_target_name(path) or path in rt:
                out.setdefault(sha, path)
    return out


def main():
    base, tip = sys.argv[1], sys.argv[2]
    old = sys.argv[3] if len(sys.argv) > 3 else None
    bad = 0
    tb = target_blobs(base, tip)
    for sha, path in tb.items():
        if not frame_masked(blob_img(sha)):
            print('UNMASKED', sha[:10], path)
            bad += 1
    print('1. window-DC capture blobs in the range: %d, unmasked %d' % (len(tb), bad))
    reach = set(l.split(' ', 1)[0] for l in git('rev-list', '--objects', '%s..%s' % (base, tip)).split('\n') if l)
    if old:
        leaked = [s for s, p in target_blobs(base, old).items() if not frame_masked(blob_img(s))]
        still = [s for s in leaked if s in reach]
        print('2. unmasked blobs of the old range: %d, reachable from the new tip: %d' % (len(leaked), len(still)))
        bad += len(still)
    pngs = [l.split(' ', 1) for l in git('rev-list', '--objects', '%s..%s' % (base, tip)).split('\n') if l.endswith('.png')]
    seen, flagged = set(), 0
    for sha, path in pngs:
        if sha in seen:
            continue
        seen.add(sha)
        a = blob_img(sha)
        h, w, _ = a.shape
        if w < 200 or h < 150:
            continue
        ring = np.concatenate([a[:7].reshape(-1, 3), a[h - 7:].reshape(-1, 3), a[:, :7].reshape(-1, 3), a[:, w - 7:].reshape(-1, 3)])
        n = len(np.unique(ring, axis=0))
        if n > 64:
            flagged += 1
            print('RING %4d colours %s %s' % (n, sha[:10], path))
    print('3. PNG blobs scanned: %d, whole-window ones with a many-coloured outer ring: %d' % (len(seen), flagged))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
