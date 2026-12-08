"""R3 audit server. Usage: python -I srv.py <port> <mode> [<target>] [--log <file>]

mode 401     : every request -> 401 Basic
mode redir   : every request -> 302 to <target> + same path (http.followRedirects=initial)
mode 401then403: no Authorization -> 401, any Authorization -> 403
mode redir401: a request without Authorization -> 401; with any Authorization -> 302 to <target>
Logs method, Host header, path, Authorization user (never the password, only its length).
"""
import base64
import http.server
import sys

port = int(sys.argv[1])
mode = sys.argv[2]
target = sys.argv[3] if len(sys.argv) > 3 and not sys.argv[3].startswith("--") else ""
log = None
if "--log" in sys.argv:
    log = sys.argv[sys.argv.index("--log") + 1]


def note(t):
    if log:
        with open(log, "a", encoding="utf-8") as f:
            f.write(t + "\n")


class H(http.server.BaseHTTPRequestHandler):
    def _go(self):
        a = self.headers.get("Authorization", "")
        who = "-"
        if a.startswith("Basic "):
            try:
                u, _, p = base64.b64decode(a[6:]).decode("utf-8").partition(":")
                who = "%s(pwlen=%d,pw=%s)" % (u, len(p), p)
            except Exception:
                who = "?"
        note("%d %s host=%s %s auth=%s" % (port, self.command, self.headers.get("Host"), self.path, who))
        if mode == "401then403" and a:
            self.send_response(403)
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if mode == "redir" or (mode == "redir401" and a):
            self.send_response(302)
            self.send_header("Location", target + self.path)
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        self.send_response(401)
        self.send_header("WWW-Authenticate", 'Basic realm="r3"')
        self.send_header("Content-Length", "0")
        self.end_headers()

    def do_GET(self):
        self._go()

    def do_POST(self):
        self._go()

    def log_message(self, *a):
        pass


http.server.ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()
