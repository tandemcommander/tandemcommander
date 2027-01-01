# SPDX-License-Identifier: GPL-2.0-or-later
r"""Makes src/common/dep/openssl from a release archive of OpenSSL (feature 572).

    python tools/openssl/import_openssl.py <openssl-3.5.x.tar.gz>            write the tree
    python tools/openssl/import_openssl.py <openssl-3.5.x.tar.gz> --check    say whether it equals what is made here

Nobody who builds the program runs this: the tree holds the generated files. It is for who brings in a new release:
set the version and the SHA-256 (from the release's own .sha256 file) in src/common/dep/openssl/readme.txt, run it,
read `git diff`, build, run the suites the readme names.

What it does: compares the SHA-256, unpacks into a folder of its own below %TEMP%, runs OpenSSL's Configure with SWITCHES,
lets OpenSSL's own makefile make the generated files (headers, tables, the assembler code for ml64), and copies what the static
libcrypto and its default provider are made of: the compiled files, every header they can reach, and the
scripts and templates the generated files were made from. It writes vcxproj\openssl_files.props, the list for MSBuild.

Needs: Visual Studio 2022 (nmake, ml64) and a Perl. The one of Git for Windows is enough: the four modules it lacks are
only loaded, never really used, and are replaced by the stubs below.
Exit: 0 = done / equal, 1 = --check found a difference, 2 = refused or failed.
"""
import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[2]
TREE = ROOT / 'src' / 'common' / 'dep' / 'openssl'
OWN = {'readme.txt', 'vcxproj/openssl.vcxproj', 'vcxproj/tc_openssl_env.h'}  # written by hand, never touched here
LIST = 'vcxproj/openssl_files.props'

# what the SFTP plug-in does not need, and what must not be in a plug-in (see the readme)
SWITCHES = """no-shared no-module no-engine no-apps no-tests no-docs no-tls no-dtls no-quic no-legacy no-autoload-config
no-atexit no-pinshared no-ui-console no-sock no-http no-comp no-dso no-async no-uplink no-thread-pool no-default-thread-pool no-deprecated
no-aria no-argon2 no-bf no-blake2 no-camellia no-cast no-chacha no-cmac no-cmp no-cms no-ct no-dsa no-ec2m no-gost no-idea
no-integrity-only-ciphers no-md4 no-mdc2 no-ml-dsa no-multiblock no-nextprotoneg no-ocb no-ocsp no-poly1305 no-psk no-rc2
no-rc4 no-rfc3779 no-rmd160 no-seed no-siphash no-siv no-slh-dsa no-sm2 no-sm3 no-sm4 no-srp no-srtp no-ts no-whirlpool
no-capieng no-padlockeng no-winstore""".split()

LIBRARIES = ('libcrypto', 'providers/libcommon.a', 'providers/libdefault.a')
INCLUDES = ['.', 'include', 'crypto', 'crypto/modes', 'providers/common/include', 'providers/common/include/prov',
            'providers/implementations/include', 'providers/fips/include']
ENVIRONMENT = re.compile(r'\bgetenv\s*\(|GetEnvironmentVariable')

STUBS = {
    'Locale/Maketext/Simple.pm': """package Locale::Maketext::Simple;
sub import { my $to = caller; no strict 'refs';
  *{"${to}::loc"} = sub { my ($t, @a) = @_; $t =~ s/%(\\d+)/$a[$1-1]/g; $t } }
1;
""",
    'ExtUtils/MakeMaker.pm': """package ExtUtils::MakeMaker;
package MM;
sub maybe_command { my ($s, $f) = @_; return -f $f ? $f : -f "$f.exe" ? "$f.exe" : undef }
1;
""",
    'Pod/Usage.pm': """package Pod::Usage;
sub import { my $to = caller; no strict 'refs'; *{"${to}::pod2usage"} = sub { die "usage" } }
1;
""",
}

DUMP = r"""use configdata;
for my $l (@ARGV) {
  print "D\t$_\n" for @{$unified_info{defines}{$l} || []};
  my @todo = @{$unified_info{sources}{$l}};
  while (my $o = shift @todo) { if ($unified_info{sources}{$o}) { push @todo, @{$unified_info{sources}{$o}} } else { print "S\t$o\n" } } }
for my $g (sort keys %{$unified_info{generate}}) { print "G\t$g\t", join("\t", @{$unified_info{generate}{$g}},
  @{$unified_info{depends}{$g} || []}), "\n" }
"""


class Refused(Exception):
    pass


