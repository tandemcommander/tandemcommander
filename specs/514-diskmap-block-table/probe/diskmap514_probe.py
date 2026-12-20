r"""Feature 514 probe: the Disk Map window - the same map as before, a message when the memory runs out.

Usage (hidden desktop - tools\run_on_hidden_desktop.ps1):
  python diskmap514_probe.py --exe <Debug portable tree>\tandemcommander.exe --label after
  python diskmap514_probe.py --exe <...> --label before --plugin <folder of the diskmap plug-in before the fix>

Uses a copy of the PORTABLE edition (feature 428): its configuration is a private hive, the user's
registry key and a running installed copy are not touched. Ends only its own processes.

Rows
  map     the map of a fixed fixture in two window sizes -> <out>\<label>_map*.bmp (compare.py of the two labels)
  layout  a memory limit (job object) is put on the process, the window is enlarged: the map or its
          copy for the screen cannot be allocated -> the message (its text pixels counted); mouse, keys,
          the mouse's "forward" button, the menu over it; without the limit the next resize shows the map
  screen  the picture buffer is already large, only the copy for the screen fails -> the message, also
          after a repaint; without the limit the next paint shows the map
  scan    30 000 files with long names are scanned (Ctrl+R) under a limit -> the message; without it Ctrl+R shows a map
  cancel  Esc during a scan -> the old text "File search cancelled..."; the same keys over it
  exit    the program closes normally with the message shown, no crash report
"""

import argparse
import ctypes
import os
import shutil
import subprocess
import sys
import time
from ctypes import wintypes

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "428-portable-build", "probe"))
import notrace_probe as P  # noqa: E402

u32, g32 = P.u32, ctypes.WinDLL("gdi32")
k32 = ctypes.WinDLL("kernel32", use_last_error=True)
psapi = ctypes.WinDLL("psapi")
ROOT = os.path.join(os.environ["TEMP"], "tc514")
DM, VIEW = "Zar.DM.MainWin.WC", "Zar.DM.DMView.WC"
CDB = r"C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe"
REPORTS = os.path.join(os.environ["LOCALAPPDATA"], "Tandem Commander")
for f, a, r in (("GetWindowDC", [wintypes.HWND], wintypes.HDC), ("PrintWindow", [wintypes.HWND, wintypes.HDC, wintypes.UINT], wintypes.BOOL),
                ("GetClientRect", [wintypes.HWND, ctypes.POINTER(wintypes.RECT)], wintypes.BOOL), ("GetMenu", [wintypes.HWND], wintypes.HMENU),
                ("GetMenuState", [wintypes.HMENU, wintypes.UINT, wintypes.UINT], wintypes.UINT), ("ReleaseDC", [wintypes.HWND, wintypes.HDC], ctypes.c_int),
                ("SetWindowPos", [wintypes.HWND, wintypes.HWND] + [ctypes.c_int] * 4 + [wintypes.UINT], wintypes.BOOL)):
    getattr(u32, f).argtypes, getattr(u32, f).restype = a, r
g32.CreateCompatibleDC.argtypes, g32.CreateCompatibleDC.restype = [wintypes.HDC], wintypes.HDC
g32.SelectObject.argtypes, g32.SelectObject.restype = [wintypes.HDC, wintypes.HGDIOBJ], wintypes.HGDIOBJ
g32.DeleteObject.argtypes, g32.DeleteDC.argtypes = [wintypes.HGDIOBJ], [wintypes.HDC]
g32.CreateDIBSection.argtypes = [wintypes.HDC, ctypes.c_void_p, wintypes.UINT, ctypes.POINTER(ctypes.c_void_p), wintypes.HANDLE, wintypes.DWORD]
g32.CreateDIBSection.restype = wintypes.HBITMAP
k32.CreateJobObjectW.restype = wintypes.HANDLE
k32.AssignProcessToJobObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
k32.SetInformationJobObject.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD]
psapi.GetProcessMemoryInfo.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.DWORD]


class BIH(ctypes.Structure):
    _fields_ = [("size", wintypes.DWORD), ("w", wintypes.LONG), ("h", wintypes.LONG), ("planes", wintypes.WORD), ("bits", wintypes.WORD),
                ("comp", wintypes.DWORD), ("img", wintypes.DWORD), ("x", wintypes.LONG), ("y", wintypes.LONG), ("used", wintypes.DWORD), ("imp", wintypes.DWORD)]


