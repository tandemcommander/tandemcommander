"""Feature 525: syntax-check single core sources with the recorded Debug options, without the
precompiled header and without touching the build tree (several runs may go on at once).
Usage: python specs/525-fixed-path-buffers/probe/compile_one.py worker.cpp common/salpath.cpp ..."""
import concurrent.futures, os, re, subprocess, sys, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "tools"))
import check_cp_calls as c
root = c.__file__.rsplit(os.sep, 2)[0]
tlog = c.find_tlog(os.path.join(root, "build"), "Debug", False)
opts = [o for o in c.strip_options(c.recorded_options(tlog)) if not re.match(r"/(Yu|Fp|Fd|Zi|ZI|MP|Gm|FS|JMC)", o)]
env_bat = c.find_vcvars(c.recorded_host(tlog))
cwd = os.path.join(root, "src", "vcxproj")
out = subprocess.run('cmd /s /c ""%s" >nul && set"' % env_bat, capture_output=True, text=True, errors="replace").stdout
env = dict(l.split("=", 1) for l in out.splitlines() if "=" in l)
def one(f):
    src = os.path.join(root, "src", f.replace("/", os.sep))
    rsp = tempfile.NamedTemporaryFile("w", suffix=".rsp", delete=False, encoding="utf-8")
    rsp.write(" ".join(opts) + ' /I.. /I..\\common "%s"\n' % src)
    rsp.close()
    r = subprocess.run('cl.exe @"%s"' % rsp.name, cwd=cwd, env=env, capture_output=True, text=True, errors="replace", shell=True)
    os.unlink(rsp.name)
    return f, r.returncode, r.stdout + r.stderr
bad = 0
with concurrent.futures.ThreadPoolExecutor(3) as ex:
    for f, code, text in ex.map(one, sys.argv[1:]):
        lines = [l for l in text.splitlines() if re.search(r"error|warning", l)]
        print("%s: %s" % (f, "OK" if code == 0 else "FAILED"))
        for l in lines[:40] if lines else (text.splitlines()[-5:] if code else []):
            print("   " + l.strip()[:260])
        bad += code != 0
sys.exit(1 if bad else 0)