def recorded(name, pattern):
    text = (TREE / 'readme.txt').read_text(encoding='utf-8')
    m = re.search(pattern, text)
    if not m:
        raise Refused('readme.txt names no ' + name)
    return m.group(1)


def unpack(archive, folder, version):
    """the parts of the archive Configure and the library need; the rest (53 MB of tests) stays packed"""
    top = 'openssl-%s/' % version
    with tarfile.open(archive) as tar:
        members = []
        for m in tar:
            if not m.name.startswith(top):
                if m.name.strip('/') == top.strip('/'):
                    continue
                raise Refused('unexpected name in the archive: ' + m.name)
            parts = PurePosixPath(m.name[len(top):]).parts
            big = parts and (parts[0] in ('test', 'fuzz', 'doc', 'demos') or parts[0] == 'external' and parts[1:2] != ('perl',))
            if not big or m.name.endswith('build.info'):
                members.append(m)
        tar.extractall(folder, members, filter='data')
    return folder / top.strip('/')


def visual_studio():
    where = Path(os.environ['ProgramFiles(x86)']) / 'Microsoft Visual Studio' / 'Installer' / 'vswhere.exe'
    out = subprocess.run([str(where), '-latest', '-version', '[17,18)', '-products', '*', '-property', 'installationPath'],
                         capture_output=True, text=True).stdout.strip()
    bat = Path(out) / 'VC' / 'Auxiliary' / 'Build' / 'vcvars64.bat'
    if not out or not bat.is_file():
        raise Refused('Visual Studio 2022 not found')
    got = subprocess.run('"%s" >nul 2>&1 && set' % bat, shell=True, capture_output=True, text=True).stdout
    return dict(line.split('=', 1) for line in got.splitlines() if '=' in line)


def find_perl(given):
    for c in [given, shutil.which('perl'), r'C:\Program Files\Git\usr\bin\perl.exe']:
        if c and Path(c).is_file():
            return Path(c)
    raise Refused('no perl; name one with --perl')


def run(args, cwd, env, what):
    r = subprocess.run(args, cwd=cwd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=900)
    text = r.stdout.decode('utf-8', 'replace')
    if r.returncode:
        raise Refused('%s failed:\n%s' % (what, '\n'.join(text.splitlines()[-25:])))
    return text


def reach(src, start):
    """the files of `start` and every file of the tree they can include, whatever the #if around it says"""
    seen, todo = set(), list(start)
    include = re.compile(r'^[ \t]*#[ \t]*include[ \t]+["<]([^">]+)[">]', re.M)
    while todo:
        name = todo.pop()
        if name in seen:
            continue
        seen.add(name)
        if name.endswith('.asm'):
            continue
        for inc in include.findall((src / name).read_text(encoding='utf-8', errors='replace')):
            for folder in [str(PurePosixPath(name).parent)] + INCLUDES:
                path = os.path.normpath(os.path.join(folder, inc)).replace('\\', '/')
                if not path.startswith('..') and (src / path).is_file():
                    todo.append(path)
                    break
    return seen


def file_list(sources, defines, environment):
    """vcxproj\\openssl_files.props; one object folder for each source folder, so cl gets whole folders at once (/MP)"""
    out = ['<?xml version="1.0" encoding="utf-8"?>',
           '<!-- Written by tools\\openssl\\import_openssl.py - do not edit. -->',
           '<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">',
           '  <PropertyGroup>', '    <OpenSslDefines>%s</OpenSslDefines>' % ';'.join(sorted(defines)),
           '    <OpenSslIncludes>%s</OpenSslIncludes>' % ';'.join(
               '$(MSBuildThisFileDirectory)..\\' + i.replace('/', '\\') if i != '.' else '$(MSBuildThisFileDirectory)..' for i in INCLUDES),
           '  </PropertyGroup>', '  <ItemGroup>']
    for name in sorted(sources):
        path = '$(MSBuildThisFileDirectory)..\\' + name.replace('/', '\\')
        if name.endswith('.asm'):
            out.append('    <MASM Include="%s" />' % path)
            continue
        out.append('    <ClCompile Include="%s">' % path)
        out.append('      <ObjectFileName>$(IntDir)%s\\</ObjectFileName>' % str(PurePosixPath(name).parent).replace('/', '\\'))
        if name in environment:
            out.append('      <ForcedIncludeFiles>$(MSBuildThisFileDirectory)tc_openssl_env.h</ForcedIncludeFiles>')
        out.append('    </ClCompile>')
    out += ['  </ItemGroup>', '</Project>', '']
    return '\n'.join(out).encode()


