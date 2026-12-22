"""Feature 525: stack frames of the built core's functions, read from the .obj files (dumpbin /disasm).
Usage: python frames.py <obj folder> [min bytes, default 32768]"""
import concurrent.futures, glob, os, re, subprocess, sys
vs = glob.glob(r"C:\Program Files\Microsoft Visual Studio\2022\*\VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe")[-1]
def one(o):
    t = subprocess.run([vs, "/disasm:nobytes", o], capture_output=True).stdout.decode("ascii", "replace")
    out, fn, eax = [], "", 0
    for ln in t.splitlines():
        if ln and not ln[0].isspace() and ln.endswith(":"):
            fn = ln[:-1]
            continue
        m = re.search(r"mov\s+eax,([0-9A-F]+)h", ln)
        if m:
            eax = int(m.group(1), 16)
        elif "__chkstk" in ln:
            out.append((eax, os.path.basename(o), fn))
    return out
objs = glob.glob(os.path.join(sys.argv[1], "*.obj"))
lim = int(sys.argv[2]) if len(sys.argv) > 2 else 32768
with concurrent.futures.ThreadPoolExecutor(12) as ex:
    rows = sorted((r for rs in ex.map(one, objs) for r in rs if r[0] >= lim), reverse=True)
for s, o, f in rows:
    print("%8d  %-18s %s" % (s, o, f[:110]))
print("objects: %d, functions with a frame of %d bytes or more: %d" % (len(objs), lim, len(rows)))
