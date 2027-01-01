#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
r"""What the OpenSSL inside sftp.spl may not do (feature 572, FR-008): read the environment, a configuration file or a
module, ask on a console, name the folders of the machine it was built on.

    python specs/572-sftp-openssl/probe/library572.py <Release tree> <openssl.lib of it> [<test client>]

<Release tree>   the folder with tandemcommander.exe and plugins\
<openssl.lib>    <build>\obj\Release_x64\openssl\openssl.lib
<test client>    the program of run_hostile_packets.cmd (HOSTILE_EXE_OUT): matrix572.py runs with OPENSSL_CONF set to a file
                 that leaves OpenSSL without any algorithm; the control is the openssl.exe of Git for Windows, which obeys it
Exit: 0 every row passed, 1 a row failed, 2 could not run
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CONF = """openssl_conf = init
[init]
providers = provs
[provs]
null = null_sect
[null_sect]
activate = 1
"""
failed = 0


def row(name, ok, facts):
    global failed
    failed += not ok
    print('%s %-34s %s' % ('PASS' if ok else 'FAIL', name, facts))


def dumpbin():
    vswhere = Path(os.environ['ProgramFiles(x86)']) / 'Microsoft Visual Studio/Installer/vswhere.exe'
    out = subprocess.run([vswhere, '-latest', '-products', '*', '-find', r'VC\Tools\MSVC\**\Hostx64\x64\dumpbin.exe'],
                         capture_output=True, text=True).stdout.splitlines()
    if not out:
        sys.exit('NOT RUN: no dumpbin.exe')
    return out[-1]


def dump(tool, *args):
    return subprocess.run([tool, '/nologo', *args], capture_output=True, text=True, errors='replace', timeout=110).stdout


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    tree, lib = Path(sys.argv[1]), Path(sys.argv[2])
    spl = tree / 'plugins/sftp/sftp.spl'
    tool = dumpbin()
    text = dump(tool, '/imports', str(spl))
    dlls = {m.lower() for m in re.findall(r'^\s{4}(\S+\.dll)\s*$', text, re.M | re.I)}
    names = set(re.findall(r'^\s+[0-9A-F]+ (\w+)\s*$', text, re.M))
    row('imports: no library of OpenSSL', dlls and not {d for d in dlls if re.search('crypto|ssl|eay', d)}, ' '.join(sorted(dlls)))
    asks = {n for n in names if re.match(r'(ReadConsole|SetConsoleMode|GetConsoleMode|WriteConsoleInput|_getch|_getwch)', n)}
    row('imports: nothing that asks', names and not asks, '%d functions; %s' % (len(names), ' '.join(sorted(asks)) or 'no console input'))

    symbols = dump(tool, '/symbols', str(lib))
    undefined = set(re.findall(r'UNDEF\s+notype (?:\(\)\s+)?External\s+\|\s+(\S+)', symbols))
    bad = {u for u in undefined if re.search(r'^(__imp_)?_?(getenv|wgetenv|dupenv|wdupenv)|GetEnvironmentVariable|LoadLibrary|RegOpenKey|RegQueryValue|RegGetValue|ReadConsole|SetConsoleMode|OPENSSL_isservice$', u)}
    row('library: environment, registry, load', len(undefined) > 100 and not bad, '%d outside names; %s' % (len(undefined), ' '.join(sorted(bad)) or 'none of these'))

    random = {n for n in names if re.match(r'(BCryptGenRandom|CryptGenRandom|CryptAcquireContext[AW])$', n)}
    row('plug-in: random numbers of Windows 10', random == {'BCryptGenRandom'}, ' '.join(sorted(random)) or 'none')

    data = re.sub(rb'[ -~]*\\sftp\.pdb', b'', spl.read_bytes()) # the linker's own record of the symbols, as in every module
    paths = [w for w in (str(ROOT), str(ROOT).replace('\\', '/'), 'dep\\openssl\\', os.environ['USERPROFILE'])
             if w.lower().encode() in data.lower() or w.lower().encode('utf-16le') in data.lower()]
    row('plug-in: no folder of this machine', not paths, '%d bytes; %s' % (len(data), paths or 'none found'))

    if len(sys.argv) > 3:
        with tempfile.TemporaryDirectory(prefix='tc572_') as work:
            conf = Path(work) / 'null.cnf'
            conf.write_text(CONF)
            env = dict(os.environ, OPENSSL_CONF=str(conf))
            other = next((p for g in Path(shutil.which('git') or '').resolve().parents
                          for p in (g / 'mingw64/bin/openssl.exe', g / 'usr/bin/openssl.exe') if p.is_file()), None)
            if other:
                codes = [subprocess.run([str(other), 'dgst', '-sha256', str(conf)], env=e, capture_output=True).returncode for e in (None, env)]
                row('control: another OpenSSL obeys it', codes[0] == 0 and codes[1] != 0, 'exit %d without the file, %d with it' % tuple(codes))
            else:
                row('control: another OpenSSL obeys it', False, 'no openssl.exe beside git')
            run = subprocess.run([sys.executable, str(HERE / 'matrix572.py'), sys.argv[3]], env=dict(os.environ, TC572_CONF=str(conf)), capture_output=True, text=True, errors='replace', timeout=100)
            last = (run.stdout.strip().splitlines() or ['?'])[-1]
            row('OPENSSL_CONF is not read', run.returncode == 0 and re.match(r'TOTAL: (\d+) of \1 rows', last) is not None, last)
    print('TOTAL: %s' % ('every row passed' if not failed else '%d failed' % failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
