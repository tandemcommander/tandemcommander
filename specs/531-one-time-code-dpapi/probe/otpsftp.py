"""An SFTP server for the GUI probe of keyboard-interactive logins (127.0.0.1 only).

    python otpsftp.py PORT LOG MODE [PUBKEYFILE]

One log line per event; every answer a client gives is logged with the prompt it answers (the
secrets are the probe's own test values), so the probe decides by the log what was sent where.

Modes:
  pw        keyboard-interactive only, one hidden prompt "Password: "
  otp       keyboard-interactive only: "Password: ", then in a second round "Verification code: "
            (hidden) with an instruction text
  codefirst keyboard-interactive only: the hidden "Verification code: " is the first prompt, then "Password: "
  both      keyboard-interactive only: one round with two prompts, "Password: " hidden and "Code: " visible
  oath      keyboard-interactive only: hidden "One-time password (OATH) for `tctest': " alone
  key       publickey, then (partial success) keyboard-interactive "Verification code: "
  keypw     publickey, then (partial success) password
  pwotp     password, then (partial success) keyboard-interactive "Verification code: "
  plain     password only
  long      as codefirst's first prompt alone, with a hostile name / instruction / prompt text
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
PUB = open(sys.argv[4]).read().split()[1] if len(sys.argv) > 4 else None
USER = 'tctest'
PASSWORD = 'tandem123'
CODE = '246810'
_lock = threading.Lock()
_count = [0]
NOW = int(time.time())
KEY = paramiko.ECDSAKey.generate(bits=256)


def log(text):
    with _lock:
        with open(LOG, 'a', encoding='utf-8') as f:
            f.write('%.3f %s\n' % (time.time(), text))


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


P = ('Password: ', False)
V = ('Verification code: ', False)
ROUNDS = {
    'pw': [([P], '', '')],
    'otp': [([P], '', ''), ([V], 'Second step', 'Open your authenticator application.')],
    'codefirst': [([V], '', ''), ([P], '', '')],
    'both': [([P, ('Code: ', True)], '', '')],
    'lost': [([P], '', ''), ([V], '', '')],
    'oath': [([("One-time password (OATH) for `tctest': ", False)], '', '')],
    'key': [([V], '', '')],
    'pwotp': [([V], '', '')],
    'long': [([('\x1b[31mCode\u202e & %s%n: ' + 'x' * 9000, False)], 'N' * 5000 + '\r\nTandem Commander', 'line\n' * 3000)],
}


def right(prompt):
    return PASSWORD if prompt.startswith('Password') else CODE


class Server(paramiko.ServerInterface):
    def __init__(self, n):
        self.n = n
        self.partial = False
        self.round = 0
        self.ok = True

    def get_allowed_auths(self, username):
        if MODE == 'plain':
            return 'password'
        if MODE in ('key', 'keypw') and not self.partial:
            return 'publickey'
        if MODE == 'keypw':
            return 'password'
        if MODE == 'pwotp' and not self.partial:
            return 'password'
        return 'keyboard-interactive'

    def check_auth_none(self, username):
        return paramiko.AUTH_FAILED

    def check_auth_publickey(self, username, key):
        good = MODE in ('key', 'keypw') and key.get_base64() == PUB
        log('publickey on %d %s' % (self.n, 'ok' if good else 'wrong'))
        if not good:
            return paramiko.AUTH_FAILED
        self.partial = True
        return paramiko.AUTH_PARTIALLY_SUCCESSFUL

    def check_auth_password(self, username, password):
        usable = MODE == 'plain' or MODE == 'pwotp' or (MODE == 'keypw' and self.partial)
        ok = usable and (username, password) == (USER, PASSWORD)
        log('password on %d "%s" %s' % (self.n, password, 'ok' if ok else 'wrong'))
        if not ok:
            return paramiko.AUTH_FAILED
        if MODE == 'pwotp':
            self.partial = True
            return paramiko.AUTH_PARTIALLY_SUCCESSFUL
        return paramiko.AUTH_SUCCESSFUL

    def _query(self):
        prompts, name, instr = ROUNDS[MODE][self.round]
        q = paramiko.InteractiveQuery(name, instr)
        for text, echo in prompts:
            q.add_prompt(text, echo)
        if MODE == 'lost' and self.round == 1:  # the login time limit of a server
            threading.Timer(3, self.transport.close).start()
        return q

    def check_auth_interactive(self, username, submethods):
        if MODE not in ROUNDS or (MODE in ('key', 'pwotp') and not self.partial):
            return paramiko.AUTH_FAILED
        self.round = 0
        self.ok = True
        log('kbdint start on %d' % self.n)
        return self._query()

    def check_auth_interactive_response(self, responses):
        prompts = ROUNDS[MODE][self.round][0]
        for i, (text, echo) in enumerate(prompts):
            got = responses[i] if i < len(responses) else '<none>'
            if isinstance(got, bytes):
                got = got.decode('utf-8', 'replace')
            good = got == right(text)
            self.ok = self.ok and good
            log('answer on %d to [%s] "%s" %s' % (self.n, text[:20].strip().encode('ascii', 'replace').decode(), got, 'ok' if good else 'wrong'))
        self.round += 1
        if self.round < len(ROUNDS[MODE]):
            return self._query()
        return paramiko.AUTH_SUCCESSFUL if self.ok else paramiko.AUTH_FAILED

    def check_channel_request(self, kind, chanid):
        return paramiko.OPEN_SUCCEEDED if kind == 'session' else paramiko.OPEN_FAILED_ADMINISTRATIVELY_PROHIBITED


_transports = []


def serve(conn, n):
    try:
        t = paramiko.Transport(conn)
        t.auth_timeout = 120
        t.add_server_key(KEY)
        t.set_subsystem_handler('sftp', paramiko.SFTPServer, Iface)
        srv = Server(n)
        srv.transport = t
        t.start_server(server=srv)
        _transports.append(t)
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
    log('start %d mode %s key %s' % (PORT, MODE, base64.b64encode(hashlib.sha256(KEY.asbytes()).digest()).decode()))
    while True:
        c, _ = s.accept()
        with _lock:
            _count[0] += 1
            n = _count[0]
        log('connect %d' % n)
        threading.Thread(target=serve, args=(c, n), daemon=True).start()
