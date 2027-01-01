#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
r"""What the libssh inside sftp.spl may not do (feature 573, FR-013): read the files of the user's own SSH client, a configuration file, the
environment or the registry, write a file, start a program.

    python specs/573-sftp-libssh/probe/library573.py <Release tree> <test client>

<Release tree>  the folder with tandemcommander.exe and plugins\
<test client>   build_client.cmd hostile_packets; it runs the 50 rows of matrix572.py (every algorithm, every kind of key file) and
                writes down everything it asks Windows and the C library for. Its own reading of the key file is the control: it has to
                be seen.
OpenSSL in the same plug-in: specs/572-sftp-openssl/probe/library572.py.
Exit: 0 every row passed, 1 a row failed, 2 could not run
"""
import collections
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
OLD = HERE.parents[1] / '572-sftp-openssl/probe'
sys.dont_write_bytecode = True
sys.path.insert(0, str(OLD))
from library572 import dump, dumpbin  # noqa: E402

KEY_FILE = re.compile(r'^fopen .*\\matrix572_[^\\]*\\[\w-]+$')  # what matrix572.py gives the client
failed = 0


def row(name, ok, facts):
    global failed
    failed += not ok
    print('%s %-34s %s' % ('PASS' if ok else 'FAIL', name, facts))


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    tree, client = Path(sys.argv[1]), sys.argv[2]
    text = dump(dumpbin(), '/imports', str(tree / 'plugins/sftp/sftp.spl'))
    dlls = {m.lower() for m in re.findall(r'^\s{4}(\S+\.dll)\s*$', text, re.M | re.I)}
    row('plug-in: no library of its own', dlls and not {d for d in dlls if re.search('ssh|crypto|ssl|pthread', d)}, '%d libraries of Windows' % len(dlls))
    names = set(re.findall(r'^\s+[0-9A-F]+ (\w+)\s*$', text, re.M))
    bad = sorted(n for n in names if re.match(r'_?w?(getenv|dupenv|putenv|popen|system|exec[lv]|spawn)|(Get|Set|Expand)Environment|LoadLibrary|CreateProcess|ShellExecute|Reg(Open|Query|Get|Set|Create)', n))
    row('plug-in: environment, registry, start', len(names) > 100 and not bad, '%d functions of Windows; %s' % (len(names), ' '.join(bad) or 'none of these'))

    with tempfile.TemporaryDirectory(prefix='tc573_') as work:
        log = Path(work) / 'watch.txt'
        run = subprocess.run([sys.executable, '-B', str(OLD / 'matrix572.py'), client], env=dict(os.environ, TC573_WATCH=str(log)), capture_output=True, text=True,
                             errors='replace', timeout=110)
        last = (run.stdout.strip().splitlines() or [run.stderr[-200:]])[-1]
        row('the matrix, watched', run.returncode == 0 and re.match(r'TOTAL: (\d+) of \1 rows', last) is not None, last)
        asked = collections.Counter(re.sub(r'tc57\d\w*|[0-9a-z_]{8}(?=\\)', '*', line) for line in log.read_text('utf-8', 'replace').splitlines())
    if '--all' in sys.argv:
        for line, count in sorted(asked.items()):
            print('      %4d x %s' % (count, line))
    keys = sum(n for line, n in asked.items() if KEY_FILE.search(line))
    row('control: the key file is seen', keys > 0, '%d times' % keys)
    rest = [line for line in asked if not (KEY_FILE.search(line))]
    row('nothing else is asked for', not rest, '; '.join(rest)[:600] or 'no file, folder, variable or registry key')
    print('TOTAL: %s' % ('every row passed' if not failed else '%d failed' % failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
