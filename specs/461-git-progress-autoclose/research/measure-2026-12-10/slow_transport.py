# Feature 451 probe helper: a slow Git transport for the ext:: remote helper.
#
# Usage (as the remote URL of a fixture repository whose own configuration sets
# protocol.ext.allow=always):
#     ext::<python.exe> <this file> %S <bare repository>
# Git runs it with the service name (git-upload-pack / git-receive-pack) and talks the pack
# protocol over its stdin / stdout. This relay starts the real service, waits
# TC451_SLOW_DELAY_MS before answering (a slow connection), and passes the service's output on
# at TC451_SLOW_RATE bytes per second (a slow network), so the Git Client sees Git's real
# phases over tens of seconds. stderr of the service is passed through (the server's
# "remote:" progress). Pure ASCII, no network.
import os
import subprocess
import sys
import threading
import time


def main():
    if len(sys.argv) < 3 or sys.argv[1] in ("-h", "--help"):
        sys.stderr.write("usage: slow_transport.py <git-upload-pack|git-receive-pack> <bare repository>\n")
        return 0 if len(sys.argv) > 1 else 2
    service = sys.argv[1]
    repo = sys.argv[2]
    delay = int(os.environ.get("TC451_SLOW_DELAY_MS", "3000")) / 1000.0
    rate = int(os.environ.get("TC451_SLOW_RATE", "65536"))
    # a control file ("<delay ms> <bytes per second>"), read at each start: the probe changes the
    # speed per row while the program (and its environment) keeps running
    ctl = os.environ.get("TC451_SLOW_CTL", "")
    warn = False
    if ctl and os.path.isfile(ctl):
        try:
            with open(ctl, encoding="ascii") as f:
                parts = f.read().split()
            delay = int(parts[0]) / 1000.0
            rate = max(1024, int(parts[1]))
            warn = len(parts) > 2 and parts[2] == "warn"
        except (OSError, ValueError, IndexError):
            pass
    # (agentC) an optional warning + hint on stderr, as a server or a helper prints them
    if warn:
        sys.stderr.write("warning: fixture remote warning line (agentC)\nhint: fixture hint line (agentC)\n")
        sys.stderr.flush()
    name = service[4:] if service.startswith("git-") else service
    log = os.environ.get("TC451_SLOW_LOG", "")
    if log:
        try:
            with open(log, "a", encoding="ascii", errors="replace") as f:
                f.write("%.3f start %s %s delay %.1f rate %d\n" % (time.time(), service, repo, delay, rate))
        except OSError:
            pass
    time.sleep(delay)
    child = subprocess.Popen(["git", name, repo], stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0)
    src_in = sys.stdin.buffer
    dst_out = sys.stdout.buffer

    def pump_in():
        try:
            while True:
                data = src_in.read1(65536) if hasattr(src_in, "read1") else src_in.read(4096)
                if not data:
                    break
                child.stdin.write(data)
                child.stdin.flush()
        except (BrokenPipeError, OSError):
            pass
        try:
            child.stdin.close()
        except OSError:
            pass

    t = threading.Thread(target=pump_in, daemon=True)
    t.start()
    chunk = 4096
    try:
        while True:
            data = child.stdout.read(chunk)
            if not data:
                break
            dst_out.write(data)
            dst_out.flush()
            if len(data) >= 1024:
                time.sleep(len(data) / float(rate))
    except (BrokenPipeError, OSError):
        child.kill()
    code = child.wait()
    try:
        dst_out.flush()
    except OSError:
        pass
    return code


if __name__ == "__main__":
    # os._exit: the stdin pump may still block in a read; a normal exit would wait for it at the
    # interpreter's finalisation
    os._exit(main() or 0)
