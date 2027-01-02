#!/usr/bin/env python3
"""Feature 575: an SFTP server that misbehaves when it is told to. Files are kept in memory only.

    python -P server575.py <port> <control port>       (both on 127.0.0.1; needs paramiko; user and password: anything)

The control port takes one JSON object a line and answers with one line ("<E9>" in a path is that byte, which is no UTF-8):
    {"do": "reset"}                                   no files, no faults, an empty log
    {"do": "put", "path": "/a/b", "text": "x" | "size": n, "seed": n, "time": n, "mode": n}   the folders above are made
    {"do": "dir" | "link", "path": "/a/c", "to": "b"}
    {"do": "fault", ...}                               sets faults (see FAULTS)
    {"do": "tree"}                                     {path: {kind, size, sha, time, to}}
    {"do": "log"}                                      the requests since the last "log": ["open /a/b", ...]
    {"do": "sha", "size": n, "seed": n}                the check sum "put" with these numbers would have
    {"do": "save", "file": name, "size": n, "seed": n, "first": n}     the same content (its first bytes) as a file of this computer
"""
import hashlib
import json
import posixpath
import random
import socket
import stat
import sys
import threading
import time
import unicodedata

import paramiko
from paramiko import sftp
from paramiko.message import Message

FAULTS = {
    "no_posix": False,    # posix-rename is not announced and not known
    "deny_posix": False,  # ... is known and always refused
    "fold": False,        # a name in other letters, or in the other form of its accents, is the same name
    "deny_list": {},      # {folder: n} its first n listings are refused
    "deny_open": [],      # a path that begins so is not opened for reading
    "deny_time": False,   # dates are refused
    "extra": {},          # {folder: [names]} listed too, as files
    "early": {},          # {path: n} the file ends after n bytes, its size says more
    "swap": {},           # {folder: [n, target]} after its n-th listing it is a link to target
    "on_open": {},        # {path: [local file, text]} written on this computer while the path is being opened, once
    "here_at": {},        # {"kind path": [local file, text]} written on this computer when that request comes, once
    "renew": {},          # {path: text} the file gets this content, and the date of now, when it is closed
    "cut": {},            # {path: [n, size]} at its n-th close the file is cut to that size
    "ask": "",            # no password is taken: this question is asked, the answer is "tandem123"
    "stall": "",          # requests of this kind wait as long as it is set
    "delay": {},          # {kind: milliseconds}
}
LOCK = threading.RLock()
# names that are no UTF-8 go through this library too
ADD, BYTES = Message.add_string, ("utf-8", "surrogateescape")
Message.add_string = lambda self, s: ADD(self, s.encode(*BYTES) if isinstance(s, str) else s)
Message.get_text = lambda self: self.get_string().decode(*BYTES)
paramiko.SFTPAttributes.asbytes = lambda self: str(self).encode(*BYTES)
T0 = 1000000000


class Node:
    def __init__(self, kind, data=b"", to="", mtime=T0, mode=None):
        self.kind, self.data, self.to, self.mtime = kind, bytearray(data), to, mtime
        self.mode = mode if mode is not None else {"f": 0o644, "d": 0o755, "l": 0o777}[kind]


TREE, F, LOG, LISTED = {}, {}, [], {}


def reset():
    TREE.clear()
    TREE["/"] = Node("d")
    F.clear()
    F.update(json.loads(json.dumps(FAULTS)))
    LOG.clear()
    LISTED.clear()


def content(size, seed):
    return random.Random(seed).randbytes(size)


def same(path):
    """the path as it is stored (with "fold" the letters of an existing name win)"""
    if F["fold"] and path not in TREE:
        for p in TREE:
            if unicodedata.normalize("NFC", p).lower() == unicodedata.normalize("NFC", path).lower():
                return p
    return path


def follow(path, last=True, depth=0):
    """the path with links followed, None = it leads nowhere"""
    path = posixpath.normpath("/" + path.lstrip("/"))
    at = "/"
    parts = [p for p in path.split("/") if p]
    for i, part in enumerate(parts):
        at = same(posixpath.join(at, part))
        node = TREE.get(at)
        if node is not None and node.kind == "l" and (last or i + 1 < len(parts)):
            if depth > 8:
                return None
            at = follow(posixpath.join(posixpath.dirname(at), node.to), True, depth + 1)
            if at is None:
                return None
    return at


def attrs(node, name=""):
    a = paramiko.SFTPAttributes()
    a.filename = name
    a.st_mode = {"f": stat.S_IFREG, "d": stat.S_IFDIR, "l": stat.S_IFLNK}[node.kind] | node.mode
    a.st_size = len(node.to if node.kind == "l" else node.data)
    a.st_uid = a.st_gid = 1000
    a.st_atime = a.st_mtime = node.mtime
    return a