class LIMIT(ctypes.Structure):  # JOBOBJECT_EXTENDED_LIMIT_INFORMATION
    _fields_ = [("t1", ctypes.c_int64), ("t2", ctypes.c_int64), ("flags", wintypes.DWORD), ("minws", ctypes.c_size_t), ("maxws", ctypes.c_size_t),
                ("active", wintypes.DWORD), ("aff", ctypes.c_size_t), ("prio", wintypes.DWORD), ("sched", wintypes.DWORD), ("io", ctypes.c_uint64 * 6),
                ("proc", ctypes.c_size_t), ("job", ctypes.c_size_t), ("peakp", ctypes.c_size_t), ("peakj", ctypes.c_size_t)]


class PMC(ctypes.Structure):
    _fields_ = [("cb", wintypes.DWORD), ("pf", wintypes.DWORD)] + [(n, ctypes.c_size_t) for n in "pws ws pp p pnp np commit peak".split()]


def commit(p):
    m = PMC()
    m.cb = ctypes.sizeof(m)
    psapi.GetProcessMemoryInfo(int(p._handle), ctypes.byref(m), m.cb)
    return m.commit


def limit(p, job, headroom):  # bytes over what the process has now; None = no limit
    li = LIMIT()
    if headroom is not None:
        li.flags, li.proc = 0x100, commit(p) + headroom  # JOB_OBJECT_LIMIT_PROCESS_MEMORY
    if not k32.SetInformationJobObject(job, 9, ctypes.byref(li), ctypes.sizeof(li)):
        raise OSError("SetInformationJobObject %d" % ctypes.get_last_error())


def grab(h, path):
    """The window's client area through PrintWindow (never the screen); returns (w, h, bytes BGRX)."""
    r = wintypes.RECT()
    u32.GetClientRect(h, ctypes.byref(r))
    w, ht = r.right, r.bottom
    dc = u32.GetWindowDC(h)
    mem = g32.CreateCompatibleDC(dc)
    bi = BIH(ctypes.sizeof(BIH), w, -ht, 1, 32, 0, 0, 0, 0, 0, 0)
    bits = ctypes.c_void_p()
    bmp = g32.CreateDIBSection(mem, ctypes.byref(bi), 0, ctypes.byref(bits), None, 0)
    old = g32.SelectObject(mem, bmp)
    u32.PrintWindow(h, mem, 1)
    g32.GdiFlush()
    data = ctypes.string_at(bits, w * ht * 4)
    g32.SelectObject(mem, old)
    g32.DeleteObject(bmp)
    g32.DeleteDC(mem)
    u32.ReleaseDC(h, dc)
    with open(path, "wb") as f:
        f.write(b"BM" + (54 + len(data)).to_bytes(4, "little") + b"\0" * 4 + (54).to_bytes(4, "little") + bytes(bi) + data)
    return w, ht, data


def black_share(shot):
    w, h, d = shot
    n = w * h
    px = memoryview(d).cast("I")
    return sum(1 for i in range(0, n, 7) if px[i] & 0xFFFFFF == 0) / (n / 7.0)


