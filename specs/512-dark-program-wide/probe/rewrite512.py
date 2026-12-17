"""Feature 512, N-B: rebuilds the unpushed commits base..tip with every window-DC
capture masked (the rule of privacy512.py), keeping the DAG, messages, authors
and dates. Prints the new tip; does not move any ref.

  python rewrite512.py <base> <tip>
"""
import csv, io, os, subprocess, sys, tempfile
from PIL import Image, ImageDraw

TOP, SIDE = 31, 8
GREY = (128, 128, 128)
FEATURE = 'specs/512-dark-program-wide/'


def git(*a, inp=None, env=None, text=True):
    r = subprocess.run(['git'] + list(a), input=inp, capture_output=True, text=True, encoding='utf-8', errors='strict', env=env)
    if r.returncode:
        raise SystemExit('git %s failed: %s' % (a, r.stderr))
    return r.stdout


def is_target_name(path):
    b = path.rsplit('/', 1)[-1]
    return b.endswith('.png') and ('-window-surface__' in b or b.endswith('__surface.png') or b == 'diag-surface.png')


def retakes(commit, entries):
    """paths of captures a run's index notes as read from the window DC"""
    out = set()
    for mode, typ, sha, path in entries:
        b = path.rsplit('/', 1)[-1]
        if not (b.endswith('.tsv') and 'index' in b):
            continue
        d = path.rsplit('/', 1)[0]
        txt = git('cat-file', 'blob', sha)
        for row in csv.reader(io.StringIO(txt), delimiter='\t', quoting=csv.QUOTE_NONE):
            if len(row) >= 7 and ('captured again from the window DC' in row[6] or 'read from the window DC (BitBlt)' in row[6]):
                out.add(d + '/' + row[2])
    return out


cache = {}


def masked_blob(sha):
    if sha in cache:
        return cache[sha]
    data = subprocess.run(['git', 'cat-file', 'blob', sha], capture_output=True, check=True).stdout
    im = Image.open(io.BytesIO(data)).convert('RGB')
    w, h = im.size
    px = im.load()
    clean = all(px[x, y] == GREY for y in range(h) for x in range(w) if y < TOP or x < SIDE or x >= w - SIDE or y >= h - SIDE)
    if clean:
        cache[sha] = sha
        return sha
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, w - 1, min(TOP, h) - 1], fill=GREY)
    d.rectangle([0, 0, min(SIDE, w) - 1, h - 1], fill=GREY)
    d.rectangle([max(0, w - SIDE), 0, w - 1, h - 1], fill=GREY)
    d.rectangle([0, max(0, h - SIDE), w - 1, h - 1], fill=GREY)
    buf = io.BytesIO()
    im.save(buf, 'PNG')
    new = subprocess.run(['git', 'hash-object', '-w', '--stdin'], input=buf.getvalue(), capture_output=True, check=True).stdout.decode().strip()
    cache[sha] = new
    return new


def main():
    base, tip = sys.argv[1], sys.argv[2]
    commits = git('rev-list', '--reverse', '--topo-order', '%s..%s' % (base, tip)).split()
    remap = {}
    tmpidx = os.path.join(tempfile.mkdtemp(), 'index')
    changed_total = 0
    for c in commits:
        rawb = subprocess.run(['git', 'cat-file', 'commit', c], capture_output=True, check=True).stdout
        headb, msgb = rawb.split(b'\n\n', 1)
        head = headb.decode('utf-8')
        hdr = {}
        parents = []
        for line in head.split('\n'):
            k, v = line.split(' ', 1)
            if k == 'parent':
                parents.append(v)
            else:
                hdr[k] = v
        ls = git('ls-tree', '-r', '--full-tree', c, '--', FEATURE)
        entries = []
        for line in ls.split('\n'):
            if not line:
                continue
            meta, path = line.split('\t', 1)
            mode, typ, sha = meta.split()
            entries.append((mode, typ, sha, path))
        rt = retakes(c, entries)
        upd = []
        for mode, typ, sha, path in entries:
            if is_target_name(path) or path in rt:
                n = masked_blob(sha)
                if n != sha:
                    upd.append('%s %s\t%s' % (mode, n, path))
        env = dict(os.environ, GIT_INDEX_FILE=tmpidx)
        git('read-tree', c, env=env)
        if upd:
            # bytes: a text pipe on Windows would end the lines with CR LF and the paths with CR
            r = subprocess.run(['git', 'update-index', '--index-info'], input=('\n'.join(upd) + '\n').encode('utf-8'), capture_output=True, env=env)
            if r.returncode or r.stderr:
                raise SystemExit('update-index: %s' % r.stderr.decode('utf-8', 'replace'))
        tree = git('write-tree', env=env).strip()
        def who(v):
            # "Name <mail> 1234567890 +0100"
            name, rest = v.split(' <', 1)
            mail, date = rest.split('> ', 1)
            return name, mail, date
        an, am, ad = who(hdr['author'])
        cn, cm, cd = who(hdr['committer'])
        cenv = dict(os.environ, GIT_AUTHOR_NAME=an, GIT_AUTHOR_EMAIL=am, GIT_AUTHOR_DATE=ad,
                    GIT_COMMITTER_NAME=cn, GIT_COMMITTER_EMAIL=cm, GIT_COMMITTER_DATE=cd)
        args = ['commit-tree', tree]
        for p in parents:
            args += ['-p', remap.get(p, p)]
        r = subprocess.run(['git'] + args, input=msgb, capture_output=True, env=cenv)
        if r.returncode:
            raise SystemExit(r.stderr.decode())
        new = r.stdout.decode().strip()
        remap[c] = new
        changed_total += len(upd)
        print('%s -> %s  masked %d' % (c[:10], new[:10], len(upd)), file=sys.stderr)
    print('blobs masked (per commit, total) %d, distinct %d' % (changed_total, sum(1 for k, v in cache.items() if k != v)), file=sys.stderr)
    print(remap[commits[-1]])


if __name__ == '__main__':
    main()
