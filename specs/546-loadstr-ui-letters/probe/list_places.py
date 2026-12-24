"""Feature 546: every place of the core and of the shipped plug-ins that loaded a text of a language module in
the system code page before the change, where the text goes, and what loads it now (FR-003, SC-003).

  python list_places.py <base commit> <out.tsv>

Columns: owner, file, line before, string, goes to (the call it is an argument of, or the variable), now, judgement.
Exit code = number of places without a judgement.
"""
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import check_cp_texts as guard  # noqa: E402

OLD = re.compile(r"\b(LoadStr|LoadString|LoadStringA|FxLoadString|GetLoadStr)\s*\(")
NEW = re.compile(r"\b(\w*(?:LoadStr|LoadString)\w*|GcStr|GcStrU8)\s*\(")
KEPT = {
    "LoadStrTabKeys": "changed: UTF-8 (LoadStrU8 with the names of the keys)",
    "AppendSFXComment": "kept in the code page: comment of the self-extractor's settings file",
    "LoadStrCodePage": "kept in the code page: answer of an old service of the plug-in interface",
    "LoadStrCpBuf": "kept in the code page: stored data (settings of the self-extractor)",
    "LoadStringA": "kept in the code page: marked with its reason in the source",
    "LoadString": "kept in the code page: marked with its reason in the source",
}


def git(*a):
    return subprocess.run(["git", "-C", ROOT] + list(a), capture_output=True, check=True).stdout


def args_of(code, start):
    a = guard.arguments(code, start)
    return [" ".join(x.split()) for x in a] if a else [""]


def key(name, args):
    """the string: the argument that names it (an IDS_ constant, else the last one that is no module or buffer)"""
    for a in args:
        m = re.search(r"\b(IDS?_\w+|IDS\w+)", a)
        if m:
            return " ".join(re.findall(r"\b(?:IDS?_\w+|IDS\w+)", a))
    return args[-1][:60]


def sink(code, pos):
    """the innermost call around 'pos', else the variable assigned, else 'return'"""
    depth = 0
    i = pos - 1
    low = max(0, pos - 3000)
    while i > low:
        c = code[i]
        if c == ")":
            depth += 1
        elif c == "(":
            if depth == 0:
                m = re.search(r"([\w:>.\-]+)\s*$", code[max(0, i - 80):i])
                n = m.group(1) if m else ""
                if n and n not in ("if", "while", "switch", "return", "sizeof", "lstrlen", "strlen"):
                    return n
            else:
                depth -= 1
        elif c in ";{}" and depth == 0:
            head = " ".join(code[i + 1:pos].split())
            m = re.search(r"([\w\[\].>\-]+)\s*=[^=]*$", head)
            return "= " + m.group(1) if m else ("return" if "return" in head else head[-40:] or "statement")
        i -= 1
    return "?"


def places(code, rx):
    return [(code.count("\n", 0, m.start()) + 1, m.group(1), args_of(code, m.end()), m.start(), code) for m in rx.finditer(code)]


def main():
    base, out = sys.argv[1:]
    core, plug = guard.files_of(ROOT)
    now_files = core + plug
    known = set(git("ls-tree", "-r", "--name-only", base, "src").decode().split("\n"))
    rows = []
    open_places = 0
    for rel in now_files:
        if rel not in known:
            continue
        before = git("show", "%s:%s" % (base, rel)).decode("utf-8-sig", "replace").replace("\r\n", "\n")
        if not OLD.search(before):
            continue
        after = guard.read(ROOT, rel).replace("\r\n", "\n") if os.path.exists(os.path.join(ROOT, rel)) else ""
        code_after = guard.strip(after)
        new = {}
        for line, name, args, _, _ in places(code_after, NEW):
            new.setdefault(key(name, args), []).append((line, name))
        owner = rel.split("/")[2] if rel.startswith("src/plugins/") else "core"
        for line, name, args, pos, code in places(guard.strip(before), OLD):
            k = key(name, args)
            if name == "LoadStr" and re.match(r"(?:const\s+)?(?:TCHAR|char|WCHAR|CHAR)\s*\*", " ".join(args[0].split())) or re.match(r"(?:int|UINT|HINSTANCE)\s+\w+", args[0]):
                rows.append((owner, rel, line, k, "declaration or definition of the loader", "-", "no text"))
                continue
            left = new.get(k)
            if left:
                got = left.pop(0) if len(left) > 1 else left[0]
                n = got[1]
                if "U8" in n or n in ("GcStr",) or n.endswith("W"):
                    judge = "changed: " + ("UTF-16" if n.endswith("W") or n == "GcStr" else "UTF-8")
                elif rel in guard.OWN_LOADSTR or n in ("LoadStr", "FxLoadString"):
                    judge = guard.OWN_LOADSTR.get(rel, "UTF-8 or UTF-16 by the type (the loader itself was changed)")
                else:
                    judge = KEPT.get(n, "")
            else:
                m = re.search(r"\b%s\b" % re.escape(k.split(" ")[0]), code_after) if k.startswith("ID") else None
                n = sink(code_after, m.start()) if m else "-"
                judge = KEPT.get(n) or "changed: the string is passed to %s" % n if m else "the place is gone: the text is composed or loaded in another place"
            if not judge:
                open_places += 1
                judge = "OPEN"
            rows.append((owner, rel, line, k, sink(code, pos), n, judge))
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("# places that loaded a text in the code page at %s: %d; without a judgement: %d\n" % (base, len(rows), open_places))
        f.write("owner\tfile\tline before\tstring\tgoes to\tnow\tjudgement\n")
        for r in rows:
            f.write("\t".join(str(x) for x in r) + "\n")
    print("places %d, without a judgement %d" % (len(rows), open_places))
    count = {}
    for r in rows:
        j = r[6].split(":")[0] + ": " + r[5] if r[6].startswith("changed") else r[6]
        count[j] = count.get(j, 0) + 1
    for j, n in sorted(count.items(), key=lambda x: -x[1]):
        print("%6d  %s" % (n, j))
    return min(open_places, 250)


if __name__ == "__main__":
    sys.exit(main())
