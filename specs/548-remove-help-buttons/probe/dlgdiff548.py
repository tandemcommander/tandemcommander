"""Feature 548: compare every compiled dialog of two program folders by content.

    python specs/548-remove-help-buttons/probe/dlgdiff548.py <before> <after> [--list]

Reads the DIALOG resources of every .slg / .spl / .exe of both folders (all languages) and allows only:
  - the control IDHELP (9) is gone;
  - the push buttons of a dialog that had it have moved (position only), not over another control,
    inside the dialog, the order of the controls unchanged;
  - the control after Help got WS_GROUP when Help had it;
  - in a translated module a label or a button is wider (the merge refits every dialog of a
    refreshed module to its text and the free room) and lies over no other visible control;
  - the changes listed in INTENDED (fix-log.md), each at most as written there.
Everything else - a text, a style, a size, a control, a dialog, a file - is a finding.
Exit 1 with findings.  --list prints every dialog that lost the button.
"""
import ctypes
import os
import struct
import sys
from ctypes import wintypes as w

k = ctypes.WinDLL("kernel32", use_last_error=True)
k.LoadLibraryExW.restype = w.HMODULE
k.LoadLibraryExW.argtypes = [w.LPCWSTR, w.HANDLE, w.DWORD]
k.FindResourceExW.restype = w.HANDLE
k.FindResourceExW.argtypes = [w.HMODULE, ctypes.c_void_p, ctypes.c_void_p, w.WORD]
k.LoadResource.restype = w.HANDLE
k.LoadResource.argtypes = [w.HMODULE, w.HANDLE]
k.LockResource.restype = ctypes.c_void_p
k.LockResource.argtypes = [w.HANDLE]
k.SizeofResource.argtypes = [w.HMODULE, w.HANDLE]
k.FreeLibrary.argtypes = [w.HMODULE]
NAMES = ctypes.WINFUNCTYPE(w.BOOL, w.HMODULE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p)
LANGS = ctypes.WINFUNCTYPE(w.BOOL, w.HMODULE, ctypes.c_void_p, ctypes.c_void_p, w.WORD, ctypes.c_void_p)
k.EnumResourceNamesW.argtypes = [w.HMODULE, ctypes.c_void_p, NAMES, ctypes.c_void_p]
k.EnumResourceLanguagesW.argtypes = [w.HMODULE, ctypes.c_void_p, ctypes.c_void_p, LANGS, ctypes.c_void_p]
RT_DIALOG, IDHELP, WS_GROUP = 5, 9, 0x20000


def dialogs(path):
    module = k.LoadLibraryExW(os.path.abspath(path), None, 0x22)
    if not module:
        raise OSError(path)
    names, result = [], {}

    def on_name(_m, _t, name, _p):
        names.append(name if name < 0x10000 else ctypes.wstring_at(name))
        return True

    k.EnumResourceNamesW(module, RT_DIALOG, NAMES(on_name), None)
    for name in names:
        key = name if isinstance(name, int) else ctypes.cast(ctypes.c_wchar_p(name), ctypes.c_void_p)
        langs = []
        k.EnumResourceLanguagesW(module, RT_DIALOG, key, LANGS(lambda _m, _t, _n, lang, _p: langs.append(lang) or True), None)
        for lang in langs:
            res = k.FindResourceExW(module, RT_DIALOG, key, lang)
            data = ctypes.string_at(k.LockResource(k.LoadResource(module, res)), k.SizeofResource(module, res))
            result[(name, lang)] = parse(data)
    k.FreeLibrary(module)
    return result


def parse(d):
    pos = 0

    def take(fmt):
        nonlocal pos
        value = struct.unpack_from("<" + fmt, d, pos)
        pos += struct.calcsize("<" + fmt)
        return value

    def text():
        nonlocal pos
        first = struct.unpack_from("<H", d, pos)[0]
        if first == 0xFFFF:
            pos += 4
            return struct.unpack_from("<H", d, pos - 2)[0]
        end = pos
        while d[end:end + 2] != b"\0\0":
            end += 2
        value = d[pos:end].decode("utf-16-le", "surrogatepass")
        pos = end + 2
        return value

    ex = d[:4] == b"\x01\x00\xff\xff"
    if ex:
        _, _, help_id, exstyle, style, count, x, y, cx, cy = take("HHIIIHhhhh")
    else:
        style, exstyle, count, x, y, cx, cy = take("IIHhhhh")
        help_id = 0
    head = [text(), text(), text()]
    if style & 0x40:
        head.append(take("HHBB") if ex else take("H"))
        head.append(text())
    items = []
    for _ in range(count):
        pos = (pos + 3) & ~3
        if ex:
            hid, exs, sty, ix, iy, icx, icy, iid = take("IIIhhhhI")
        else:
            sty, exs, ix, iy, icx, icy, iid = take("IIhhhhH")
            hid = 0
        cls, txt = text(), text()
        pos += 2 + struct.unpack_from("<H", d, pos)[0]
        items.append(dict(id=iid, cls=cls, text=txt, style=sty, ex=exs, hid=hid, x=ix, y=iy, cx=icx, cy=icy))
    return dict(head=(help_id, exstyle, style, x, y, cx, cy, head), cx=cx, cy=cy, items=items)


INTENDED = {  # (module, dialog): what changed besides the Help button
    ("lang", 1050): {"dialog itself changed", "controls 11 expected, 10 found"},  # the note about the Help menu
    ("lang", 1110): {"controls 4 expected, 2 found"},  # "a comprehensive list ... in help" of the Keyboard page
    ("lang", 2380): {"control 2387 cx: 41 -> 84", "control 2387 moved"},  # "line hints": the width of the other hint links
    ("dbviewer", 12240): {"row torn between 12242 and 1: 2 -> 53", "row torn between 12242 and 1: 6 -> 61"},  # CSV Options is a group of its own at the left; its Dutch and German label is long
    ("ftp", 560): {"control 578 style: 50030000 -> 50020000"},  # the hint is no link any more, no tab stop
    ("ftp", 920): {"control 936 style: 50030000 -> 50020000"},
}