def make(archive, perl, work):
    version, digest = recorded('version', r'Vendored version: release (3\.\d+\.\d+)'), recorded('SHA-256', r'SHA-256\s+([0-9a-f]{64})')
    with open(archive, 'rb') as f:
        got = hashlib.file_digest(f, 'sha256').hexdigest()
    if got != digest:
        raise Refused('the archive has the SHA-256 %s, readme.txt says %s' % (got, digest))
    src = unpack(archive, work, version)
    for name, text in STUBS.items():
        path = work / 'stubs' / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding='ascii')

    env = visual_studio()
    for name in [n for n in env if n.upper().startswith(('OPENSSL', 'PERL5')) or n.upper() in ('CC', 'CFLAGS', 'CPPFLAGS', 'AS', 'ASFLAGS', 'CL', '_CL_')]:
        del env[name]
    path = next(n for n in env if n.upper() == 'PATH')
    env[path] += ';' + str(perl.parent)
    env['CONFIGURE_INSIST'] = '1'        # a Perl with forward slashes is enough for what is made here
    env['SOURCE_DATE_EPOCH'] = '0'       # the date in crypto/buildinf.h
    # a Perl of MSYS splits the list at ':', so the path is given relative to the folder of the sources
    env['PERL5LIB'] = '../stubs'
    run([str(perl), 'Configure', 'VC-WIN64A-masm', *SWITCHES, '--prefix=/none', '--openssldir=/none'], src, env, 'Configure')
    (work / 'dump.pl').write_text(DUMP, encoding='ascii')
    defines, sources, recipes = set(), [], {}
    for line in run([str(perl), '-I.', '../dump.pl', *LIBRARIES], src, env, 'reading configdata.pm').splitlines():
        kind, *rest = line.split('\t')
        if kind == 'D':
            defines.add(rest[0])
        elif kind == 'S':
            sources.append(re.sub(r'\.s$', '.asm', rest[0]))
        elif kind == 'G':
            recipes[re.sub(r'\.s$', '.asm', rest[0])] = [w for r in rest[1:] for w in r.split()]
    sources = sorted(set(sources))
    missing = [s for s in sources + sorted(r for r in recipes if r.endswith('.h')) if not (src / s).is_file()]
    env['CC'] = 'cl'                     # the scripts ask it, then ml64, which instructions it knows
    nmake = ['nmake', '/nologo', '/f', 'makefile', 'PERL=perl']
    nmake[0] = shutil.which('nmake', path=env[path]) or 'nmake'
    run(nmake + ['build_generated', 'crypto/buildinf.h'] + missing, src, env, 'nmake')
    # the flags of the machine are of no use, and the text goes into the binary
    (src / 'crypto' / 'buildinf.h').write_text('/* written by tools/openssl/import_openssl.py */\n'
                                               '#define PLATFORM "platform: VC-WIN64A-masm"\n#define DATE "built on: -"\n'
                                               'static const char compiler_flags[] = "compiler: cl";\n', encoding='ascii')
    files = reach(src, sources)
    generated = sorted(f for f in files if f in recipes)
    scripts = {'LICENSE.txt', 'VERSION.dat', 'configdata.pm.in', 'util/dofile.pl', 'crypto/perlasm/x86_64-xlate.pl'}
    for g in generated:
        scripts |= {w for w in recipes[g] if re.search(r'\.(pl|pm|in|asn1|txt|num)$', w) and (src / w).is_file()}
    environment = {s for s in sources if s.endswith('.c') and ENVIRONMENT.search((src / s).read_text(encoding='utf-8', errors='replace'))}
    result = {f: (src / f).read_bytes() for f in files | scripts}
    result[LIST] = file_list(sources, defines, environment)
    print('%s: %d compiled files (%d assembler), %d headers and included files, %d scripts and templates, %d generated, %d read the environment' % (
        version, len(sources), sum(s.endswith('.asm') for s in sources), len(files) - len(sources), len(scripts), len(generated), len(environment)))
    return result


def plain(data):
    return data.replace(b'\r\n', b'\n')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('archive')
    ap.add_argument('--check', action='store_true', help='compare only')
    ap.add_argument('--perl')
    a = ap.parse_args()
    with tempfile.TemporaryDirectory(prefix='tc_openssl_', ignore_cleanup_errors=True) as work:
        made = make(Path(a.archive).resolve(), find_perl(a.perl), Path(work))
    there = {p.relative_to(TREE).as_posix(): p for p in TREE.rglob('*') if p.is_file()}
    old = set(there) - OWN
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