class Handle(paramiko.SFTPHandle):
    def __init__(self, path, node, flags):
        super().__init__(flags)
        self.path, self.node = path, node

    def read(self, offset, length):
        step("read", self.path)
        with LOCK:
            end = min(len(self.node.data), F["early"].get(self.path, 1 << 60))
            return bytes(self.node.data[offset:min(offset + length, end)])

    def write(self, offset, data):
        step("write", self.path)
        with LOCK:
            d = self.node.data
            if len(d) < offset:
                d.extend(bytes(offset - len(d)))
            d[offset:offset + len(data)] = data
            self.node.mtime = int(time.time())
        return paramiko.SFTP_OK

    def stat(self):
        step("fstat", self.path)
        return attrs(self.node)

    def chattr(self, attr):
        return change(self.path, self.node, attr)

    def close(self):
        with LOCK:
            if self.path in F["renew"]:
                self.node.data[:] = F["renew"].pop(self.path).encode()
                self.node.mtime = int(time.time())
            if self.path in F["cut"]:
                F["cut"][self.path][0] -= 1
                if F["cut"][self.path][0] == 0:
                    del self.node.data[F["cut"][self.path][1]:]


def change(path, node, attr):
    step("setstat", path)
    with LOCK:
        if attr._flags & attr.FLAG_PERMISSIONS:
            node.mode = attr.st_mode & 0o7777
        if attr._flags & attr.FLAG_AMTIME:
            LOG.append("time %s %d" % (path, attr.st_mtime))
            if F["deny_time"]:
                return paramiko.SFTP_PERMISSION_DENIED
            node.mtime = attr.st_mtime
    return paramiko.SFTP_OK


def step(kind, path):
    if kind not in ("read", "write"):
        LOG.append(kind + " " + path)
        if kind + " " + path in F["here_at"]:
            name, text = F["here_at"].pop(kind + " " + path)
            with open(name, "w") as f:
                f.write(text)
    if F["delay"].get(kind):
        time.sleep(F["delay"][kind] / 1000)
    while F["stall"] == kind:
        time.sleep(0.02)


class Files(paramiko.SFTPServerInterface):
    def canonicalize(self, path):
        step("realpath", path)
        with LOCK:
            return follow(path) or posixpath.normpath("/" + path)

    def list_folder(self, path):
        step("list", path)
        with LOCK:
            at = follow(path)
            if at is None or at not in TREE:
                return paramiko.SFTP_NO_SUCH_FILE
            if TREE[at].kind != "d":
                return paramiko.SFTP_FAILURE
            out = [attrs(n, posixpath.basename(p)) for p, n in sorted(TREE.items()) if p != "/" and posixpath.dirname(p) == at]
            out += [attrs(Node("f", b"EVIL"), n) for n in F["extra"].get(at, [])]
            LISTED[at] = LISTED.get(at, 0) + 1
            if at in F["swap"] and LISTED[at] == F["swap"][at][0]:
                for p in [p for p in TREE if p == at or p.startswith(at + "/")]:
                    del TREE[p]
                TREE[at] = Node("l", to=F["swap"][at][1])
            return paramiko.SFTP_PERMISSION_DENIED if LISTED[at] <= F["deny_list"].get(at, 0) else out

    def _stat(self, kind, path, last):
        step(kind, path)
        with LOCK:
            at = follow(path, last)
            return attrs(TREE[at]) if at in TREE else paramiko.SFTP_NO_SUCH_FILE

    def stat(self, path):
        return self._stat("stat", path, True)

    def lstat(self, path):
        return self._stat("lstat", path, False)

    def open(self, path, flags, attr):
        import os
        writes = flags & (os.O_WRONLY | os.O_RDWR)
        step("create" if writes else "open", path)
        with LOCK:
            if path in F["on_open"] and not writes:
                name, text = F["on_open"].pop(path)
                with open(name, "w", encoding="ascii") as f:
                    f.write(text)
            if not writes and any(path.startswith(p) for p in F["deny_open"]):
                return paramiko.SFTP_PERMISSION_DENIED
            at = follow(path)
            if at is None or (at not in TREE and (not flags & os.O_CREAT or posixpath.dirname(at) not in TREE)):
                return paramiko.SFTP_NO_SUCH_FILE
            if at in TREE and (TREE[at].kind != "f" or (flags & os.O_EXCL and writes)):
                return paramiko.SFTP_FAILURE
            if at not in TREE:
                TREE[at] = Node("f", mode=attr.st_mode & 0o7777 if attr._flags & attr.FLAG_PERMISSIONS else 0o644)
            if flags & os.O_TRUNC:
                TREE[at].data = bytearray()
            return Handle(at, TREE[at], flags)

    def remove(self, path):
        step("remove", path)
        with LOCK:
            at = follow(path, False)
            if at not in TREE:
                return paramiko.SFTP_NO_SUCH_FILE
            if TREE[at].kind == "d":
                return paramiko.SFTP_FAILURE
            del TREE[at]
            return paramiko.SFTP_OK

    def _move(self, old, new, replace):
        with LOCK:
            a, b = follow(old, False), follow(new, False)
            if a not in TREE or b is None:
                return paramiko.SFTP_NO_SUCH_FILE
            if b in TREE and a != b and (not replace or TREE[b].kind == "d"):
                return paramiko.SFTP_FAILURE
            if F["fold"] and a == b:
                b = posixpath.normpath(new)
            for p in [p for p in TREE if p == a or p.startswith(a + "/")]:
                TREE[b + p[len(a):]] = TREE.pop(p)
            return paramiko.SFTP_OK

    def rename(self, old, new):
        step("rename", old + " -> " + new)
        return self._move(old, new, False)

    def posix_rename(self, old, new):
        step("posix-rename", old + " -> " + new)
        if F["no_posix"]:
            return paramiko.SFTP_OP_UNSUPPORTED
        return paramiko.SFTP_FAILURE if F["deny_posix"] else self._move(old, new, True)

    def mkdir(self, path, attr):
        step("mkdir", path)
        with LOCK:
            at = follow(path)
            if at is None or at in TREE or posixpath.dirname(at) not in TREE:
                return paramiko.SFTP_FAILURE
            TREE[at] = Node("d")
            return paramiko.SFTP_OK

    def rmdir(self, path):
        step("rmdir", path)
        with LOCK:
            at = follow(path, False)
            if at not in TREE or TREE[at].kind != "d" or any(posixpath.dirname(p) == at for p in TREE if p != "/"):
                return paramiko.SFTP_FAILURE
            del TREE[at]
            return paramiko.SFTP_OK

    def chattr(self, path, attr):
        with LOCK:
            at = follow(path)
        return change(path, TREE[at], attr) if at in TREE else paramiko.SFTP_NO_SUCH_FILE

    def readlink(self, path):
        step("readlink", path)
        with LOCK:
            at = follow(path, False)
            return TREE[at].to if at in TREE and TREE[at].kind == "l" else paramiko.SFTP_NO_SUCH_FILE


