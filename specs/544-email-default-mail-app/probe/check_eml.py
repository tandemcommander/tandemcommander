"""Feature 544: reads the message files the stand-in app got (mail544_in.ps1) with Python's e-mail parser.

Usage: python check_eml.py <folder with M-*.eml>
Every message: unsent, pure ASCII, one HTML text, attachments whose names and content are those the probe wrote. Exit = number of problems.
"""
import email
import email.policy
import glob
import os
import sys

CZ, FR, JP = "\u017elu\u0165ou\u010dk\u00fd.txt", "voil\u00e0.txt", "\u65e5\u03b1.txt"
WANT = {"M-DRAFT": ["a.txt", CZ, FR, JP], "M-STORE": ["a.txt", CZ, FR, JP], "M-LONG": ["x" * 196 + ".txt", "y.txt"],
        "M-OWNAJ": [FR, JP, "voila.txt"], "M-STUBNS": ["a.txt", CZ], "M-EXIT": ["a.txt"], "M-DEEP": ["deep file name.txt", "flat.txt"]}
bad = 0
for path in sorted(glob.glob(os.path.join(sys.argv[1], "M-*.eml"))):
    row = os.path.basename(path)[:-4]
    raw = open(path, "rb").read()
    problems = []
    if any(b > 126 for b in raw) or raw[:12] != b"X-Unsent: 1\r":
        problems.append("not plain ASCII from the first header")
    if b"\n" in raw.replace(b"\r\n", b"") or max(map(len, raw.split(b"\r\n"))) > 998:
        problems.append("line ends or a line too long")
    msg = email.message_from_bytes(raw, policy=email.policy.default)
    if msg.defects or any(p.defects for p in msg.walk()):
        problems.append("defects %s" % [p.defects for p in msg.walk() if p.defects])
    got = {p.get_filename(): p.get_payload(decode=True).decode("utf-8") for p in msg.iter_attachments()}
    # the name of Content-Type must say the same as the one of Content-Disposition
    for p in msg.iter_attachments():
        if str(p.get_content_type()) != "application/octet-stream" or p["content-type"].params.get("name") != p.get_filename():
            problems.append("Content-Type name %r" % p["content-type"].params.get("name"))
    want = {n: ("deep" if n.startswith("deep") else "flat" if n == "flat.txt" else "content of %s %s" % (n, "0123456789" * 20)) for n in WANT[row]}
    if got != want:
        problems.append("attachments %r" % sorted(got))
    if sorted(msg["subject"][len("Emailing: "):].split(", ")) != sorted(WANT[row]):
        problems.append("subject %r" % msg["subject"])
    if "ready to send" not in msg.get_body().get_content():
        problems.append("text")
    print(("FAIL " if problems else "PASS ") + row, ascii(problems) if problems else "%d attachments" % len(got))
    bad += len(problems)
sys.exit(bad)
