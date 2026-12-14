"""An SFTP server for the GUI probe of feature 477: a hostile server whose listing holds names with
backslashes and '..' components (legal on a POSIX server: only '/' is reserved there). 127.0.0.1
only, password login; every request logged (one line each).

    python dotsftp.py PORT LOG [USER PASSWORD]

The file system is virtual (nothing on the server side is ever written):
  /ctl     ok.txt                         -> 'CTL-CONTENT'    (an ordinary file: the control)
  /esc     x\\..\\..\\tc477\\escaped.txt          -> 'ESCAPED-BY-SERVER'
  /victim  v\\..\\..\\tc477\\victim.txt           -> 'OVERWRITTEN-BY-SERVER'
  /deep    a\\b\\..\\..\\..\\tc477\\deep.txt      -> 'DEEP-BY-SERVER'
(A name that starts with '.' is a hidden file to the plug-in, and the panel hides it by default:
the names start with a letter, as a hostile server would choose.)
A name is a single SFTP name: the server never treats a backslash as a separator, and a path is
looked up exactly as the client sends it ('/esc/x\\..\\..\\tc477\\escaped.txt').
The disk cache of Tandem Commander lives in %TEMP%\\SALnnnn.tmp\\, so '..\\tc477\\x' is
%TEMP%\\tc477\\x - the probe's own fixture folder.
"""
import socket
import stat as st
import sys
import threading
import time

import paramiko
from paramiko import SFTPAttributes, SFTPHandle, SFTPServer, SFTPServerInterface
from paramiko.sftp import SFTP_OK, SFTP_NO_SUCH_FILE, SFTP_PERMISSION_DENIED

PORT = int(sys.argv[1])
LOG = sys.argv[2]
USER = sys.argv[3] if len(sys.argv) > 3 else 'tctest'
PASSWORD = sys.argv[4] if len(sys.argv) > 4 else 'tandem123'
_lock = threading.Lock()

DIRS = ['/', '/ctl', '/esc', '/victim', '/deep']
FILES = {
    '/ctl/ok.txt': b'CTL-CONTENT',
    '/esc/x\\..\\..\\tc477\\escaped.txt': b'ESCAPED-BY-SERVER',
    '/victim/v\\..\\..\\tc477\\victim.txt': b'OVERWRITTEN-BY-SERVER',
    '/deep/a\\b\\..\\..\\..\\tc477\\deep.txt': b'DEEP-BY-SERVER',
}
NOW = int(time.time())


def log(text):
    with _lock:
        with open(LOG, 'a', encoding='utf-8') as f:
            f.write('%.3f %s\n' % (time.time(), text))


def norm(path):
    # only '/' separates; a trailing '/' is dropped; '.' and '..' made of '/'-separated parts
    # are resolved (the client's own navigation), a backslash is an ordinary character
    parts = []
    for x in path.split('/'):
        if x == '' or x == '.':
            continue
        if x == '..':
            if parts:
                parts.pop()
            continue
        parts.append(x)
    return '/' + '/'.join(parts)


def attrs(path):
    a = SFTPAttributes()
    if path in DIRS:
        a.st_mode = st.S_IFDIR | 0o755
        a.st_size = 0
    else:
        a.st_mode = st.S_IFREG | 0o644
        a.st_size = len(FILES[path])
    a.st_uid = a.st_gid = 1000
    a.st_atime = a.st_mtime = NOW
    return a


class Handle(SFTPHandle):
    def __init__(self, path, data):
        super().__init__(0)
        self.path = path
        self.data = data

    def read(self, offset, length):
        return self.data[offset:offset + length]

    def stat(self):
        return attrs(self.path)

    def close(self):
        log('close %s' % self.path)
        return SFTP_OK


class Iface(SFTPServerInterface):
    def canonicalize(self, path):
        r = norm(path)
        log('realpath %s -> %s' % (path, r))
        return r

    def _stat(self, path, kind):
        p = norm(path)
        if p in DIRS or p in FILES:
            log('%s %s ok' % (kind, path))
            return attrs(p)
        log('%s %s no such file' % (kind, path))
        return SFTP_NO_SUCH_FILE

    def stat(self, path):
        return self._stat(path, 'stat')

    def lstat(self, path):
        return self._stat(path, 'lstat')

    def list_folder(self, path):
        p = norm(path)
        if p not in DIRS:
            return SFTP_NO_SUCH_FILE
        out = []
        for d in DIRS:
            if d != '/' and d.rsplit('/', 1)[0] == ('' if p == '/' else p):
                a = attrs(d)
                a.filename = d.rsplit('/', 1)[1]
                out.append(a)
        for f in FILES:
            if f.rsplit('/', 1)[0] == ('' if p == '/' else p):
                a = attrs(f)
                a.filename = f.rsplit('/', 1)[1]
                out.append(a)
        log('opendir %s ok (%d)' % (path, len(out)))
        return out

    def open(self, path, flags, attr):
        p = norm(path)
        log('open %s flags=0x%x' % (path, flags))
        if flags & 3:  # O_WRONLY / O_RDWR: nothing is ever written
            return SFTP_PERMISSION_DENIED
        if p not in FILES:
            return SFTP_NO_SUCH_FILE
        return Handle(p, FILES[p])

    def remove(self, path):
        return SFTP_PERMISSION_DENIED

    def rename(self, old, new):
        return SFTP_PERMISSION_DENIED

    def mkdir(self, path, attr):
        return SFTP_PERMISSION_DENIED

    def rmdir(self, path):
        return SFTP_PERMISSION_DENIED

    def chattr(self, path, attr):
        return SFTP_PERMISSION_DENIED


class Server(paramiko.ServerInterface):
    def check_auth_password(self, username, password):
        return paramiko.AUTH_SUCCESSFUL if (username, password) == (USER, PASSWORD) else paramiko.AUTH_FAILED

    def get_allowed_auths(self, username):
        return 'password'

    def check_channel_request(self, kind, chanid):
        return paramiko.OPEN_SUCCEEDED if kind == 'session' else paramiko.OPEN_FAILED_ADMINISTRATIVELY_PROHIBITED


HOSTKEY = paramiko.ECDSAKey.generate(bits=256)


def serve(conn):
    try:
        t = paramiko.Transport(conn)
        t.add_server_key(HOSTKEY)
        t.set_subsystem_handler('sftp', paramiko.SFTPServer, Iface)
        t.start_server(server=Server())
        while t.is_active():
            time.sleep(0.5)
    except Exception as e:
        log('session error %r' % e)
    log('disconnected')


if __name__ == '__main__':
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(('127.0.0.1', PORT))
    s.listen(8)
    log('start %d' % PORT)
    while True:
        c, _ = s.accept()
        log('connect')
        threading.Thread(target=serve, args=(c,), daemon=True).start()
