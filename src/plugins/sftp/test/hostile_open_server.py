"""A hostile SFTP server for the CVE-2026-66032 regression (feature 476) and its runner.

The server speaks raw SFTP version 3 over a paramiko SSH transport on 127.0.0.1 (password
login tctest / tandem123, any host key). It answers INIT with VERSION and an OPEN / OPENDIR the
way SCENARIO says:

    okbad     - STATUS FX_OK and, in the same send, the 9-byte header of an SFTP packet whose
                length is 1 (invalid): the wait for a HANDLE that follows the FX_OK fails with
                LIBSSH2_ERROR_ALLOC "Invalid SFTP packet size" - an error other than EAGAIN /
                BUFFER_TOO_SMALL, the CVE's condition. The deterministic reproduction: libssh2
                1.11.1 freed the STATUS reply a second time here (measured, feature 476).
    okdrop    - STATUS FX_OK, then at once the end of the connection - the advisory's example
                and the item's wording. A clean failure is required; it does not reproduce the
                second free on loopback (measured at the unpatched tree): the client drains the
                transport until it fails while reading the STATUS, and a wait that answers EAGAIN
                after the FX_OK re-enters sftp_open() on a path that frees nothing twice.
    okhandle  - STATUS FX_OK, then the real HANDLE (the server quirk sftp_open() tolerates: the
                open must still succeed after the fix)
    nofile    - STATUS FX_NO_SUCH_FILE (a plain refusal: a clean failure)

CLOSE is answered with STATUS FX_OK; any other request with STATUS FX_OP_UNSUPPORTED.

    python hostile_open_server.py CLIENT_EXE

runs every row (operation x scenario) against CLIENT_EXE (hostile_open.exe, built by
run_hostile_open.cmd), each with its own server on a free port and a 60 s watchdog, prints one
line per row and a TOTAL line; exit 0 when every row passed.
"""
import socket
import struct
import subprocess
import sys
import threading
import time

import paramiko

USER = 'tctest'
PASSWORD = 'tandem123'

FXP_INIT, FXP_VERSION, FXP_OPEN, FXP_CLOSE, FXP_OPENDIR = 1, 2, 3, 4, 11
FXP_STATUS, FXP_HANDLE = 101, 102
FX_OK, FX_NO_SUCH_FILE, FX_OP_UNSUPPORTED = 0, 2, 8

HOST_KEY = paramiko.RSAKey.generate(2048)

# (operation, scenario, expected result of the client)
ROWS = [
    ('opendir', 'okbad', 'fail'),
    ('open', 'okbad', 'fail'),
    ('opendir', 'okdrop', 'fail'),
    ('open', 'okdrop', 'fail'),
    ('opendir', 'okhandle', 'ok'),
    ('open', 'okhandle', 'ok'),
    ('opendir', 'nofile', 'fail'),
    ('open', 'nofile', 'fail'),
]


def u32(v):
    return struct.pack('>I', v)


def sstr(b):
    return u32(len(b)) + b


def packet(ptype, payload):
    body = bytes([ptype]) + payload
    return u32(len(body)) + body


def status(req_id, code):
    return packet(FXP_STATUS, u32(req_id) + u32(code) + sstr(b'status %d' % code) + sstr(b'en'))


