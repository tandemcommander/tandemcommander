r"""Feature 527: starts a COPIED portable program tree with the probe plug-in (svcprobe.cpp) and keeps
the bytes of every service it called. No window is driven: the plug-in runs by itself and closes the
program. Portable copies have a private configuration, the shared registry key is not touched.

Usage (tools\run_on_hidden_desktop.ps1):
  python svc_probe.py run --tree <tree> --plugin <svcold.spl|svcnew.spl> --lang <x.slg> --out <file>
  python svc_probe.py compare <before> <after>
        lines of the two files are compared; the module list is compared by its set of names
        (exit code = number of differing lines)
"""
import argparse
import os
import shutil
import subprocess
import sys
import time

KEY = r"HKEY_CURRENT_USER\Software\Tandem Commander\Settings"


def finished(path):
    try:
        return open(path, "rb").read().endswith(b"END\n")
    except OSError:  # not there yet, or still open in the program
        return False


def run(a):
    tree = os.path.abspath(a.tree)
    exe = os.path.join(tree, "tandemcommander.exe")
    if not tree.lower().startswith(os.environ["TEMP"].lower()):
        sys.exit("refused: the tree must be a copy below %TEMP%")
    for name in ("svcold", "svcnew"):
        shutil.rmtree(os.path.join(tree, "plugins", name), ignore_errors=True)
    plug = os.path.splitext(os.path.basename(a.plugin))[0]
    os.makedirs(os.path.join(tree, "plugins", plug))
    shutil.copy(a.plugin, os.path.join(tree, "plugins", plug, plug + ".spl"))
    ver = os.path.join(tree, "plugins", "plugins.ver")
    lines = [x for x in open(ver).read().split("\n") if x and "svcold" not in x and "svcnew" not in x]
    number = lines[0].strip()
    lines.append(f"{number}:{plug}\\{plug}.spl")
    open(ver, "w").write("\n".join(lines) + "\n")
    shutil.rmtree(os.path.join(tree, "settings"), ignore_errors=True)
    os.makedirs(os.path.join(tree, "settings"))
    reg = ("\ufeffWindows Registry Editor Version 5.00\r\n\r\n[%s]\r\n\r\n[%s\\Configuration]\r\n\"Language\"=\"%s\"\r\n\r\n"
           "[%s\\Version]\r\n\"Configuration\"=dword:0000006a\r\n\r\n" % (KEY, KEY, a.lang, KEY))
    open(os.path.join(tree, "settings", "tandemcommander.reg"), "wb").write(reg.encode("utf-16-le"))
    if os.path.exists(a.out):
        os.remove(a.out)
    env = dict(os.environ, TC527_OUT=os.path.abspath(a.out), TC527_PICK=os.path.join(os.environ["TEMP"], "tc527", "pick.txt"))
    p = subprocess.Popen([exe], env=env, cwd=tree)
    end = time.time() + a.timeout
    done = False
    while time.time() < end and p.poll() is None:
        time.sleep(0.25)
        if not done:
            done = finished(a.out)
            if done:
                end = min(end, time.time() + 20)
    if p.poll() is None:
        print("the program did not end by itself (killed), END line:", done)
        p.kill()  # started by this probe
        p.wait()
    else:
        print("the program ended, exit code", p.returncode)
        done = finished(a.out)
    text = open(a.out, encoding="utf-8").read() if os.path.exists(a.out) else ""
    print("PASS" if done else "FAIL", os.path.basename(a.out), text.count("\n"), "lines")
    return 0 if done else 1


def compare(a):
    def load(path):
        rows, modules = [], set()
        for line in open(path, encoding="utf-8").read().split("\n"):
            if line.startswith("EnumInstalledModules|"):
                modules.add(line.split("|", 2)[2])
            elif line and not line.startswith(tuple(a.ignore)):
                rows.append(line)
        return rows, modules

    r1, m1 = load(a.before)
    r2, m2 = load(a.after)
    bad = 0
    if a.common:  # the new plug-in writes more services: only the services of the first file
        names = {x.split("|")[0] for x in r1}
        r2 = [x for x in r2 if x.split("|")[0] in names]
    if len(r1) != len(r2):
        print("line counts differ:", len(r1), len(r2))
        bad += 1
    for x, y in zip(r1, r2):
        if x != y:
            bad += 1
            if bad <= 20:
                print("-", x, "\n+", y)
    if m1 != m2:
        print("modules differ:", sorted(m1 ^ m2))
        bad += 1
    print("PASS" if not bad else "FAIL", len(r1), "lines compared,", len(m1), "module texts,", bad, "different")
    return bad


ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
sub = ap.add_subparsers(dest="cmd", required=True)
r = sub.add_parser("run")
r.add_argument("--tree", required=True)
r.add_argument("--plugin", required=True)
r.add_argument("--lang", default="english.slg")
r.add_argument("--out", required=True)
r.add_argument("--timeout", type=int, default=60)
c = sub.add_parser("compare")
c.add_argument("before")
c.add_argument("after")
c.add_argument("--common", action="store_true")
c.add_argument("--ignore", nargs="*", default=["\0"])
args = ap.parse_args()
sys.exit(run(args) if args.cmd == "run" else compare(args))
