"""Feature 510 probe helper: a Git LFS custom standalone transfer agent that downloads (and uploads)
objects from / to a local folder slowly, so the Git Client's progress window can be read while
Git LFS prints its meter.

Configured in the fixture repository (never in a real one):
    lfs.standalonetransferagent = slow
    lfs.customtransfer.slow.path = <python.exe>
    lfs.customtransfer.slow.args = -u <this file> <objects folder> <delay ms per object>
    lfs.customtransfer.slow.concurrent = false

Protocol: https://github.com/git-lfs/git-lfs/blob/main/docs/custom-transfers.md (JSON lines on
stdin / stdout). Pure ASCII. Local only - no network.
"""
import json
import os
import shutil
import sys
import tempfile
import time


def send(obj):
    sys.stdout.write(json.dumps(obj) + "\n")
    sys.stdout.flush()


def obj_path(root, oid):
    return os.path.join(root, oid[0:2], oid[2:4], oid)


def main():
    root = sys.argv[1]
    delay = int(sys.argv[2]) / 1000.0 if len(sys.argv) > 2 else 1.5
    steps = 10
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        ev = json.loads(line)
        kind = ev.get("event")
        if kind == "init":
            send({})
        elif kind == "terminate":
            break
        elif kind == "download":
            oid, size = ev["oid"], int(ev.get("size", 0))
            src = obj_path(root, oid)
            if not os.path.isfile(src):
                send({"event": "complete", "oid": oid, "error": {"code": 2, "message": "no such object " + oid}})
                continue
            done = 0
            for i in range(steps):
                time.sleep(delay / steps)
                part = size * (i + 1) // steps - done
                done += part
                send({"event": "progress", "oid": oid, "bytesSoFar": done, "bytesSinceLast": part})
            fd, tmp = tempfile.mkstemp(prefix="tc510_")
            os.close(fd)
            shutil.copyfile(src, tmp)
            send({"event": "complete", "oid": oid, "path": tmp})
        elif kind == "upload":
            oid, path = ev["oid"], ev["path"]
            dst = obj_path(root, oid)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            time.sleep(delay)
            shutil.copyfile(path, dst)
            send({"event": "complete", "oid": oid})
    return 0


if __name__ == "__main__":
    sys.exit(main())
