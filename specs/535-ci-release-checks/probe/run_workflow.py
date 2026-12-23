"""Feature 535: run the 'run:' steps of one leg of .github/workflows/pr-msbuild.yml on this machine,
as the GitHub runner starts them (pwsh, $ErrorActionPreference = 'stop'), in the repository copy it
is given - a fresh clone, never the working tree. Needs PyYAML.

    python run_workflow.py <clone> debug|release [first step to run]

Prints one line per step and exits 1 at the first failing step ('if: always()' steps and 'uses:' are
only listed)."""
import ctypes
import os
import subprocess
import sys
import tempfile
import time

import yaml

root, leg = os.path.abspath(sys.argv[1]), sys.argv[2]
start = sys.argv[3] if len(sys.argv) > 3 else None
job = yaml.safe_load(open(os.path.join(root, ".github/workflows/pr-msbuild.yml"), encoding="utf-8"))["jobs"]["build"]
matrix = next(m for m in job["strategy"]["matrix"]["include"] if m["id"] == leg)


def expand(text):
    for k, v in matrix.items():
        text = text.replace("${{ matrix.%s }}" % k, v)
    assert "${{" not in text, text
    return text


tmp = tempfile.mkdtemp(prefix="tc535_long_name_")
buf = ctypes.create_unicode_buffer(260)  # a runner's TEMP is an 8.3 path (C:\\Users\\RUNNER~1\\...)
ctypes.windll.kernel32.GetShortPathNameW(tmp, buf, 260)
tmp = buf.value or tmp
print("TEMP %s" % tmp)
base = {k: v for k, v in os.environ.items() if k not in ("OPENSAL_BUILD_DIR", "PSModulePath")}
base.update(job["env"], TEMP=tmp, TMP=tmp)
for step in job["steps"]:
    name = expand(step["name"])
    if start and not name.startswith(start):
        continue
    start = None
    if "run" not in step:
        print("listed  %s (%s)" % (name, step["uses"].split("@")[0]))
        continue
    if "if" in step and step["if"] != "matrix.id == '%s'" % leg:
        print("skipped %s" % name)
        continue
    script = os.path.join(tmp, "step.ps1")
    with open(script, "w", encoding="utf-8") as f:
        f.write("$ErrorActionPreference = 'stop'\n" + expand(step["run"]) +
                "\nif ((Test-Path -LiteralPath variable:\\LASTEXITCODE)) { exit $LASTEXITCODE }\n")
    env = dict(base, **{k: expand(v) for k, v in step.get("env", {}).items()})
    t = time.time()
    r = subprocess.run(["pwsh", "-NoProfile", "-command", ". '%s'" % script], cwd=root, env=env,
                       stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    out = r.stdout.decode("utf-8", "replace").strip().splitlines()
    print("%s %s: exit %d in %d s" % ("ok     " if r.returncode == 0 else "FAILED ", name, r.returncode, time.time() - t))
    for line in (out[-4:] if r.returncode == 0 else out[-14:]):
        print("        | " + line[:200])
    if r.returncode:
        sys.exit(1)
