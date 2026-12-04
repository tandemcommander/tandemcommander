r"""Feature 450 probe helper: F3 -> content, and SmartScreen requests, from an engine net-log.

The probe (f3probe450.ps1) writes the wall-clock time (Unix ms) just before it posts each F3
into a JSON list: [{"label": "...", "kind": "code" | "md", "t_ms": 1796...}, ...]. The engine's
net-log (--log-net-log) holds every URL request with a time relative to
constants.timeTickOffset (Unix ms). For each F3 this prints the time to the page's request for
its content - https://codeview.invalid/text (Code Viewer); for the Markdown Viewer the first of
https://mdview.invalid/doc.html or https://mdview.invalid/favicon.ico (measured in 450: its
document is the main navigation, answered by the host's interception, and does not appear as a
URL request; the favicon is requested as soon as that document commits) - the first such
request after the F3 and before the next F3. It also counts
the URL requests to any host ending in smartscreen.microsoft.com.

Usage: python netlog450.py <netlog.json | glob> <f3events.json> [--limit-ms N] [--help]
  The first argument may be a glob (netlog*.json): without a keeper each engine session writes
  its own net-log, which the probe keeps as netlog.<n>.json; the requests of all are merged.
  --limit-ms N  print PASS / FAIL per row and overall: content within N ms of every F3 and no
                SmartScreen request
Exit code 0 = PASS (or no limit given), 1 = FAIL, 2 = bad usage or unreadable input.

A net-log the engine did not finish (process killed) lacks the closing "]}"; it is repaired
by cutting at the last complete event.
"""

import glob
import json
import sys
from urllib.parse import urlsplit

CONTENT = {"code": ("https://codeview.invalid/text",),
           "md": ("https://mdview.invalid/doc.html", "https://mdview.invalid/favicon.ico")}


def load_netlog(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        text = f.read()
    try:
        return json.loads(text)
    except json.JSONDecodeError:
        cut = text.rfind("},")
        if cut < 0:
            raise
        return json.loads(text[: cut + 1] + "]}")


def url_requests(netlog):
    c = netlog["constants"]
    offset = int(c.get("timeTickOffset", 0))
    src_types = {v: k for k, v in c["logSourceType"].items()}
    out = {}
    for e in netlog.get("events", []):
        src = e.get("source", {})
        if src_types.get(src.get("type")) != "URL_REQUEST":
            continue
        url = (e.get("params") or {}).get("url")
        if not url:
            continue
        sid = src.get("id")
        t = int(e["time"]) + offset
        if sid not in out or t < out[sid][0]:
            out[sid] = (t, url)
    return sorted(out.values())


def main(argv):
    if "--help" in argv or "-h" in argv:
        print(__doc__)
        return 0
    limit = None
    args = []
    i = 0
    while i < len(argv):
        if argv[i] == "--limit-ms" and i + 1 < len(argv):
            limit = int(argv[i + 1])
            i += 2
            continue
        args.append(argv[i])
        i += 1
    if len(args) != 2:
        print(__doc__)
        return 2
    try:
        paths = sorted(glob.glob(args[0])) or [args[0]]
        reqs = sorted(set(r for p in paths for r in url_requests(load_netlog(p))))
        with open(args[1], encoding="utf-8-sig") as f:
            events = json.load(f)
    except (OSError, ValueError, KeyError) as ex:
        print(f"netlog450: cannot read input: {ex}")
        return 2
    if isinstance(events, dict):
        events = [events]
    ok = True
    for n, ev in enumerate(events):
        t0 = int(ev["t_ms"])
        t_next = int(events[n + 1]["t_ms"]) if n + 1 < len(events) else None
        want = CONTENT[ev["kind"]]
        hit = None
        for t, url in reqs:
            if t < t0 or (t_next is not None and t >= t_next):
                continue
            if url.split("?")[0] in want:
                hit = t
                break
        if hit is None:
            row_ok = False
            shown = "MISSING"
        else:
            row_ok = limit is None or hit - t0 <= limit
            shown = f"{hit - t0} ms"
        ok = ok and row_ok
        verdict = "" if limit is None else ("  PASS" if row_ok else "  FAIL")
        print(f"  {ev.get('label', n + 1):<24} {ev['kind']:<4} F3 -> content {shown}{verdict}")
    smart = [u for _, u in reqs if (urlsplit(u).hostname or "").endswith("smartscreen.microsoft.com")]
    print(f"  SmartScreen requests: {len(smart)}" + (" (" + ", ".join(sorted(set(smart))) + ")" if smart else ""))
    if limit is None:
        return 0
    ok = ok and not smart
    print("RESULT: " + ("PASS" if ok else "FAIL") + f" (limit {limit} ms, {len(events)} views)")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
