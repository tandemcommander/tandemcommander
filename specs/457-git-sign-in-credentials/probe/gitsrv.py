"""A local smart-HTTP Git server with Basic authentication (feature 457 probes).

Usage: python gitsrv.py <port> <project-root> <user> <password-file> [--delay <s>] [--log <file>]

Serves the repositories under <project-root> through `git http-backend` (CGI). A request
without the right credentials gets 401 with a Basic challenge; the password is read from
<password-file> (UTF-8, no line end) so it never appears on a command line. Every request is
logged (method, path, the user name sent, ok / denied) - never the password.
"""
import base64
import http.server
import os
import subprocess
import sys
import time

port = int(sys.argv[1])
root = sys.argv[2]
user = sys.argv[3]
with open(sys.argv[4], encoding="utf-8") as f:
    password = f.read()
delay = 0.0
log = None
args = sys.argv[5:]
while args:
    if args[0] == "--delay":
        delay = float(args[1])
        args = args[2:]
    elif args[0] == "--log":
        log = args[1]
        args = args[2:]
    else:
        args = args[1:]


def note(text):
    if log:
        with open(log, "a", encoding="utf-8") as f:
            f.write(text + "\n")


class H(http.server.BaseHTTPRequestHandler):
    def _auth(self):
        h = self.headers.get("Authorization", "")
        if not h.startswith("Basic "):
            return None, False
        try:
            u, _, p = base64.b64decode(h[6:]).decode("utf-8").partition(":")
        except Exception:
            return None, False
        return u, (u == user and p == password)

    def _deny(self, sent):
        if delay:
            time.sleep(delay)
        self.send_response(401)
        self.send_header("WWW-Authenticate", 'Basic realm="probe"')
        self.send_header("Content-Length", "0")
        self.end_headers()
        note("%s %s user=%s denied" % (self.command, self.path, sent))

    def _serve(self):
        sent, ok = self._auth()
        if not ok:
            self._deny(sent)
            return
        path, _, query = self.path.partition("?")
        length = int(self.headers.get("Content-Length", "0") or "0")
        body = self.rfile.read(length) if length else b""
        env = dict(os.environ)
        env.update({
            "GIT_PROJECT_ROOT": root,
            "GIT_HTTP_EXPORT_ALL": "1",
            "PATH_INFO": path,
            "QUERY_STRING": query,
            "REQUEST_METHOD": self.command,
            "CONTENT_TYPE": self.headers.get("Content-Type", ""),
            "CONTENT_LENGTH": str(len(body)),
            "REMOTE_USER": sent or "",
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
        note("%s %s user=%s ok %d" % (self.command, path, sent, status))

    def do_GET(self):
        self._serve()

    def do_POST(self):
        self._serve()

    def log_message(self, *a):
        pass


http.server.ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()
