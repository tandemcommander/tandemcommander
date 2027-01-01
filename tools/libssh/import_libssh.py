# SPDX-License-Identifier: GPL-2.0-or-later
r"""Makes src/common/dep/libssh from a release archive of libssh and the patches stored beside it (feature 573).

    python tools/libssh/import_libssh.py <libssh-0.12.x.tar.xz>            write the tree
    python tools/libssh/import_libssh.py <libssh-0.12.x.tar.xz> --check    say whether it equals what is made here

Nobody who builds the program runs this. It is for who brings in a new release or changes a patch: set the version and the SHA-256 in
src/common/dep/libssh/readme.txt, run it, read `git diff`, build, run the suites the readme names.

What it does: compares the SHA-256, unpacks into a folder of its own below %TEMP%, takes the sources of the client (SOURCES, the list of
the release's src/CMakeLists.txt for the switches in vcxproj\config.h) and every header they can reach, writes the version header its
CMake would make, applies patches\*.patch in the order of their names, and writes vcxproj\libssh_files.props, the list for MSBuild.

Needs: git (for "git apply"). Exit: 0 = done / equal, 1 = --check found a difference, 2 = refused or failed.
"""
import argparse
import hashlib
import os
import re
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[2]
TREE = ROOT / 'src' / 'common' / 'dep' / 'libssh'
OWN = ('readme.txt', 'patches/', 'vcxproj/')  # written by hand, never touched here
LIST = 'vcxproj/libssh_files.props'
SOURCES = """agent auth base64 bignum buffer callbacks chachapoly channels client config config_parser connect connector crypto_common
curve25519 curve25519_crypto dh dh-gex dh_crypto ecdh ecdh_crypto error external/bcrypt_pbkdf external/blowfish external/chacha
external/poly1305 external/sntrup761 getpass getrandom_crypto gzip hybrid_mlkem init kdf kex known_hosts knownhosts legacy libcrypto log match
md_crypto messages misc mlkem mlkem_crypto options packet packet_cb packet_crypt pcap pki pki_container_openssh pki_context pki_crypto
pki_ed25519_common poll session sntrup761 socket string threads threads/libcrypto threads/noop
threads/winlocks token ttyopts wrapper""".split()
TEXTS = ('COPYING', 'BSD', 'AUTHORS')
INCLUDES = ('include', 'src')


class Refused(Exception):
    pass


def recorded(name, pattern):
    m = re.search(pattern, (TREE / 'readme.txt').read_text(encoding='utf-8'))
    if not m:
        raise Refused('readme.txt names no ' + name)
    return m.group(1)


def reach(src, start):
    """the files of `start` and every file of the release they can include, whatever the #if around it says"""
    seen, todo = set(), list(start)
    include = re.compile(r'^[ \t]*#[ \t]*include[ \t]+["<]([^">]+)[">]', re.M)
    while todo:
        name = todo.pop()
        if name in seen:
            continue
        seen.add(name)
        for inc in include.findall((src / name).read_text(encoding='utf-8', errors='replace')):
            for folder in (str(PurePosixPath(name).parent),) + INCLUDES:
                path = os.path.normpath(os.path.join(folder, inc)).replace('\\', '/')
                if not path.startswith('..') and (src / path).is_file():
                    todo.append(path)
                    break
    return seen


def file_list(sources):
    """vcxproj\\libssh_files.props; one object folder for each source folder: two names are there twice"""
    out = ['<?xml version="1.0" encoding="utf-8"?>',
           '<!-- Written by tools\\libssh\\import_libssh.py - do not edit. -->',
           '<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">', '  <ItemGroup>']
    for name in sorted(sources):
        out.append('    <ClCompile Include="$(MSBuildThisFileDirectory)..\\%s">' % name.replace('/', '\\'))
        out.append('      <ObjectFileName>$(IntDir)%s\\</ObjectFileName>' % str(PurePosixPath(name).parent).replace('/', '\\'))
        out.append('    </ClCompile>')
    out += ['  </ItemGroup>', '</Project>', '']
    return '\n'.join(out).encode()


