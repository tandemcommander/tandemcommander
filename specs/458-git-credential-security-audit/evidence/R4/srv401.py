# a 127.0.0.1 HTTP server that answers every request with 401 Basic and logs the request line and
# the Authorization / X-Evil headers to srv.log (next to this script); arg 1 = port
import http.server, sys, os
LOG = os.path.join(os.path.dirname(os.path.abspath(__file__)), "srv.log")
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        with open(LOG, "a", encoding="utf-8") as f:
            f.write("%s %s auth=%s xevil=%s\n" % (self.command, self.path, self.headers.get("Authorization"), self.headers.get("X-Evil")))
        self.send_response(401)
        self.send_header("WWW-Authenticate", 'Basic realm="r4"')
        self.send_header("Content-Length", "0")
        self.end_headers()
    do_POST = do_GET
    def log_message(self, *a):
        pass
http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[1])), H).serve_forever()
