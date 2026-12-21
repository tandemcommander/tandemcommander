# Measurement for backlog item moving-with-permissions-reads-them-by-a-code-page-call (feature 519).
# The core is built without UNICODE: each site of the item calls the code-page (A) function with the
# core's UTF-8 (WTF-8) path. This script calls the A function with the UTF-8 bytes, exactly as the
# core does, and the wide (W) function with the true name, on the same real files.
# Usage: python measure_api.py <fixture folder under %TEMP%, must not exist> [<other volume root, e.g. D:\>]
# The fixture holds junctions to the other volume's ROOT: the cleanup removes the links first and
# never deletes through one.
import ctypes, ctypes.wintypes as wt, os, shutil, struct, subprocess, sys

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
adv = ctypes.WinDLL("advapi32", use_last_error=True)
k32.CreateFileW.restype = wt.HANDLE
k32.CreateFileW.argtypes = [wt.LPCWSTR, wt.DWORD, wt.DWORD, ctypes.c_void_p, wt.DWORD, wt.DWORD, wt.HANDLE]
k32.DeviceIoControl.argtypes = [wt.HANDLE, wt.DWORD, ctypes.c_void_p, wt.DWORD, ctypes.c_void_p, wt.DWORD,
                                ctypes.POINTER(wt.DWORD), ctypes.c_void_p]
