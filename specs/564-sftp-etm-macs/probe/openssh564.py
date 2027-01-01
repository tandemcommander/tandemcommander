# SPDX-License-Identifier: GPL-2.0-or-later
"""Feature 564: the plug-in's algorithms and the vendored libssh2 against a real OpenSSH set as in GitHub issue #46.

    python openssh564.py [--mb 50] [--tree NAME=LIBSSH2_FOLDER] [--macs LIST] [--image NAME] [--out FILE]

Needs Docker and the image tandem-sftp-test (user tctest). Own containers (tc564-*, --rm) on 127.0.0.1 only.
The client is hostile_packets.c built by run_hostile_packets.cmd, so heap damage and leaks count too.
  transfer  the MACs of the issue, and each ETM MAC alone, with AES-CTR and chacha20-poly1305: upload (SHA-256 on the
            server) and download (compared by the client) by password, ECDSA, RSA and Ed25519 key; RekeyLimit 1M 10s
  same      servers that have an ordinary MAC: the two MACs of 0.7.0 and today's four agree on the same algorithms
  message   a server with nothing in common in one kind: the text that is shown
  openssl   (feature 572) the host key types, the key files and the signatures the library can do since it is built with OpenSSL
--image: another image with sshd, sftp and the user tctest / tandem123, for example of a newer OpenSSH.
--macs gives the client another list for the transfers (the negative control: hmac-sha2-256,hmac-sha2-512).
Exit code = failed rows.
"""
import argparse
import concurrent.futures
import hashlib
import os
import re
import subprocess
import sys
import tempfile
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
IMAGE = 'tandem-sftp-test'
CHACHA = 'chacha20-poly1305@openssh.com'
GCM256, GCM128 = 'aes256-gcm@openssh.com', 'aes128-gcm@openssh.com'
E256, E512, UMAC = 'hmac-sha2-256-etm@openssh.com', 'hmac-sha2-512-etm@openssh.com', 'umac-128-etm@openssh.com'
ISSUE, OLD = ','.join((E256, E512, UMAC)), 'hmac-sha2-256,hmac-sha2-512'
TRANSFERS = [('aes256-ctr', ISSUE), ('aes192-ctr', ISSUE), ('aes128-ctr', ISSUE), (CHACHA, ISSUE),
             ('aes256-ctr', E512), ('aes128-ctr', E512), ('aes256-ctr', E256), (CHACHA, E512),
             (GCM256, OLD), (GCM128, ISSUE)]
SAME = [('the defaults of sshd', []), ('ETM first', ['MACs=%s,%s,%s' % (E512, E256, OLD), 'Ciphers=aes256-ctr']),
        ('ETM and SHA-512', ['MACs=%s,hmac-sha2-512' % ISSUE, 'Ciphers=aes128-ctr']),
        ('ordinary only', ['MACs=' + OLD, 'Ciphers=aes256-ctr'])]
WANT = 'The server offers no %s this program supports'
MESSAGES = [('key exchange method', ['KexAlgorithms=sntrup761x25519-sha512@openssh.com']), ('host key type', ['HostKeyAlgorithms=ssh-rsa']),
            ('cipher', ['Ciphers=aes256-cbc,3des-cbc']),
            ('message authentication code (MAC)', ['MACs=' + UMAC, 'Ciphers=aes256-ctr']),
            ('message authentication code (MAC)', ['MACs=' + UMAC, 'Ciphers=' + CHACHA])]
SHA1 = ['PubkeyAcceptedAlgorithms=ssh-rsa', 'PasswordAuthentication=yes']
# name, options of sshd, the key file (its ssh-keygen arguments; None: by password), what the client has to say
OPENSSL = [('the host key of 0.8.0 stays', [], None, 'hostkey=ecdsa-sha2-nistp256'),
           ('only an Ed25519 host key', ['HostKeyAlgorithms=ssh-ed25519'], None, 'hostkey=ssh-ed25519'),
           ('RSA and Ed25519 host keys', ['HostKeyAlgorithms=ssh-ed25519,rsa-sha2-256,rsa-sha2-512'], None, 'hostkey=rsa-sha2-256'),
           ('Curve25519 is agreed on', [], None, 'kex=curve25519-sha256 '),
           ('Curve25519 by its old name', ['KexAlgorithms=curve25519-sha256@libssh.org'], None, 'kex=curve25519-sha256@libssh.org '),
           ('an RSA key, rsa-sha2-256 only', ['PubkeyAcceptedAlgorithms=rsa-sha2-256'], '-t rsa', 'STAGE login ok'),
           ('an RSA key, SHA-1 only', SHA1, '-t rsa', 'STAGE login fail -51 '),
           ('a classic PEM RSA key with a passphrase', [], '-t rsa -m PEM', 'STAGE login ok'),
           ('a PKCS#8 RSA key with a passphrase', [], '-t rsa -m PKCS8', 'STAGE login ok'),
           ('a classic PEM ECDSA key with a passphrase', [], '-t ecdsa -m PEM', 'STAGE login ok'),
           ('a PKCS#8 ECDSA key with a passphrase', [], '-t ecdsa -b 521 -m PKCS8', 'STAGE login ok'),
           ('an Ed25519 key with a passphrase', [], '-t ed25519', 'STAGE login ok')]


