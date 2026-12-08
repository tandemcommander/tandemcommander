# R5 audit: a local SSH server (127.0.0.1 only) that records every authentication attempt
# (method, user, password / keyboard-interactive responses) and refuses all of them.
# usage: python -I sshsrv.py <port> <logfile> <hostkeyfile>
import socket, sys, threading, os, time
import paramiko

port = int(sys.argv[1])
logf = sys.argv[2]
keyf = sys.argv[3]
if not os.path.exists(keyf):
    k = paramiko.RSAKey.generate(2048)
    k.write_private_key_file(keyf)
hostkey = paramiko.RSAKey(filename=keyf)
lock = threading.Lock()


def log(s):
    with lock:
        with open(logf, "a", encoding="utf-8") as f:
            f.write("%.3f %s\n" % (time.time(), s))


class Srv(paramiko.ServerInterface):
    def __init__(self, conn_id):
        self.cid = conn_id

    def get_allowed_auths(self, username):
        return "password,keyboard-interactive,publickey"

    def check_auth_none(self, username):
        log("c%d none user=%r" % (self.cid, username))
        return paramiko.AUTH_FAILED

    def check_auth_password(self, username, password):
        log("c%d PASSWORD user=%r password=%r" % (self.cid, username, password))
        return paramiko.AUTH_FAILED

    def check_auth_publickey(self, username, key):
        log("c%d publickey user=%r type=%s" % (self.cid, username, key.get_name()))
        return paramiko.AUTH_FAILED

    def check_auth_interactive(self, username, submethods):
        log("c%d kbd-int start user=%r" % (self.cid, username))
        q = paramiko.server.InteractiveQuery("", "", ("Password: ", False))
        return q

    def check_auth_interactive_response(self, responses):
        log("c%d KBD-INT responses=%r" % (self.cid, list(responses)))
        return paramiko.AUTH_FAILED


def handle(c, cid):
    t = paramiko.Transport(c)
    t.add_server_key(hostkey)
    try:
        t.start_server(server=Srv(cid))
        ch = t.accept(30)
        log("c%d channel=%r" % (cid, ch))
    except Exception as e:
        log("c%d end %r" % (cid, e))
    finally:
        try:
            t.close()
        except Exception:
            pass
        log("c%d closed" % cid)


s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.bind(("127.0.0.1", port))
s.listen(20)
log("listening %d" % port)
n = 0
s.settimeout(1.0)
deadline = time.time() + 1500
while time.time() < deadline:
    try:
        c, a = s.accept()
    except socket.timeout:
        continue
    n += 1
    log("c%d connect %r" % (n, a))
    threading.Thread(target=handle, args=(c, n), daemon=True).start()