def make(archive, work):
    version, digest = recorded('version', r'Vendored version: release (\d+\.\d+\.\d+)'), recorded('SHA-256', r'SHA-256\s+([0-9a-f]{64})')
    with open(archive, 'rb') as f:
        got = hashlib.file_digest(f, 'sha256').hexdigest()
    if got != digest:
        raise Refused('the archive has the SHA-256 %s, readme.txt says %s' % (got, digest))
    top = 'libssh-%s/' % version
    with tarfile.open(archive) as tar:
        tar.extractall(work, [m for m in tar if m.name.startswith((top + 'src/', top + 'include/')) or m.name[len(top):] in TEXTS], filter='data')
    src = work / top.strip('/')
    numbers = version.split('.')
    head = (src / 'include/libssh/libssh_version.h.cmake').read_text(encoding='utf-8')
    for name, value in zip(('MAJOR', 'MINOR', 'PATCH'), numbers):
        head = head.replace('@libssh_VERSION_%s@' % name, value)
    (src / 'include/libssh/libssh_version.h').write_text(head, encoding='utf-8', newline='\n')
    sources = ['src/%s.c' % s for s in SOURCES]
    missing = [s for s in sources if not (src / s).is_file()]
    if missing:
        raise Refused('not in the release: ' + ', '.join(missing))
    files = reach(src, sources) | set(TEXTS)
    patches = sorted((TREE / 'patches').glob('*.patch'))
    # the folder is outside every repository, so "git apply" takes the names as they are
    env = dict(os.environ, GIT_CEILING_DIRECTORIES=str(work.parent))
    for p in patches:
        plain_patch = work / p.name
        plain_patch.write_bytes(plain(p.read_bytes()))
        r = subprocess.run(['git', '-c', 'core.autocrlf=false', 'apply', '--whitespace=nowarn', str(plain_patch)], cwd=src, env=env,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
        if r.returncode:
            raise Refused('%s does not apply:\n%s' % (p.name, r.stdout.decode('utf-8', 'replace')))
        for name in re.findall(r'^\+\+\+ b/(\S+)', plain_patch.read_text(encoding='utf-8'), re.M):
            files.add(name)
    result = {f: (src / f).read_bytes() for f in files}
    result[LIST] = file_list(sources)
    print('%s: %d compiled files, %d headers and texts, %d patches' % (version, len(sources), len(files) - len(sources), len(patches)))
    return result


def plain(data):
    return data.replace(b'\r\n', b'\n')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('archive')
    ap.add_argument('--check', action='store_true', help='compare only')
    a = ap.parse_args()
    with tempfile.TemporaryDirectory(prefix='tc_libssh_', ignore_cleanup_errors=True) as work:
        made = make(Path(a.archive).resolve(), Path(work))
    there = {p.relative_to(TREE).as_posix(): p for p in TREE.rglob('*') if p.is_file()}
    old = {n for n in there if not n.startswith(OWN)}
    changed = sorted(n for n in made if n not in there or plain(there[n].read_bytes()) != plain(made[n]))
    gone = sorted(old - set(made))
    if a.check:
        for n in changed:
            print('differs: ' + n)
        for n in gone:
            print('not made by the script: ' + n)
        print('%d files compared, %d differences' % (len(made), len(changed) + len(gone)))
        return 1 if changed or gone else 0
    for n in gone:
        there[n].unlink()
    for n in changed:
        path = TREE / n
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(plain(made[n]))
    print('%d files written, %d removed, %d unchanged' % (len(changed), len(gone), len(made) - len(changed)))
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (Refused, OSError, tarfile.TarError, subprocess.SubprocessError) as e:
        print('refused: %s' % e)
        sys.exit(2)
