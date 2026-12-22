"""Feature 526: every source line that names the system code page is sorted in code-page-lines.tsv.

  python specs/526-lossy-code-page-fallbacks/check_lines.py          compare the table with the source (exit 1 = differences)
  python specs/526-lossy-code-page-fallbacks/check_lines.py --list   print the lines (file, line number, function, text)

A line counts when CP_ACP, CP_THREAD_ACP or GetACP( stands in its code; a line that has it only in a
comment does not. src/common/dep (vendored) and src/saltests (checks) are outside. A row is found by its
file and text, so moved lines need no change; the table was made for the tree of this feature.
"""
import collections, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
TOKEN = re.compile(r'\bCP_(?:THREAD_)?ACP\b|\bGetACP\s*\(')
EXTS = ('.cpp', '.h', '.c', '.inc', '.hpp')
FUNC = re.compile(r'^[A-Za-z_][^;={}]*?([A-Za-z_~][\w:~]*)\s*\(')
KINDS = {'name', 'data', 'fallback', 'text', 'limit', 'test', 'not built'}


def code_only(text):
    """The text with comments blanked, line structure kept."""
    pat = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)
    return pat.sub(lambda m: re.sub(r'[^\n]', ' ', m.group(0)) if m.group(0)[0] == '/' else m.group(0), text)


def lines():
    for base, dirs, files in os.walk(os.path.join(ROOT, 'src')):
        rel = os.path.relpath(base, ROOT).replace(os.sep, '/')
        dirs[:] = sorted(d for d in dirs if f'{rel}/{d}' not in ('src/common/dep', 'src/saltests'))
        for name in sorted(files):
            if not name.lower().endswith(EXTS):
                continue
            raw = open(os.path.join(base, name), encoding='utf-8-sig', errors='replace').read()
            if not TOKEN.search(raw):
                continue
            func = '-'
            for no, (code, full) in enumerate(zip(code_only(raw).split('\n'), raw.split('\n')), 1):
                m = FUNC.match(code)
                if m:
                    func = m.group(1)
                if TOKEN.search(code):
                    yield f'{rel}/{name}', no, func, ' '.join(full.split())


def main():
    found = list(lines())
    if '--list' in sys.argv:
        for f, no, func, text in found:
            print(f'{f}:{no}\t{func}\t{text}')
        return 0
    have = collections.Counter((f, t) for f, _, _, t in found)
    table = collections.Counter()
    bad = 0
    kinds = collections.Counter()
    for i, row in enumerate(open(os.path.join(HERE, 'code-page-lines.tsv'), encoding='utf-8').read().splitlines()[1:], 2):
        cols = row.split('\t')
        if len(cols) != 8 or cols[3] not in KINDS or not all(c.strip() for c in cols):
            print(f'row {i}: wrong or empty column')
            bad += 1
            continue
        table[(cols[0], cols[7])] += int(cols[2])
        kinds[cols[3]] += int(cols[2])
    for key in sorted(set(have) | set(table)):
        if have[key] != table[key]:
            print(f'{key[0]}: source {have[key]}, table {table[key]}: {key[1]}')
            bad += 1
    print(', '.join(f'{k} {v}' for k, v in sorted(kinds.items())))
    print(f'{sum(have.values())} lines in the source, {sum(table.values())} sorted, {bad} difference(s)')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