def text_shown(shot):
    """Light pixels of the message (or of "File search cancelled...") in the band below the middle."""
    w, h, d = shot
    px = memoryview(d).cast("I")
    return sum(1 for y in range(h // 2, min(h, h // 2 + 60)) for x in range(max(0, w // 2 - 200), min(w, w // 2 + 200))
               if px[y * w + x] & 0xFFFFFF and (px[y * w + x] & 0xFF) > 0xC0)


def hotkey(target):  # Ctrl+Shift+D through the target thread's key-state table, no real key (211, 143)
    pid = wintypes.DWORD()
    tid, me = u32.GetWindowThreadProcessId(target, ctypes.byref(pid)), k32.GetCurrentThreadId()
    u32.AttachThreadInput(me, tid, True)
    saved, keys = (ctypes.c_ubyte * 256)(), (ctypes.c_ubyte * 256)()
    u32.GetKeyboardState(saved)
    for k in (0x10, 0xA0, 0x11, 0xA2):
        keys[k] = 0x80
    u32.SetKeyboardState(keys)
    u32.PostMessageW(target, 0x100, 0x44, 1)
    P.send(target, 0, 0, 0, 3000)
    time.sleep(0.3)
    u32.SetKeyboardState(saved)
    u32.AttachThreadInput(me, tid, False)


def find(p, c):
    return next((h for h in P.tops(p.pid) if P.cls(h) == c), None)


def wait(cond, seconds, step=0.05):
    t0 = time.time()
    while time.time() - t0 < seconds:
        r = cond()
        if r:
            return r
        time.sleep(step)
    return None


def scanning(dm):
    P.send(dm, 0x116, u32.GetMenu(dm) or 0, 0)  # WM_INITMENU updates File > Abort (113)
    return u32.GetMenuState(u32.GetMenu(dm), 113, 0) & 3 == 0


def resize(dm, w, h):
    u32.SetWindowPos(dm, None, 0, 0, w, h, 0x16)  # no move, no Z order, no activation
    P.send(dm, 0, 0, 0)
    time.sleep(0.4)


def poke(p, dm, view):
    """Everything a user can do over the window without a map."""
    r = wintypes.RECT()
    u32.GetClientRect(view, ctypes.byref(r))
    xy = (r.bottom // 2 << 16) | (r.right // 2)
    for m in (0x200, 0x201, 0x202, 0x203, 0x204, 0x205):  # move, left down / up / double, right down / up
        P.send(view, m, 0, xy, 5000)
    for k in (0x25, 0x26, 0x27, 0x28):  # arrows
        P.send(dm, 0x100, k, 1, 5000)
    P.send(dm, 0x7B, dm, -1, 5000)  # the keyboard's context menu
    P.send(dm, 0x116, u32.GetMenu(dm) or 0, 0, 5000)
    for c in (2, 7, 1):  # the mouse's forward, home, back
        P.send(dm, 0x319, dm, c << 16, 5000)
    time.sleep(0.5)
    return P.alive(p) and bool(u32.IsWindow(dm))


def open_map(p):
    lst = [h for h in P.kids(P.main_win(p.pid)) if P.cls(h) == P.LIST_CLASS][0]
    hotkey(lst)
    dm = wait(lambda: find(p, DM), 15)
    if dm is None:
        raise RuntimeError("no Disk Map window; windows: " + " ;; ".join(P.describe(h) for h in P.tops(p.pid)))
    return dm, next(h for h in P.kids(dm) if P.cls(h) == VIEW)


def fixture():
    d = os.path.join(ROOT, "fix")
    if not os.path.isdir(d):
        for i in range(400):
            s = os.path.join(d, "d%d" % (i % 7), "s%d" % (i % 3)) if i % 5 else d
            os.makedirs(s, exist_ok=True)
            with open(os.path.join(s, "f%d.%s" % (i, ("txt", "cpp", "zip", "jpg", "7z")[i % 5])), "wb") as f:
                f.write(b"x" * (1 + (i * 7919) % 90000))
    return d


def big_fixture(label):
    """(folder to open - empty, the 30 000 files with long names to move into it)."""
    d = os.path.join(ROOT, "big_" + label)
    store, view = os.path.join(d, "store"), os.path.join(d, "open")
    if os.path.isdir(os.path.join(view, "data")):
        os.rename(os.path.join(view, "data"), store)
    os.makedirs(view, exist_ok=True)
    if not os.path.isfile(os.path.join(d, "done")):
        for i in range(30):
            s = os.path.join(store, "d%d" % i)
            os.makedirs(s, exist_ok=True)
            for j in range(1000):
                with open("\\\\?\\" + os.path.join(s, "%04d" % j + "n" * 120 + ".txt"), "wb") as f:
                    f.write(b"x" * (1 + j % 50))
        open(os.path.join(d, "done"), "w").close()
    return view, store


def stop(p):
    u32.PostMessageW(P.main_win(p.pid) or 0, P.WM_CLOSE, 0, 0)
    texts = []
    wait(lambda: texts.extend(P.serve(p, 1)) or not P.alive(p), 30)
    if P.alive(p):
        p.kill()
        return "killed", texts
    return p.returncode, texts


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--label", required=True)
    ap.add_argument("--plugin")
    ap.add_argument("--only", choices=("map", "scan"))
    ap.add_argument("--headroom", type=int, default=3072, help="KB the scan may still take")
    ap.add_argument("--cdb", help="log file: cdb is attached during the scan and writes the stack of every exception")
    a = ap.parse_args()
    if "_portable" not in os.path.basename(os.path.dirname(os.path.abspath(a.exe))):
        sys.exit("REFUSED: needs the portable edition")
    tc, outd = os.path.join(ROOT, a.label, "TC"), os.path.join(ROOT, "shots")
    shutil.rmtree(os.path.join(ROOT, a.label), ignore_errors=True)
    os.makedirs(outd, exist_ok=True)
    shutil.copytree(os.path.dirname(os.path.abspath(a.exe)), tc,
                    ignore=shutil.ignore_patterns("Intermediate", "saltests", "*.pdb", "*.ilk", "*.lib", "*.exp", "settings"))
    if a.plugin:
        shutil.rmtree(os.path.join(tc, "plugins", "diskmap"))
        shutil.copytree(a.plugin, os.path.join(tc, "plugins", "diskmap"), ignore=shutil.ignore_patterns("Intermediate", "*.pdb"))
    exe, ok = os.path.join(tc, "tandemcommander.exe"), True
    reports = set(os.listdir(REPORTS)) if os.path.isdir(REPORTS) else set()

    def shot(view, name):
        s = grab(view, os.path.join(outd, "%s_%s.bmp" % (a.label, name)))
        return s, black_share(s)

    def start(folder):
        p = P.start(exe, folder)
        p = p[0] if isinstance(p, tuple) else p
        P.serve(p, 5)
        job = k32.CreateJobObjectW(None, None)
        if not k32.AssignProcessToJobObject(job, int(p._handle)):
            raise OSError("AssignProcessToJobObject %d" % ctypes.get_last_error())
        return p, job

    # ---- map, layout, exit
    if a.only != "scan":
        ok &= part_map(start, shot)
    if a.only != "map":
        ok &= part_scan(start, shot, a)
    new = sorted(set(os.listdir(REPORTS)) - reports) if os.path.isdir(REPORTS) else []
    own = os.path.join(tc, "settings", "BugReports")  # the portable copy's own folder
    new += os.listdir(own) if os.path.isdir(own) else []
    ok &= P.row("reports", not new, "new crash reports: %s" % new)
    return 0 if ok else 1


def closed_ok(code, texts):  # a Debug build tells about a leak in a box "Heap Message" at its end
    return code == 0 and not P.fatal_in(texts) and not any("memory leaks" in t for t in texts)


def part_map(start, shot):
    ok = True
    p, job = start(fixture())
    dm, view = open_map(p)
    wait(lambda: not scanning(dm), 20)
    time.sleep(0.5)
    for n, (w, h) in enumerate(((700, 520), (900, 640))):
        resize(dm, w, h)
        s, b = shot(view, "map%d" % n)
        ok &= P.row("map%d" % n, b < 0.5, "%dx%d, black %.2f" % (s[0], s[1], b))
    resize(dm, 500, 400)
    limit(p, job, 3 << 20)
    resize(dm, 1800, 1000)
    s, b = shot(view, "layout_nomem")  # still under the limit: the next paint without it shows the map
    limit(p, job, None)
    ok &= P.row("layout", b > 0.9 and text_shown(s) > 50, "enlarged under a limit: %dx%d, black %.3f, %d pixels of text" % (s[0], s[1], b, text_shown(s)))
    alive = poke(p, dm, view)
    ok &= P.row("layout-keys", alive, "mouse, keys, forward / home / back, menu over the message: the program %s" % ("runs" if alive else "ENDED"))
    if alive:
        resize(dm, 700, 520)
        s, b = shot(view, "map_again")
        ok &= P.row("layout-again", b < 0.5, "the next resize without the limit: black %.2f" % b)
        # the picture buffer of 1800x1000 is kept: under the limit only the copy for the screen fails (review 1)
        resize(dm, 1800, 1000)
        resize(dm, 500, 400)
        limit(p, job, 3 << 20)
        resize(dm, 1800, 1000)
        s, b = shot(view, "screen_nomem")
        u32.InvalidateRect(view, None, False)
        s2, b2 = shot(view, "screen_nomem2")
        limit(p, job, None)
        # the repaint under the limit: GDI itself may then have no memory to draw the text (1 of 4 Release runs)
        ok &= P.row("screen", b > 0.9 and text_shown(s) > 50 and b2 > 0.9,
                    "laid out, no memory for the copy for the screen: black %.3f, %d pixels of text; repainted under the limit: black %.3f, %d"
                    % (b, text_shown(s), b2, text_shown(s2)))
        u32.InvalidateRect(view, None, False)
        s, b = shot(view, "screen_again")
        ok &= P.row("screen-again", b < 0.5, "the next paint without the limit: black %.2f" % b)
        resize(dm, 700, 520)
        resize(dm, 500, 400)
        limit(p, job, 3 << 20)
        resize(dm, 1800, 1000)
        limit(p, job, None)
        code, texts = stop(p)
        ok &= P.row("exit", closed_ok(code, texts), "closed with the message shown: exit code %s, boxes %s" % (code, texts))
    return ok


def part_scan(start, shot, a):
    ok = True
    folder, store = big_fixture(a.label)
    p, job = start(folder)
    if a.cdb:
        tree, ev = os.path.dirname(os.path.abspath(a.exe)), '.echo ==== event; .lastevent; kb 30; gn'
        with open(a.cdb + ".cmd", "w") as f:
            f.write("".join('sxe -c "%s" %s\n' % (ev, e) for e in ("av", "eh", "sov")) + "g\n")
        subprocess.Popen([CDB, "-p", str(p.pid), "-logo", a.cdb, "-y", tree + ";" + os.path.join(tree, "plugins", "diskmap"), "-cf", a.cdb + ".cmd"],
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL)
        time.sleep(8)
    dm, view = open_map(p)
    wait(lambda: not scanning(dm), 20)
    os.rename(store, os.path.join(folder, "data"))
    time.sleep(1)  # the panel's own refresh of the changed folder
    c0 = commit(p)
    limit(p, job, a.headroom << 10)
    u32.PostMessageW(dm, P.WM_COMMAND, 114, 0)  # Ctrl+R
    time.sleep(0.3)
    ended = wait(lambda: not P.alive(p) or not u32.IsWindow(dm) or not scanning(dm), 60)
    limit(p, job, None)
    c1 = commit(p)
    time.sleep(0.5)
    if not P.alive(p) or not u32.IsWindow(dm) or find(p, DM) is None:
        ok &= P.row("scan", False, "the program ended (exit code %s) or lost the map window during the scan; windows %s" % (p.poll(), [P.describe(h) for h in P.tops(p.pid)]))
        if P.alive(p):
            p.kill()
    else:
        resize(dm, 700, 520)
        s, b = shot(view, "scan_nomem")
        ok &= P.row("scan", bool(ended) and b > 0.9 and text_shown(s) > 50, "rescan of 30 000 files with %d KB left (commit %d -> %d KB): ended %s, black %.3f" % (a.headroom, c0 >> 10, c1 >> 10, bool(ended), b))
        ok &= P.row("scan-keys", poke(p, dm, view), "mouse, keys, menu over the message")
        u32.PostMessageW(dm, P.WM_COMMAND, 114, 0)  # Ctrl+R
        u32.PostMessageW(dm, 0x100, 0x1B, 1)  # Esc at once: the scan is cancelled, often before its thread runs
        wait(lambda: not scanning(dm), 10)
        time.sleep(0.3)
        s, b = shot(view, "cancelled")
        ok &= P.row("cancel", b > 0.9 and text_shown(s) > 50, "black %.3f, %d pixels of text" % (b, text_shown(s)))
        ok &= P.row("cancel-keys", poke(p, dm, view), "mouse, keys, menu over the old text")
        if P.alive(p):
            u32.PostMessageW(dm, P.WM_COMMAND, 114, 0)
            time.sleep(0.3)
            wait(lambda: not scanning(dm), 90)
            time.sleep(1)
            s, b = shot(view, "scan_again")
            ok &= P.row("scan-again", b < 0.5, "Ctrl+R without the limit: black %.2f" % b)
            code, texts = stop(p)
            ok &= P.row("exit2", closed_ok(code, texts), "exit code %s, boxes %s" % (code, texts))
    return ok


if __name__ == "__main__":
    sys.exit(main())