def docker(*args):
    return subprocess.run(['docker', *args], capture_output=True, text=True, errors='replace', timeout=120)


class Sshd:
    def __init__(self, name, options):
        self.name, self.options = 'tc564-%d-%s' % (os.getpid(), name), options

    def __enter__(self):
        more = [x for o in self.options for x in ('-o', o)]
        started = docker('run', '-d', '--rm', '--name', self.name, '-p', '127.0.0.1::22', IMAGE, '/usr/sbin/sshd', '-D', '-e',
                         '-o', 'LogLevel=DEBUG1', *more)
        if started.returncode:
            raise SystemExit('NOT RUN: ' + started.stderr)
        self.port = docker('port', self.name, '22/tcp').stdout.split(':')[-1].strip()
        time.sleep(1)
        return self

    def __exit__(self, *unused):
        docker('rm', '-f', self.name)

    def log(self):
        got = docker('logs', self.name)
        return got.stdout + got.stderr


def client(exe, port, *args):
    return subprocess.run([exe, port, *args], capture_output=True, text=True, errors='replace', timeout=200)


def broken(done):
    return ['exit %d' % done.returncode] * (done.returncode != 0) + [
        x for x in done.stdout.splitlines() if x.startswith(('[CRASH', '[HANG', '[BAD'))]


def transfers(number, exe, size, want, folder, macs):
    cipher, offer = TRANSFERS[number]
    title = '%s, %s' % (cipher.split('@')[0], 'MACs of the issue' if offer == ISSUE else offer.split('@')[0])
    lines = []
    with Sshd('transfer-%d' % number, ['RekeyLimit=1M 10s', 'Ciphers=' + cipher, 'MACs=' + offer]) as sshd:
        docker('exec', sshd.name, 'sh', '-c',
               'touch /file; chmod 666 /file; mkdir -p /home/tctest/.ssh; cd /tmp; '
               'ssh-keygen -q -t ecdsa -N "" -f ec; ssh-keygen -q -t rsa -b 3072 -N "" -f rsa; '
               'ssh-keygen -q -t ed25519 -N "" -f ed; cat ec.pub rsa.pub ed.pub > /home/tctest/.ssh/authorized_keys; chown -R tctest /home/tctest/.ssh; '
               'chmod 700 /home/tctest/.ssh; chmod 600 /home/tctest/.ssh/authorized_keys')
        logins = [('password', [])]
        for kind in ('ec', 'rsa', 'ed'):
            file = os.path.join(folder, '%s-%d' % (kind, number))
            with open(file, 'w', newline='\n') as f:
                f.write(docker('exec', sshd.name, 'cat', '/tmp/' + kind).stdout)
            logins.append((kind + ' key', [file]))
        for login, key in logins:
            docker('exec', sshd.name, 'sh', '-c', ': > /file')
            for op in ('upload', 'download'):
                before = sshd.log().count('SSH2_MSG_NEWKEYS received')
                done = client(exe, sshd.port, op + (':macs=' + macs if macs else ''), *key)
                log = sshd.log()
                count = log.count('SSH2_MSG_NEWKEYS received') - before - 1
                problems = broken(done) + [x for x in done.stdout.splitlines() if ' fail ' in x]
                if 'BYTES %d, bad reads 0' % size not in done.stdout:
                    problems.append('not the whole file')
                if op == 'upload' and docker('exec', sshd.name, 'sha256sum', '/file').stdout.split(' ')[0] != want:
                    problems.append('the file on the server differs')
                if count < size // 2000000:
                    problems.append('only %d renewals' % count)
                if number == 0 and login == 'password' and op == 'upload':
                    lines += ['      sshd: ' + x.strip() for x in log.splitlines() if 'kex: client->server' in x][:1]
                lines.append('%s  transfer  %-8s %-8s %s; %d key renewals%s' % (
                    'FAIL' if problems else 'PASS', login, op, title, count, ''.join(' | ' + p for p in problems)))
    return lines


