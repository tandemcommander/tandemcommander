"""An SFTP server for the GUI probe of feature 528: a plain file system whose paths may be thousands of characters long.
127.0.0.1 only, password login; one log line per request.

    python rootsftp528.py PORT ROOT LOG

ROOT is a local folder in the \\\\?\\ form, shown as "/" (Windows then allows paths of 32,767 characters).
"""
import os
import socket
import sys
import threading
import time

import paramiko
from paramiko import SFTPAttributes, SFTPHandle, SFTPServer, SFTPServerInterface
from paramiko.sftp import SFTP_OK, SFTP_NO_SUCH_FILE, SFTP_PERMISSION_DENIED, SFTP_FAILURE

PORT, ROOT, LOG = int(sys.argv[1]), sys.argv[2].rstrip('\\'), sys.argv[3]
_lock = threading.Lock()


def log(text):
    with _lock:
        with open(LOG, 'a', encoding='utf-8') as f:
            f.write(text + '\n')


def norm(path):
    parts = []
    for x in path.split('/'):
        if x == '..':
            if parts:
                parts.pop()
        elif x and x != '.':
            parts.append(x)
    return parts


def local(path):
    return '\\'.join([ROOT] + norm(path))


def err(e):
    if isinstance(e, (FileNotFoundError, NotADirectoryError)):
        return SFTP_NO_SUCH_FILE
    if isinstance(e, PermissionError):
        return SFTP_PERMISSION_DENIED
    return SFTP_FAILURE


class Handle(SFTPHandle):
    def stat(self):
        return SFTPAttributes.from_stat(os.fstat((self.writefile or self.readfile).fileno()))

    def chattr(self, attr):
        return SFTP_OK


class Iface(SFTPServerInterface):
    def run(self, kind, path, what):
        try:
            r = what()
            log('%s %d ok %s' % (kind, len(path), path))
            return SFTP_OK if r is None else r
        except OSError as e:
            log('%s %d %s %s' % (kind, len(path), type(e).__name__, path))
            return err(e)

    def canonicalize(self, path):
        return '/' + '/'.join(norm(path))

    def stat(self, path):
        return self.run('stat', path, lambda: SFTPAttributes.from_stat(os.stat(local(path))))

    lstat = stat

    def list_folder(self, path):
        def do():
            out = []
            for n in os.listdir(local(path)):
                a = SFTPAttributes.from_stat(os.stat(local(path) + '\\' + n))
                a.filename = n
                out.append(a)
            return out
        return self.run('opendir', path, do)

    def open(self, path, flags, attr):
        def do():
            fd = os.open(local(path), flags | os.O_BINARY, 0o644)
            write = flags & (os.O_WRONLY | os.O_RDWR)
            f = os.fdopen(fd, ('r+b' if flags & os.O_RDWR else 'wb') if write else 'rb')
            h = Handle(flags)
            h.readfile = None if write and not flags & os.O_RDWR else f
            h.writefile = f if write else None
            return h
        return self.run('open', path, do)

    def remove(self, path):
        return self.run('remove', path, lambda: os.remove(local(path)))

    def rename(self, old, new):
        return self.run('rename', new, lambda: os.rename(local(old), local(new)))

    def posix_rename(self, old, new):
        return self.run('posix-rename', new, lambda: os.replace(local(old), local(new)))

    def mkdir(self, path, attr):
        return self.run('mkdir', path, lambda: os.mkdir(local(path)))

    def rmdir(self, path):
        return self.run('rmdir', path, lambda: os.rmdir(local(path)))

    def chattr(self, path, attr):
        return SFTP_OK


class Server(paramiko.ServerInterface):
    def check_auth_password(self, username, password):
        return paramiko.AUTH_SUCCESSFUL if (username, password) == ('tctest', 'tandem123') else paramiko.AUTH_FAILED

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


if __name__ == '__main__':
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.bind(('127.0.0.1', PORT))
    s.listen(8)
    while True:
        c, _ = s.accept()
        threading.Thread(target=serve, args=(c,), daemon=True).start()
