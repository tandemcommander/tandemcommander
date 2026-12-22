"""Feature 527: the small FTP server of feature 385 with a slow data connection, so that the progress
windows of the FTP client stay open long enough to be read.

    python ftpslow527.py ROOT PORT LOG BYTES_PER_SECOND
"""
import importlib.util
import os
import sys
import time

RATE = int(sys.argv.pop(4))
path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "385-ftp-path-name-rule", "probe", "ftpmini385.py")
spec = importlib.util.spec_from_file_location("ftpmini385", path)
mini = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mini)


class Slow:
    def __init__(self, conn):
        self.conn = conn

    def sendall(self, data):
        step = max(1, RATE // 4)
        for i in range(0, len(data), step):
            self.conn.sendall(data[i:i + step])
            time.sleep(0.25)

    def __getattr__(self, name):
        return getattr(self.conn, name)


class Session(mini.Session):
    def data_conn(self):
        conn = super().data_conn()
        return Slow(conn) if conn is not None else None


with mini.Server(("127.0.0.1", mini.PORT), Session) as srv:
    srv.serve_forever()
