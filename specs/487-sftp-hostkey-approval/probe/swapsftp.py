"""An SFTP server for the GUI probe of the host-key approval feature: a man-in-the-middle stand-in
that presents host key A on its first connection and host key B on every later one (mode 'swap'),
or key A always (mode 'same', the control). 127.0.0.1 only, password login; one log line per event.

    python swapsftp.py PORT LOG MODE [USER PASSWORD]

The log names both keys' SHA-256 fingerprints in the OpenSSH form the plug-in shows
('keys A=SHA256:... B=SHA256:...'), every connection with its number and key ('connect 2 key B')
and every password the client sends with the connection and key that received it
('password on 2 key B ok'): the probe decides by those lines which key the credentials reached.
"""
import base64
import hashlib
import socket
import stat as st
import sys
import threading
import time

import paramiko
from paramiko import SFTPAttributes, SFTPServerInterface
from paramiko.sftp import SFTP_NO_SUCH_FILE, SFTP_PERMISSION_DENIED

PORT = int(sys.argv[1])
LOG = sys.argv[2]
MODE = sys.argv[3]
USER = sys.argv[4] if len(sys.argv) > 4 else 'tctest'
PASSWORD = sys.argv[5] if len(sys.argv) > 5 else 'tandem123'
if MODE not in ('swap', 'same'):
    raise SystemExit('MODE must be swap or same')
_lock = threading.Lock()
_count = [0]
NOW = int(time.time())


def log(text):
    with _lock:
        with open(LOG, 'a', encoding='utf-8') as f:
            f.write('%.3f %s\n' % (time.time(), text))


def fingerprint(key):
    return 'SHA256:' + base64.b64encode(hashlib.sha256(key.asbytes()).digest()).decode('ascii').rstrip('=')


KEYS = {'A': paramiko.ECDSAKey.generate(bits=256), 'B': paramiko.ECDSAKey.generate(bits=256)}


class Iface(SFTPServerInterface):
    def canonicalize(self, path):
        return '/'

    def _attrs(self):
        a = SFTPAttributes()
        a.st_mode = st.S_IFDIR | 0o755
        a.st_size = 0
        a.st_uid = a.st_gid = 1000
        a.st_atime = a.st_mtime = NOW
        return a

    def stat(self, path):
        return self._attrs() if path in ('/', '.', '') else SFTP_NO_SUCH_FILE

    def lstat(self, path):
        return self.stat(path)

    def list_folder(self, path):
        return [] if path in ('/', '.', '') else SFTP_NO_SUCH_FILE

    def open(self, path, flags, attr):
        return SFTP_PERMISSION_DENIED


class Server(paramiko.ServerInterface):
    def __init__(self, n, key):
        self.n = n
        self.key = key

    def check_auth_password(self, username, password):
        ok = (username, password) == (USER, PASSWORD)
        log('password on %d key %s %s' % (self.n, self.key, 'ok' if ok else 'wrong'))
        return paramiko.AUTH_SUCCESSFUL if ok else paramiko.AUTH_FAILED

    def get_allowed_auths(self, username):
        return 'password'

    def check_channel_request(self, kind, chanid):
        return paramiko.OPEN_SUCCEEDED if kind == 'session' else paramiko.OPEN_FAILED_ADMINISTRATIVELY_PROHIBITED


def serve(conn, n, key):
    try:
        t = paramiko.Transport(conn)
        t.add_server_key(KEYS[key])
        t.set_subsystem_handler('sftp', paramiko.SFTPServer, Iface)
        t.start_server(server=Server(n, key))
        while t.is_active():
            time.sleep(0.3)
    except Exception as e:
        log('session %d error %r' % (n, e))
    log('disconnected %d' % n)


if __name__ == '__main__':
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(('127.0.0.1', PORT))
    s.listen(8)
    log('start %d mode %s' % (PORT, MODE))
    log('keys A=%s B=%s' % (fingerprint(KEYS['A']), fingerprint(KEYS['B'])))
    while True:
        c, _ = s.accept()
        with _lock:
            _count[0] += 1
            n = _count[0]
        key = 'A' if (MODE == 'same' or n == 1) else 'B'
        log('connect %d key %s' % (n, key))
        threading.Thread(target=serve, args=(c, n, key), daemon=True).start()
