# SPDX-License-Identifier: GPL-2.0-or-later
"""Feature 538: the vendored libssh2 against a real OpenSSH that renews the keys all the time.

    python openssh538.py [--mb 50] [--tree NAME=LIBSSH2_FOLDER ...] [--out FILE]

Needs Docker and the image tandem-sftp-test (the server of the container tandem-sftp; user tctest).
For every cipher the plug-in offers (ApplyAlgorithmPreferences in src/plugins/sftp/session.cpp: no
GCM - the WinCNG build has none) an own container runs sshd with RekeyLimit 1M 10s and that cipher
alone, published on 127.0.0.1 only and removed at the end; further containers do the same for the
other key exchange methods. Each one, by password, by an ECDSA key and by an RSA key: upload of a file, its
SHA-256 on the server; download, compared byte by byte by the client. The client is
hostile_packets.c built by run_hostile_packets.cmd with a bigger file, so heap damage and leaks
count too. A leg passes when the content is right, the heap sound and the server renewed its keys at
least mb/2 times. Exit code = failed legs of the first tree (the others are only for comparison).
"""
import argparse
import concurrent.futures
import hashlib
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
IMAGE = 'tandem-sftp-test'
CHACHA, CTR = 'chacha20-poly1305@openssh.com', 'aes256-ctr'
CASES = [(CHACHA, None), ('aes256-ctr', None), ('aes192-ctr', None), ('aes128-ctr', None),
         (CHACHA, 'diffie-hellman-group14-sha256'), (CTR, 'diffie-hellman-group-exchange-sha256'),
         (CHACHA, 'diffie-hellman-group16-sha512'), (CTR, 'ecdh-sha2-nistp521')]


def docker(*args, **more):
    return subprocess.run(['docker', *args], capture_output=True, text=True, errors='replace', timeout=120, **more)


def build(name, tree, size, folder):
    exe = os.path.join(folder, name + '.exe')
    env = dict(os.environ, HOSTILE_EXE_OUT=exe, CL='/DTRANSFER_SIZE=%d /DWATCHDOG_MS=150000' % size)
    done = subprocess.run(['cmd', '/c', os.path.join(ROOT, 'src', 'plugins', 'sftp', 'test', 'run_hostile_packets.cmd'),
                           os.path.abspath(tree)], env=env, capture_output=True, text=True, errors='replace', timeout=300)
    if not os.path.exists(exe):
        raise SystemExit('the client was not built: ' + done.stdout[-600:])
    return exe


def case(number, exes, size, want, folder):
    cipher, kex = CASES[number]
    name = 'tc538-openssh-%d' % number
    options = ['-o', 'RekeyLimit=1M 10s', '-o', 'LogLevel=DEBUG1', '-o', 'Ciphers=' + cipher]
    options += ['-o', 'KexAlgorithms=' + kex] if kex else []
    title = '%s, %s' % (cipher.split('@')[0], kex or 'default key exchange')
    lines = []
    started = docker('run', '-d', '--rm', '--name', name, '-p', '127.0.0.1::22', IMAGE, '/usr/sbin/sshd', '-D', '-e', *options)
    if started.returncode:
        return [(None, 'NOT RUN  %s: %s' % (title, started.stderr.strip()))]
    try:
        port = docker('port', name, '22/tcp').stdout.split(':')[-1].strip()
        docker('exec', name, 'sh', '-c',
               'touch /file; chmod 666 /file; mkdir -p /home/tctest/.ssh; cd /tmp; '
               'ssh-keygen -q -t ecdsa -N "" -f ec; ssh-keygen -q -t rsa -b 3072 -N "" -f rsa; '
               'cat ec.pub rsa.pub > /home/tctest/.ssh/authorized_keys; chown -R tctest /home/tctest/.ssh; '
               'chmod 700 /home/tctest/.ssh; chmod 600 /home/tctest/.ssh/authorized_keys')
        logins = [('password', [])]
        for kind in ('ec', 'rsa'):
            file = os.path.join(folder, '%s-%d' % (kind, number))
            with open(file, 'w', newline='\n') as f:
                f.write(docker('exec', name, 'cat', '/tmp/' + kind).stdout)
            logins.append(('%s key' % kind, [file]))

        def renewals():
            log = docker('logs', name)
            return (log.stdout + log.stderr).count('SSH2_MSG_NEWKEYS received')
        for tree, exe in exes:
            for login, more in logins:
                docker('exec', name, 'sh', '-c', ': > /file')
                for op in ('upload', 'download'):
                    before = renewals()
                    done = subprocess.run([exe, port, op, *more], capture_output=True, text=True, errors='replace', timeout=200)
                    count = renewals() - before - 1
                    problems = [] if done.returncode == 0 else ['exit %d' % done.returncode]
                    problems += [x for x in done.stdout.splitlines() if ' fail ' in x or x.startswith(('[CRASH', '[HANG', 'HEAP'))
                                 and not x.startswith('HEAP bad-frees=0 never-freed=0')]
                    if 'BYTES %d, bad reads 0' % size not in done.stdout:
                        problems.append('not the whole file')
                    if op == 'upload' and docker('exec', name, 'sha256sum', '/file').stdout.split(' ')[0] != want:
                        problems.append('the file on the server differs')
                    if count < size // 2000000:
                        problems.append('only %d renewals' % count)
                    lines.append((tree if problems else None, '%s  %-8s %-9s %-8s %s; %d key renewals%s' % (
                        'FAIL' if problems else 'PASS', tree, login, op, title, count, ''.join(' | ' + p for p in problems))))
    finally:
        docker('rm', '-f', name)
    return lines


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--mb', type=int, default=50)
    parser.add_argument('--tree', action='append', help='NAME=FOLDER; default: the vendored tree')
    parser.add_argument('--out')
    args = parser.parse_args()
    size = args.mb * 1000000
    trees = [t.split('=', 1) for t in args.tree or ['vendored=' + os.path.join(ROOT, 'src', 'common', 'dep', 'libssh2')]]
    period = bytes((i * 7 + (i >> 8)) & 255 for i in range(65536))
    want = hashlib.sha256((period * (size // 65536 + 1))[:size]).hexdigest()
    with tempfile.TemporaryDirectory(prefix='tc538-') as folder:
        exes = [(name, build(name, tree, size, folder)) for name, tree in trees]
        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            results = list(pool.map(lambda n: case(n, exes, size, want, folder), range(len(CASES))))
    lines = [line for part in results for line in part]
    text = ['%d MB, RekeyLimit 1M 10s, %s' % (args.mb, docker('run', '--rm', IMAGE, 'sshd', '-V').stderr.strip() or 'OpenSSH')]
    text += [line for _, line in lines]
    for name, _ in trees:
        mine = [line for _, line in lines if re.match(r'\w+ +%s ' % re.escape(name), line)]
        text.append('TOTAL %s: %d of %d legs passed' % (name, sum(x.startswith('PASS') for x in mine), len(mine)))
    print('\n'.join(text))
    if args.out:
        with open(args.out, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(text) + '\n')
    first = trees[0][0]
    return sum(1 for bad, line in lines if bad == first or line.startswith('NOT RUN')) or (0 if lines else 1)


if __name__ == '__main__':
    sys.exit(main())