k32.CloseHandle.argtypes = [wt.HANDLE]
k32.GetVolumeNameForVolumeMountPointW.argtypes = [wt.LPCWSTR, wt.LPWSTR, wt.DWORD]
k32.GetVolumeNameForVolumeMountPointA.argtypes = [ctypes.c_char_p, ctypes.c_char_p, wt.DWORD]
k32.GetCompressedFileSizeW.argtypes = [wt.LPCWSTR, ctypes.POINTER(wt.DWORD)]
k32.GetCompressedFileSizeW.restype = wt.DWORD
k32.GetCompressedFileSizeA.argtypes = [ctypes.c_char_p, ctypes.POINTER(wt.DWORD)]
k32.GetCompressedFileSizeA.restype = wt.DWORD
k32.FindFirstFileW.argtypes = [wt.LPCWSTR, ctypes.c_void_p]
k32.FindFirstFileW.restype = wt.HANDLE
k32.FindFirstFileA.argtypes = [ctypes.c_char_p, ctypes.c_void_p]
k32.FindFirstFileA.restype = wt.HANDLE
k32.FindClose.argtypes = [wt.HANDLE]
k32.LocalFree.argtypes = [ctypes.c_void_p]
adv.GetNamedSecurityInfoW.argtypes = [wt.LPCWSTR, ctypes.c_int, wt.DWORD, ctypes.c_void_p, ctypes.c_void_p,
                                      ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
adv.GetNamedSecurityInfoA.argtypes = [ctypes.c_char_p, ctypes.c_int, wt.DWORD, ctypes.c_void_p, ctypes.c_void_p,
                                      ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
INVALID = wt.HANDLE(-1).value
SI = 0x4 | 0x2 | 0x1  # DACL | GROUP | OWNER
CREATED = []  # only a fixture this run created is ever deleted
JUNCTIONS = []


def sec_w(p):
    sd = ctypes.c_void_p()
    r = adv.GetNamedSecurityInfoW(p, 1, SI, None, None, None, None, ctypes.byref(sd))
    if sd.value:
        k32.LocalFree(sd)
    return "OK" if r == 0 else "FAIL(%d)" % r


def sec_a(p):
    sd = ctypes.c_void_p()
    r = adv.GetNamedSecurityInfoA(p.encode("utf-8", "surrogatepass"), 1, SI, None, None, None, None, ctypes.byref(sd))
    if sd.value:
        k32.LocalFree(sd)
    return "OK" if r == 0 else "FAIL(%d)" % r


def csize_w(p):
    hi = wt.DWORD(0)
    ctypes.set_last_error(0)
    lo = k32.GetCompressedFileSizeW(p, ctypes.byref(hi))
    e = ctypes.get_last_error()
    return "FAIL(%d)" % e if lo == 0xFFFFFFFF and e else str((hi.value << 32) | lo)


def csize_a(p):
    hi = wt.DWORD(0)
    ctypes.set_last_error(0)
    lo = k32.GetCompressedFileSizeA(p.encode("utf-8"), ctypes.byref(hi))
    e = ctypes.get_last_error()
    return "FAIL(%d)" % e if lo == 0xFFFFFFFF and e else str((hi.value << 32) | lo)


def vol_w(p):
    b = ctypes.create_unicode_buffer(100)
    return b.value if k32.GetVolumeNameForVolumeMountPointW(p, b, 100) else "FAIL(%d)" % ctypes.get_last_error()


def vol_a(p):
    b = ctypes.create_string_buffer(100)
    ok = k32.GetVolumeNameForVolumeMountPointA(p.encode("utf-8"), b, 100)
    return b.value.decode("ascii", "replace") if ok else "FAIL(%d)" % ctypes.get_last_error()


def find_w(p):
    buf = ctypes.create_string_buffer(600)
    h = k32.FindFirstFileW(p, buf)
    if h == INVALID:
        return "FAIL(%d)" % ctypes.get_last_error()
    k32.FindClose(h)
    return "OK"


def find_a(p):
    buf = ctypes.create_string_buffer(400)
    h = k32.FindFirstFileA(p.encode("utf-8"), buf)
    if h == INVALID:
        return "FAIL(%d)" % ctypes.get_last_error()
    k32.FindClose(h)
    return "OK"


def make_junction(link, subst):
    os.mkdir(link)
    JUNCTIONS.append(link)
    h = k32.CreateFileW(link, 0x40000000, 0, None, 3, 0x02000000 | 0x00200000, None)
    if h == INVALID:
        raise OSError(ctypes.get_last_error(), "open " + link)
    s = subst.encode("utf-16-le")
    data = struct.pack("<HHHH", 0, len(s), len(s) + 2, 0) + s + b"\0\0" + b"\0\0"
    buf = struct.pack("<IHH", 0xA0000003, len(data), 0) + data
    ret = wt.DWORD(0)
    ok = k32.DeviceIoControl(h, 0x000900A4, buf, len(buf), None, 0, ctypes.byref(ret), None)
    err = ctypes.get_last_error()
    k32.CloseHandle(h)
    if not ok:
        raise OSError(err, "FSCTL_SET_REPARSE_POINT " + link)


def main():
    root = os.path.abspath(sys.argv[1])
    other = sys.argv[2] if len(sys.argv) > 2 else None
    if not root.lower().startswith(os.environ["TEMP"].lower()):
        sys.exit("fixture must be under %TEMP%")
    os.makedirs(root, exist_ok=False)
    CREATED.append(root)
    names = {"ASCII": "plain.txt", "CZ": "\u017dlu\u0165ou\u010dk\u00fd k\u016f\u0148.txt", "ZH": "\u4e2d\u6587\u6587\u4ef6.txt"}
    longdir = os.path.join(root, "L" * 120, "M" * 120)
    os.makedirs("\\\\?\\" + longdir)
    rows = []
    for k, n in names.items():
        p = os.path.join(root, n)
        with open(p, "w") as f:
            f.write("x" * 100000)
        rows.append((k, p))
    lp = os.path.join(longdir, "\u017dlu\u0165ou\u010dk\u00fd.txt")
    with open("\\\\?\\" + lp, "w") as f:
        f.write("x" * 100000)
    rows.append(("LONG(%d)" % len(lp), lp))
    for k, p in rows[:3]:
        subprocess.run(["compact", "/c", "/q", p], capture_output=True)
    subprocess.run(["compact", "/c", "/q", "\\\\?\\" + lp], capture_output=True)
    print("1. GetNamedSecurityInfo (worker.cpp DoMoveFile)")
    for k, p in rows:
        wp = p if len(p) < 260 else "\\\\?\\" + p
        print("   %-10s W=%-10s A(UTF-8)=%s" % (k, sec_w(wp), sec_a(p)))
    print("2. GetCompressedFileSize (fileswn6.cpp atCountSize), files compressed by compact /c, 100000 bytes")
    for k, p in rows:
        wp = p if len(p) < 260 else "\\\\?\\" + p
        print("   %-10s W=%-10s A(UTF-8)=%s" % (k, csize_w(wp), csize_a(p)))
    print("3. GetVolumeNameForVolumeMountPoint (salamdr1.cpp, salamdr7.cpp)")
    if other:
        ovol = vol_w(other)
        j = os.path.join(root, "Z\u00e1lohy")
        make_junction(j, "\\??\\" + ovol[4:])
        ja = os.path.join(root, "Zalohy")
        make_junction(ja, "\\??\\" + ovol[4:])
        print("   volume of %s = %s; of %s = %s" % (other, ovol, root[:3], vol_w(root[:3])))
        print("   %-10s W=%s  A(UTF-8)=%s" % ("Zalohy\\", vol_w(ja + "\\"), vol_a(ja + "\\")))
        print("   %-10s W=%s  A(UTF-8)=%s" % ("Z\u00e1lohy\\".encode("ascii", "backslashreplace").decode(), vol_w(j + "\\"), vol_a(j + "\\")))
    print("4. FindFirstFile on a UNC path (drivelst.cpp CheckAndConnectUNCNetworkPath), through \\\\localhost\\C$")
    d = os.path.join(root, "Z\u00e1lohy-dir")
    os.mkdir(d)
    da = os.path.join(root, "Zalohy-dir")
    os.mkdir(da)
    for k, p in (("ASCII", da), ("CZ", d)):
        unc = "\\\\localhost\\" + p[0] + "$" + p[2:] + "\\*.*"
        print("   %-10s W=%-10s A(UTF-8)=%s" % (k, find_w(unc), find_a(unc)))


def cleanup(root):
    # os.rmdir of a junction removes the link only; then no junction may be left before the delete
    for p in JUNCTIONS:
        if os.path.isjunction(p):
            os.rmdir(p)
    for d, ds, fs in os.walk(root):
        for x in ds:
            if os.path.isjunction(os.path.join(d, x)):
                sys.exit("a junction is left in the fixture - not deleted: " + os.path.join(d, x))
    shutil.rmtree("\\\\?\\" + root)
    print("fixture removed:", not os.path.exists(root))


try:
    main()
finally:
    if CREATED:
        cleanup(CREATED[0])
