# a local HTTP server that always answers 401 (Basic) - Git asks for credentials
import http.server, sys, threading

class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        sys.stderr.write("GET %s auth=%s\n" % (self.path, self.headers.get("Authorization")))
        self.send_response(401)
        self.send_header("WWW-Authenticate", 'Basic realm="r8"')
        self.send_header("Content-Length", "0")
        self.end_headers()
    def log_message(self, *a):
        pass

port = int(sys.argv[1])
srv = http.server.ThreadingHTTPServer(("127.0.0.1", port), H)
t = threading.Timer(float(sys.argv[2]) if len(sys.argv) > 2 else 120.0, srv.shutdown)
t.start()
srv.serve_forever()