def same(number, exe):
    name, options = SAME[number]
    with Sshd('same-%d' % number, options) as sshd:
        runs = [client(exe, sshd.port, 'handshake' + more) for more in (':macs=' + OLD, '')]
    got = [''.join(re.findall('^AGREED (.*)', r.stdout, re.M)) for r in runs]
    bad = not got[0] or got[0] != got[1] or any(broken(r) for r in runs)
    return ['%s  same      %s: %s%s' % ('FAIL' if bad else 'PASS', name, got[0], ' | now ' + got[1] if got[0] != got[1] else '')]


def message(number, exe):
    kind, options = MESSAGES[number]
    with Sshd('message-%d' % number, options) as sshd:
        done = client(exe, sshd.port, 'handshake')
        log = [x.strip() for x in sshd.log().splitlines() if 'Unable to negotiate' in x]
    text = ''.join(re.findall(r'^STAGE handshake fail -5 \d+ (.*) \(last -5\)', done.stdout, re.M))
    bad = text != WANT % kind or broken(done)
    return ['%s  message   %s: "%s"%s' % ('FAIL' if bad else 'PASS', options[-1], text, ' | sshd: ' + log[0].split('port')[-1] if log else '')]


def openssl(number, exe, folder):
    name, options, key, want = OPENSSL[number]
    with Sshd('openssl-%d' % number, options) as sshd:
        args = ['stat']
        if key:
            docker('exec', sshd.name, 'sh', '-c',
                   'mkdir -p /home/tctest/.ssh; cd /tmp; ssh-keygen -q %s -N tandem123 -f k; '
                   'cat k.pub > /home/tctest/.ssh/authorized_keys; chown -R tctest /home/tctest/.ssh; '
                   'chmod 700 /home/tctest/.ssh; chmod 600 /home/tctest/.ssh/authorized_keys' % key)
            file = os.path.join(folder, 'openssl-%d' % number)
            with open(file, 'w', newline='\n') as f:
                f.write(docker('exec', sshd.name, 'cat', '/tmp/k').stdout)
            args = ['key', file, 'tandem123']
        done = client(exe, sshd.port, *args)
    problems = broken(done) + ([] if want in done.stdout else ['"%s" is missing' % want])
    told = [x for x in done.stdout.splitlines() if want in x] or [done.stdout[:300]]
    return ['%s  openssl   %s: %s%s' % ('FAIL' if problems else 'PASS', name, told[0], ''.join(' | ' + p for p in problems))]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--mb', type=int, default=50)
    parser.add_argument('--tree', default='vendored=' + os.path.join(ROOT, 'src', 'common', 'dep', 'libssh2'))
    parser.add_argument('--macs')
    parser.add_argument('--image', default=IMAGE)
    parser.add_argument('--out')
    args = parser.parse_args()
    globals()['IMAGE'] = args.image
    size, (name, tree) = args.mb * 1000000, args.tree.split('=', 1)
    period = bytes((i * 7 + (i >> 8)) & 255 for i in range(65536))
    want = hashlib.sha256((period * (size // 65536 + 1))[:size]).hexdigest()
    with tempfile.TemporaryDirectory(prefix='tc564-') as folder:
        exe = os.path.join(folder, 'client.exe')
        env = dict(os.environ, HOSTILE_EXE_OUT=exe, CL='/DTRANSFER_SIZE=%d /DWATCHDOG_MS=150000' % size)
        done = subprocess.run(['cmd', '/c', os.path.join(ROOT, 'src', 'plugins', 'sftp', 'test', 'run_hostile_packets.cmd'),
                               os.path.abspath(tree)], env=env, capture_output=True, text=True, errors='replace', timeout=300)
        if not os.path.exists(exe):
            raise SystemExit('the client was not built: ' + done.stdout[-600:])
        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            jobs = [pool.submit(transfers, n, exe, size, want, folder, args.macs) for n in range(len(TRANSFERS))]
            jobs += [pool.submit(same, n, exe) for n in range(len(SAME))]
            jobs += [pool.submit(message, n, exe) for n in range(len(MESSAGES))]
            jobs += [pool.submit(openssl, n, exe, folder) for n in range(len(OPENSSL))]
            lines = [line for job in jobs for line in job.result()]
    text = ['%s, libssh2 %s, %d MB' % (docker('run', '--rm', IMAGE, 'sshd', '-V').stderr.strip(), name, args.mb), *lines]
    rows = [x for x in lines if x.startswith(('PASS', 'FAIL'))]
    failed = sum(x.startswith('FAIL') for x in rows)
    text.append('TOTAL: %d of %d rows passed' % (len(rows) - failed, len(rows)))
    print('\n'.join(text))
    if args.out:
        with open(args.out, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(text) + '\n')
    return failed


if __name__ == '__main__':
    sys.exit(main())
