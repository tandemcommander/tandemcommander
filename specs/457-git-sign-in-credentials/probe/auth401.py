"""A local HTTP server that refuses every request with 401 (a Git remote that wants a password)."""
import http.server
import sys
import time


class H(http.server.BaseHTTPRequestHandler):
    def _deny(self):
        time.sleep(3)  # a slow server: the progress window shows during the run (after 1.5 s)
        self.send_response(401)
        self.send_header("WWW-Authenticate", 'Basic realm="probe"')
        self.send_header("Content-Length", "0")
        self.end_headers()

    def do_GET(self):
        self._deny()

    def do_POST(self):
        self._deny()

    def log_message(self, *a):
        pass


port = int(sys.argv[1])
http.server.ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()
