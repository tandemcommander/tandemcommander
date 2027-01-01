# SPDX-License-Identifier: GPL-2.0-or-later
"""Feature 573: the connection layer of the plug-in (sshlink.cpp, sshkey.cpp over libssh) against real OpenSSH servers.

    python openssh573.py LINK_LOAD_EXE [row name part] [--soak N]

LINK_LOAD_EXE: src/plugins/sftp/test/link_load.cpp (build_client.cmd link_load <file>). Needs Docker with the images tandem-sftp-test
(OpenSSH 9.6) and tandem-sftp-test-10 (Dockerfile here; OpenSSH 10, prefers mlkem768x25519-sha256). Own containers
(tc573-*, --rm) on 127.0.0.1 only, removed at the end.
  threads   8 connections at once, each with the whole work, on both servers and with every cipher
  steps     logins of several steps: key and password, key and questions, password and questions
  stop      the user stops, or the program closes the connection, at random moments
  soak      N key exchanges (1500) with mlkem768x25519-sha256, and with the renewals of RekeyLimit in transfers
  slow      a line with 60 ms there and back (slow_line in this file)
Exit code = failed rows.
"""
import argparse
import asyncio
import concurrent.futures
import os
import socket
import subprocess
import sys
import tempfile
import threading
import time

OLD, NEW = 'tandem-sftp-test', 'tandem-sftp-test-10'
MLKEM, CURVE = 'kex=mlkem768x25519-sha256 ', 'kex=curve25519-sha256 '
CHACHA, GCM = 'cipher=chacha20-poly1305@openssh.com/', 'cipher=aes256-gcm@openssh.com/'
MANY = ['MaxStartups=200:30:300', 'MaxSessions=100']
KBD = ['KbdInteractiveAuthentication=yes', 'UsePAM=yes']
REKEY = ['RekeyLimit=1M 5s']
KEY = 'AuthenticationMethods=publickey'
# name, image, options of sshd, (mode, threads, rounds, kB), the key's type and passphrase, what has to be agreed, delay ms
ROWS = [
    ('threads-old', OLD, [], ('work', 8, 6, 1500), None, CURVE, 0),
    ('threads-new', NEW, [], ('work', 8, 6, 1500), None, MLKEM, 0),
    ('threads-new-rekey', NEW, REKEY, ('work', 8, 3, 6000), None, MLKEM, 0),
    ('threads-gcm-rekey', NEW, REKEY + ['Ciphers=aes256-gcm@openssh.com'], ('work', 8, 3, 6000), None, GCM, 0),
    ('threads-ctr-rekey', NEW, REKEY + ['Ciphers=aes256-ctr', 'MACs=hmac-sha2-256'], ('work', 8, 3, 6000), None, 'mac=hmac-sha2-256/', 0),
    ('threads-etm-rekey', OLD, REKEY + ['Ciphers=aes128-ctr', 'MACs=hmac-sha2-512-etm@openssh.com'], ('work', 8, 3, 6000), None,
     'mac=hmac-sha2-512-etm@openssh.com/', 0),
    ('threads-key', NEW, [KEY], ('work', 8, 4, 300), ('ed25519', ''), MLKEM, 0),
    ('steps-key-password', NEW, [KEY + ',password'], ('work', 4, 4, 300), ('ed25519', 'tandem123'), MLKEM, 0),
    ('steps-key-questions', NEW, KBD + [KEY + ',keyboard-interactive'], ('work', 4, 3, 300), ('ecdsa', ''), MLKEM, 0),
    ('steps-password-questions', OLD, KBD + ['AuthenticationMethods=password,keyboard-interactive'], ('work', 4, 3, 300), None, CURVE, 0),
    ('steps-questions', NEW, KBD + ['AuthenticationMethods=keyboard-interactive'], ('work', 4, 3, 300), None, MLKEM, 0),
    ('steps-key-rsa', OLD, [KEY + ',password'], ('work', 4, 4, 300), ('rsa', ''), CURVE, 0),
    ('stop-new', NEW, REKEY, ('stop', 8, 15, 8000), None, MLKEM, 0),
    ('stop-old', OLD, REKEY, ('stop', 8, 15, 8000), None, CURVE, 0),
    ('stop-slow', NEW, [], ('stop', 8, 15, 3000), None, MLKEM, 30),
    ('slow-work', NEW, [], ('work', 4, 2, 4000), None, MLKEM, 30),
    ('slow-rekey', NEW, REKEY, ('work', 4, 2, 4000), None, MLKEM, 30),
    ('soak', NEW, [], ('connect', 8, 0, 0), None, MLKEM, 0),
]


def docker(*args):
    return subprocess.run(['docker', *args], capture_output=True, text=True, errors='replace', timeout=120)