class Subsystem(paramiko.SFTPServer):
    def _send_server_version(self):
        self._read_packet()
        m = Message()
        m.add_int(3)
        if not F["no_posix"]:
            m.add_string("posix-rename@openssh.com")
            m.add_string("1")
        self._send_packet(sftp.CMD_VERSION, m)
        return 3


class Login(paramiko.ServerInterface):
    def check_auth_password(self, user, password):
        return paramiko.AUTH_SUCCESSFUL

    def get_allowed_auths(self, user):
        return "keyboard-interactive" if F["ask"] else "password"

    def check_auth_interactive(self, user, methods):
        return paramiko.InteractiveQuery("", "", (F["ask"], False))

    def check_auth_interactive_response(self, answers):
        return paramiko.AUTH_SUCCESSFUL if answers == ["tandem123"] else paramiko.AUTH_FAILED

    def check_channel_request(self, kind, chanid):
        return paramiko.OPEN_SUCCEEDED if kind == "session" else paramiko.OPEN_FAILED_ADMINISTRATIVELY_PROHIBITED


def serve(sock, key):
    t = paramiko.Transport(sock)
    t.add_server_key(key)
    t.set_subsystem_handler("sftp", Subsystem, Files)
    try:
        t.start_server(server=Login())
    except Exception as e:  # a client that goes away
        print("session:", e, flush=True)


def control(sock):
    f = sock.makefile("rw", encoding="utf-8", newline="\n")
    for line in f:
        r = json.loads(line)
        do, out = r.pop("do"), "ok"
        with LOCK:
            if do == "reset":
                reset()
            elif do in ("put", "dir", "link"):
                p = r["path"].replace("<E9>", "\udce9")
                up = posixpath.dirname(p)
                while up not in TREE:
                    TREE[up] = Node("d")
                    up = posixpath.dirname(up)
                data = r["text"].encode() if "text" in r else content(r.get("size", 0), r.get("seed", 0))
                TREE[p] = Node({"put": "f", "dir": "d", "link": "l"}[do], data if do == "put" else b"", r.get("to", ""), r.get("time", T0), r.get("mode"))
            elif do == "fault":
                F.update(r)
            elif do == "tree":
                out = {p: {"kind": n.kind, "size": len(n.data), "sha": hashlib.sha256(n.data).hexdigest()[:16], "time": n.mtime, "to": n.to} for p, n in TREE.items()}
            elif do == "log":
                out = list(LOG)
                LOG.clear()
            elif do == "sha":
                out = hashlib.sha256(content(r["size"], r["seed"])).hexdigest()[:16]
            elif do == "save":
                with open(r["file"], "wb") as x:
                    x.write(content(r["size"], r["seed"])[:r.get("first", r["size"])])
        f.write(json.dumps(out) + "\n")
        f.flush()


def listen(port, work):
    s = socket.create_server(("127.0.0.1", port))

    def loop():
        while True:
            c, _ = s.accept()
            threading.Thread(target=work, args=(c,), daemon=True).start()
    threading.Thread(target=loop, daemon=True).start()


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    reset()
    KEY = paramiko.ECDSAKey.generate()
    listen(int(sys.argv[1]), lambda c: serve(c, KEY))
    listen(int(sys.argv[2]), control)
    print("ready", flush=True)
    while True:
        time.sleep(1)
