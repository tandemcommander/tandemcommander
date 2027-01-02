#!/usr/bin/env python3
"""Feature 577: the server of feature 576 (server576.py) with one more fault:

    "swap_closed": {path: [pattern of a local file, text, when]}   when that file of the server is closed after it was read, the local file
                                                                   is replaced by another one with this text and the date of the old one,
                                                                   once: "now", or at the next "stat" of the path. The program closes its
                                                                   own file before it asks the server to close.
"""
import glob
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "576-sftp-slow-upload", "probe"))
import server576  # noqa: E402

s = server576.s
s.FAULTS.update(swap_closed={})
CLOSE = s.Handle.close


def close(self):
    if self.path in s.F["swap_closed"]:
        pattern, text, when = s.F["swap_closed"].pop(self.path)
        found = glob.glob(pattern)
        s.LOG.append("swapped %d" % len(found))
        for name in found[:1]:
            s.F["swap_here"][when + " " + self.path] = [name, text]
            if when == "now":
                server576.step(when, self.path)
    CLOSE(self)


s.Handle.close = close
if __name__ == "__main__":
    s.reset()
    KEY = s.paramiko.ECDSAKey.generate()
    s.listen(int(sys.argv[1]), lambda c: s.serve(c, KEY))
    s.listen(int(sys.argv[2]), s.control)
    while True:
        time.sleep(1)