def ready(port):
    """the port is open before sshd listens: wait for its first line"""
    for _ in range(100):
        try:
            with socket.create_connection(('127.0.0.1', int(port)), 5) as s:
                if s.recv(4) == b'SSH-':
                    return
        except OSError:
            pass
        time.sleep(0.1)


class SlowLine:
    """passes everything on 'ms' later in each direction; the order and the amount stay"""

    def __init__(self, port, ms):
        self.target, self.ms, self.loop = port, ms, asyncio.new_event_loop()
        ready = threading.Event()

        async def start():
            server = await asyncio.start_server(self.client, '127.0.0.1', 0, limit=1 << 22)
            self.port = server.sockets[0].getsockname()[1]
            ready.set()
        self.loop.create_task(start())
        threading.Thread(target=self.loop.run_forever, daemon=True).start()
        ready.wait()

    async def client(self, reader, writer):
        try:
            there, back = await asyncio.open_connection('127.0.0.1', self.target, limit=1 << 22)
        except OSError:
            writer.close()
            return
        await asyncio.gather(self.pipe(reader, back), self.pipe(there, writer))

    async def pipe(self, reader, writer):
        queue = asyncio.Queue()

        async def out():
            while True:
                at, data = await queue.get()
                await asyncio.sleep(max(0, at - self.loop.time()))
                try:
                    if not data:
                        writer.close()
                        return
                    writer.write(data)
                    await writer.drain()
                except OSError:
                    return
        sender = self.loop.create_task(out())
        data = b'x'
        while data:
            try:
                data = await reader.read(1 << 17)
            except OSError:
                data = b''
            queue.put_nowait((self.loop.time() + self.ms / 1000, data))
        await sender


def run(exe, folder, soak, row):
    name, image, options, (mode, threads, rounds, size), key, want, delay = row
    if mode == 'connect':
        rounds = (soak + threads - 1) // threads
    box = 'tc573-%d-%s' % (os.getpid(), name)
    more = [x for o in MANY + options + (['PerSourcePenalties=no'] if image == NEW else []) for x in ('-o', o)]
    started = docker('run', '-d', '--rm', '--name', box, '-p', '127.0.0.1::22', image, '/usr/sbin/sshd', '-D', '-e', *more)
    if started.returncode:
        return False, name, started.stderr
    try:
        port = docker('port', box, '22/tcp').stdout.split(':')[-1].strip()
        args = []
        if key:
            docker('exec', box, 'sh', '-c',
                   'mkdir -p /home/tctest/.ssh; cd /tmp; ssh-keygen -q -t %s -N "%s" -f k; cat k.pub > /home/tctest/.ssh/authorized_keys; '
                   'chown -R tctest /home/tctest/.ssh; chmod 700 /home/tctest/.ssh; chmod 600 /home/tctest/.ssh/authorized_keys' % key)
            args = [os.path.join(folder, name), key[1]]
            with open(args[0], 'w', newline='\n') as f:
                f.write(docker('exec', box, 'cat', '/tmp/k').stdout)
        ready(port)
        if delay:
            port = str(SlowLine(port, delay).port)
        done = subprocess.run([exe, port, mode, str(threads), str(rounds), str(size), *args], capture_output=True, text=True,
                              errors='replace', timeout=400)
        left = docker('exec', box, 'sh', '-c', 'ls /home/tctest | grep -c "^load-"').stdout.strip()
    finally:
        docker('rm', '-f', box)
    lines = done.stdout.splitlines()
    problems = [x for x in lines if x.startswith('FAIL')][:3] + [] if done.returncode == 0 else ['exit %s' % done.returncode] + lines[:12]
    if want not in done.stdout.split('\n')[0] + ' ':
        problems.append('not agreed: ' + want + ' | ' + lines[0])
    if mode == 'work' and left != '0':
        problems.append('%s files left on the server' % left)
    return not problems, name, ' | '.join(problems + [x for x in lines if ' rounds done' in x or x.startswith('SPEED')])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('exe')
    parser.add_argument('part', nargs='?', default='')
    parser.add_argument('--soak', type=int, default=1500)
    args = parser.parse_args()
    rows = [r for r in ROWS if args.part in r[0]]
    failed = 0
    with tempfile.TemporaryDirectory(prefix='tc573-') as folder, concurrent.futures.ThreadPoolExecutor(5) as pool:
        for ok, name, text in pool.map(lambda row: run(os.path.abspath(args.exe), folder, args.soak, row), rows):
            failed += not ok
            print('%s %-26s %s' % ('PASS' if ok else 'FAIL', name, text), flush=True)
    print('TOTAL: %d of %d rows passed' % (len(rows) - failed, len(rows)))
    return failed or not rows


if __name__ == '__main__':
    sys.exit(main())
