"""Feature 458 GUI probe: one local HTTP server for the rows of probe458.ps1 (127.0.0.1 / 127.0.0.2 only).

Usage: python -I srv458.py <port> <mode> --log <file> [--bind <addr>] [--root <dir>] [--user <name>]
                          [--pwfile <file>] [--target <url>] [--delay <s>]

modes
  git        smart HTTP through `git http-backend` for the bare repositories under --root; Basic
             authentication: --user and the password read from --pwfile (UTF-8, no line end) - never
             on a command line; a request without the right credentials gets 401
  gitopen    the same without authentication (--delay <s> before each answer: a slow clone)
  401        every request -> 401 Basic
  401then403 no Authorization -> 401; any Authorization -> 403 (a stored password the server refuses)
  redir      every request -> 302 to --target + the same path

Every request is logged as one line:
  <port> <METHOD> <path> user=<name|-> auth=<none|ok|bad|given> pwlen=<n> -> <status>
The password itself is never logged (only its length, and whether it matched in mode git).
"""
import base64
import http.server
import os
import subprocess
import sys
import time

args = sys.argv[1:]
port = int(args[0])
mode = args[1]
opt = {"--log": None, "--bind": "127.0.0.1", "--root": None, "--user": None, "--pwfile": None,
       "--target": "", "--delay": "0"}
i = 2
while i < len(args):
    if args[i] in opt and i + 1 < len(args):
        opt[args[i]] = args[i + 1]
        i += 2
    else:
        i += 1
password = None
if opt["--pwfile"]:
    with open(opt["--pwfile"], encoding="utf-8") as f:
        password = f.read()
delay = float(opt["--delay"])


def note(text):
    if opt["--log"]:
        with open(opt["--log"], "a", encoding="utf-8") as f:
            f.write(text + "\n")


class H(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"

    def _who(self):
        a = self.headers.get("Authorization", "")
        if not a.startswith("Basic "):
            return "-", "none", 0
        try:
            u, _, p = base64.b64decode(a[6:]).decode("utf-8").partition(":")
        except Exception:
            return "?", "bad", 0
        if mode == "git":
            return u, ("ok" if (u == opt["--user"] and p == password) else "bad"), len(p)
        return u, "given", len(p)

    def _plain(self, status, headers=()):
        self.send_response(status)
        for k, v in headers:
            self.send_header(k, v)
        self.send_header("Content-Length", "0")
        self.end_headers()

    def _backend(self, user):
        path, _, query = self.path.partition("?")
        length = int(self.headers.get("Content-Length", "0") or "0")
        body = self.rfile.read(length) if length else b""
        env = dict(os.environ)
        env.update({
            "GIT_PROJECT_ROOT": opt["--root"],
            "GIT_HTTP_EXPORT_ALL": "1",
            "PATH_INFO": path,
            "QUERY_STRING": query,
            "REQUEST_METHOD": self.command,
            "CONTENT_TYPE": self.headers.get("Content-Type", ""),
            "CONTENT_LENGTH": str(len(body)),
            "REMOTE_USER": user if user != "-" else "",
            "REMOTE_ADDR": "127.0.0.1",
        })
        if self.headers.get("Git-Protocol"):
            env["GIT_PROTOCOL"] = self.headers.get("Git-Protocol")
        out = subprocess.run(["git", "http-backend"], input=body, env=env, capture_output=True).stdout
        head, _, rest = out.partition(b"\r\n\r\n")
        if not rest and b"\n\n" in out:
            head, _, rest = out.partition(b"\n\n")
        status = 200
        headers = []
        for line in head.decode("latin-1").splitlines():
            k, _, v = line.partition(":")
            if k.lower() == "status":
                status = int(v.strip().split()[0])
            elif k:
                headers.append((k, v.strip()))
        self.send_response(status)
        for k, v in headers:
            self.send_header(k, v)
        self.send_header("Content-Length", str(len(rest)))
        self.end_headers()
        self.wfile.write(rest)
        return status

    def _go(self):
        user, auth, pwlen = self._who()
        if delay:
            time.sleep(delay)
        status = 0
        if mode == "git":
            if auth != "ok":
                self._plain(401, [("WWW-Authenticate", 'Basic realm="probe458"')])
                status = 401
            else:
                status = self._backend(user)
        elif mode == "gitopen":
            status = self._backend(user)
        elif mode == "401then403" and auth != "none":
            self._plain(403)
            status = 403
        elif mode == "redir":
            self._plain(302, [("Location", opt["--target"] + self.path)])
            status = 302
        else:
            self._plain(401, [("WWW-Authenticate", 'Basic realm="probe458"')])
            status = 401
        note("%d %s %s user=%s auth=%s pwlen=%d -> %d" % (port, self.command, self.path.partition("?")[0], user, auth, pwlen, status))

    def do_GET(self):
        self._go()

    def do_POST(self):
        self._go()

    def log_message(self, *a):
        pass


http.server.ThreadingHTTPServer((opt["--bind"], port), H).serve_forever()