def pushbutton(c):
    return c["cls"] == 0x80 and (c["style"] & 0xF) in (0, 1)


def buttonlike(c):  # also a check box or radio button drawn as a button (BS_PUSHLIKE)
    return pushbutton(c) or c["cls"] == 0x80 and bool(c["style"] & 0x1000)


def torn(expected, items):
    """neighbours of an even row of buttons that got a hole between them (review 2)"""
    out = []
    pairs = [(a, b) for a, b in zip(expected, items) if buttonlike(b)]
    for a, b in pairs:
        right = [(q["x"], p, q) for p, q in pairs if q["y"] == b["y"] and q["x"] > b["x"]]
        if right:
            _, p, q = min(right, key=lambda t: t[0])
            before, after = p["x"] - a["x"] - a["cx"], q["x"] - b["x"] - b["cx"]
            if a["y"] == p["y"] and 0 <= before <= 14 and after > before + 2:
                out.append(f"row torn between {b['id']} and {q['id']}: {before} -> {after}")
    return out


def overlap(a, b):
    a, b = [dict(c, cy=min(c["cy"], 14)) if c["cls"] == 0x85 else c for c in (a, b)]  # a combo box: without its list
    return a["x"] < b["x"] + b["cx"] and b["x"] < a["x"] + a["cx"] and a["y"] < b["y"] + b["cy"] and b["y"] < a["y"] + a["cy"]


def compare(old, new, translated):
    out, moved = [], []
    if old["head"] != new["head"]:
        out.append("dialog itself changed")
    has = [i for i, c in enumerate(old["items"]) if c["id"] == IDHELP and pushbutton(c)]
    expected = [c for i, c in enumerate(old["items"]) if i not in has]
    if len(expected) != len(new["items"]):
        return out + [f"controls {len(expected)} expected, {len(new['items'])} found"], bool(has), moved
    follow = has[0] if has and old["items"][has[0]]["style"] & WS_GROUP else -1
    for i, (a, b) in enumerate(zip(expected, new["items"])):
        want = a["style"] | (WS_GROUP if i == follow else 0)
        for key in ("id", "cls", "text", "ex", "hid", "cx", "cy"):
            if key == "cx" and translated and a["cls"] in (0x80, 0x82) and b["cx"] > a["cx"]:
                if b["x"] + b["cx"] > new["cx"] or any(
                        c is not b and c["style"] & 0x10000000 and overlap(b, c) and not overlap(a, c)
                        for c in new["items"]):
                    out.append(f"label {a['id']} is wider and lies over another control")
                continue
            if a[key] != b[key]:
                out.append(f"control {a['id']} {key}: {a[key]!r} -> {b[key]!r}")
        if want != b["style"]:
            out.append(f"control {a['id']} style: {want:x} -> {b['style']:x}")
        if (a["x"], a["y"]) != (b["x"], b["y"]):
            moved.append(b)
            if not has or not buttonlike(a):
                out.append(f"control {a['id']} moved")
    out += torn(expected, new["items"])
    for b in moved:
        if b["x"] < 0 or b["y"] < 0 or b["x"] + b["cx"] > new["cx"] or b["y"] + b["cy"] > new["cy"]:
            out.append(f"control {b['id']} outside the dialog")
        for c in new["items"]:
            if c is not b and overlap(b, c) and c["style"] & 0x10000000:
                before = [next(o for o in expected if o["id"] == q["id"]) for q in (b, c)]
                if not overlap(*before):
                    out.append(f"control {b['id']} over {c['id']}")
    if any(c["id"] == IDHELP and pushbutton(c) for c in new["items"]):
        out.append("a Help button is left")
    return out, bool(has), moved


def files(root):
    result = {}
    for folder, _, names in os.walk(root):
        for name in names:
            if name.lower().endswith((".slg", ".spl", ".exe")) and "Intermediate" not in folder:
                full = os.path.join(folder, name)
                result[os.path.relpath(full, root).lower()] = full
    return result


def main():
    roots = [a for a in sys.argv[1:] if not a.startswith("--")]
    a, b = files(roots[0]), files(roots[1])
    findings = modules = count = lost = intended = 0
    for name in sorted(set(a) | set(b)):
        if name not in a or name not in b:
            print(f"FILE only in {'before' if name in a else 'after'}: {name}")
            findings += 1
            continue
        old, new = dialogs(a[name]), dialogs(b[name])
        modules += bool(old or new)
        for key in sorted(set(old) | set(new), key=str):
            if key not in old or key not in new:
                print(f"{name} {key}: dialog only in {'before' if key in old else 'after'}")
                findings += 1
                continue
            count += 1
            out, had, moved = compare(old[key], new[key], not name.endswith("english.slg"))
            parts = name.split(os.sep)
            allowed = INTENDED.get(("lang" if parts[0] == "lang" else parts[1] if len(parts) > 1 else "", key[0]), set())
            intended += sum(line in allowed for line in out)
            out = [line for line in out if line not in allowed]
            lost += had and not out
            if had and "--list" in sys.argv:
                print(f"{name} {key}: button gone, {len(moved)} moved")
            for line in out:
                print(f"{name} {key}: {line}")
            findings += len(out)
    print(f"modules with dialogs {modules}, dialogs {count}, lost only the Help button {lost}, intended {intended}, findings {findings}")
    return 1 if findings else 0


sys.exit(main())
