# R6: a local server that refuses every request with 401 (Basic); prints the Authorization headers it got
import http.server, sys, threading

class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        a = self.headers.get('Authorization')
        sys.stderr.write('AUTH %r %s\n' % (a, self.path))
        self.send_response(401)
        self.send_header('WWW-Authenticate', 'Basic realm="x"')
        self.send_header('Content-Length', '0')
        self.end_headers()
    do_POST = do_GET
    def log_message(self, *a):
        pass

port = int(sys.argv[1])
srv = http.server.HTTPServer(('127.0.0.1', port), H)
t = threading.Timer(float(sys.argv[2]) if len(sys.argv) > 2 else 120.0, srv.shutdown)
t.daemon = True
t.start()
srv.serve_forever()