class Server(paramiko.ServerInterface):
    def __init__(self, scenario, transport_box, log):
        self.scenario = scenario
        self.transport_box = transport_box
        self.log = log

    def get_allowed_auths(self, username):
        return 'password'

    def check_auth_password(self, username, password):
        if username == USER and password == PASSWORD:
            return paramiko.AUTH_SUCCESSFUL
        return paramiko.AUTH_FAILED

    def check_channel_request(self, kind, chanid):
        if kind == 'session':
            return paramiko.OPEN_SUCCEEDED
        return paramiko.OPEN_FAILED_ADMINISTRATIVELY_PROHIBITED

    def check_channel_subsystem_request(self, channel, name):
        if name != 'sftp':
            return False
        threading.Thread(target=self.sftp_loop, args=(channel,), daemon=True).start()
        return True

    def recv_exact(self, chan, n):
        data = b''
        while len(data) < n:
            chunk = chan.recv(n - len(data))
            if not chunk:
                raise EOFError
            data += chunk
        return data

    def sftp_loop(self, chan):
        try:
            while True:
                (length,) = struct.unpack('>I', self.recv_exact(chan, 4))
                body = self.recv_exact(chan, length)
                ptype = body[0]
                if ptype == FXP_INIT:
                    self.log('INIT')
                    chan.sendall(packet(FXP_VERSION, u32(3)))
                    continue
                (req_id,) = struct.unpack('>I', body[1:5])
                if ptype in (FXP_OPEN, FXP_OPENDIR):
                    self.log('%s id %d -> %s' % ('OPEN' if ptype == FXP_OPEN else 'OPENDIR', req_id,
                                                  self.scenario))
                    if self.scenario == 'nofile':
                        chan.sendall(status(req_id, FX_NO_SUCH_FILE))
                    elif self.scenario == 'okhandle':
                        chan.sendall(status(req_id, FX_OK) + packet(FXP_HANDLE, u32(req_id) + sstr(b'H1')))
                    elif self.scenario == 'okbad':
                        chan.sendall(status(req_id, FX_OK) + u32(1) + b'\x00' * 5)
                    else:  # okdrop
                        # STATUS and the end back to back: a pause between them lets the
                        # client's wait answer EAGAIN first (measured with 0.5 s and 5 s). A FIN
                        # rather than shutdown of both sides + close, whose reset made Windows
                        # drop the unread STATUS (measured).
                        chan.sendall(status(req_id, FX_OK))
                        try:
                            self.transport_box[0].sock.shutdown(socket.SHUT_WR)
                        except OSError:
                            pass
                        self.log('connection ended (FIN)')
                        return
                elif ptype == FXP_CLOSE:
                    self.log('CLOSE id %d' % req_id)
                    chan.sendall(status(req_id, FX_OK))
                else:
                    self.log('request %d id %d unsupported' % (ptype, req_id))
                    chan.sendall(status(req_id, FX_OP_UNSUPPORTED))
        except (EOFError, OSError, paramiko.SSHException):
            return


def run_row(client, op, scenario, expect):
    lines = []

    def log(text):
        lines.append('  server: ' + text)

    lsock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    lsock.bind(('127.0.0.1', 0))
    lsock.listen(1)
    port = lsock.getsockname()[1]
    box = [None]

    def serve():
        try:
            conn, _ = lsock.accept()
        except OSError:
            return
        t = paramiko.Transport(conn)
        box[0] = t
        t.add_server_key(HOST_KEY)
        try:
            t.start_server(server=Server(scenario, box, log))
        except (paramiko.SSHException, EOFError, OSError) as e:
            log('transport failed: %s' % e)
            return
        while t.is_active():
            time.sleep(0.1)

    th = threading.Thread(target=serve, daemon=True)
    th.start()
    try:
        proc = subprocess.run([client, str(port), op, expect], capture_output=True, text=True, timeout=60)
        out, rc = proc.stdout + proc.stderr, proc.returncode
    except subprocess.TimeoutExpired as e:
        out, rc = (e.stdout or b'').decode('ascii', 'replace') if isinstance(e.stdout, bytes) else (e.stdout or ''), 'timeout'
    finally:
        lsock.close()
        if box[0] is not None:
            box[0].close()
    ok = rc == 0
    print('%s %-8s %-9s expect=%s (client exit %s)' % ('PASS' if ok else 'FAIL', op, scenario, expect, rc))
    if scenario == 'okdrop':
        print('  note: a clean failure only - on loopback this row fails before the FX_OK branch '
              '(see the docstring); okbad is the reproduction')
    for line in out.splitlines():
        print('  client: ' + line)
    for line in lines:
        print(line)
    return ok


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    client = sys.argv[1]
    passed = sum(1 for row in ROWS if run_row(client, *row))
    print('TOTAL: %d / %d passed' % (passed, len(ROWS)))
    return 0 if passed == len(ROWS) else 1


if __name__ == '__main__':
    sys.exit(main())
