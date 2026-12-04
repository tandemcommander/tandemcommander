r"""Feature 450 (GitHub #38): the WebView2 settings every web view of the engine data folder must
share are written in one place and applied by every creator of a web view.

Some per-controller WebView2 settings act on the whole engine data folder: reputation
(SmartScreen) checking is on for every web view as soon as one of them leaves it on. Until 450
the viewers' host switched it off (since 021) and the engine keeper did not - every view then waited on a
name lookup of its made-up host (about 2 s per view with a slow DNS server) and sent its address
to Microsoft. Since 450 the setting lives in one function of the shared host,
TcWebApplyDataFolderSettings() (src\common\webhost\webhost.cpp), and this check, run by
build.cmd on every build, keeps it so. In the code of src\ (without src\common\dep\, vendored;
comments and string literals do not count):

  G1  put_IsReputationCheckingRequired occurs exactly once, in src\common\webhost\webhost.cpp;
  G2  every file that creates a controller (CreateCoreWebView2Controller, ...WithOptions,
      CreateCoreWebView2CompositionController, ...WithOptions) also calls
      TcWebApplyDataFolderSettings( (a call - not the definition or a declaration), and at
      least one such file exists (a renamed folder would otherwise pass with nothing checked).
      It checks the file, not each creation path: a creator calls the function where it first
      gets the web view, as the host and the keeper do;
  G3  the engine's start options have one home: put_AdditionalBrowserArguments and
      put_IsCustomCrashReportingEnabled occur in one file each, and the argument literal
      "disable-features=msWebOOUI" (raw text, comments included) in one file (feature 081 /
      085; two instances or two creators with different arguments or options cannot share the
      engine - measured in 450: the second one's viewers fail).

Contract: specs\450-prohlizec-souboru-pomaly\contracts\webhost-datafolder-settings.md;
architecture\11-webview2-integration.md section 2.

Usage: python tools/check_webview_settings.py [--root <dir>] [--help]
  --root <dir>  check the tree <dir> instead of this repository (the tool's tests use it)
Exit code 0 when every rule holds, 1 when one does not (each finding is listed), 2 on bad usage.
Test: python -m unittest tools/test_check_webview_settings.py
"""

import os
import re
import sys

HOST_FILE = os.path.join("src", "common", "webhost", "webhost.cpp")
SKIP_DIR = os.path.join("src", "common", "dep")
EXTS = (".c", ".cpp", ".h", ".hpp", ".inl")
HELPER = "TcWebApplyDataFolderSettings"
# a definition or declaration: a return type right before the name (a call has none)
HELPER_DECL = re.compile(r"\b(?:bool|void|BOOL|HRESULT)\s+" + HELPER + r"\s*\(")
HELPER_ANY = re.compile(r"\b" + HELPER + r"\s*\(")
REPUTATION = re.compile(r"\bput_IsReputationCheckingRequired\b")
# every way to create a controller: plain, with options, composition (and composition with options)
CREATOR = re.compile(r"\bCreateCoreWebView2(?:Composition)?Controller\w*")
ONE_FILE_TOKENS = [re.compile(r"\bput_AdditionalBrowserArguments\b"), re.compile(r"\bput_IsCustomCrashReportingEnabled\b")]
ARGS_LITERAL = "disable-features=msWebOOUI"


def is_digit_separator(line, i):
    """Is the apostrophe at 'i' a C++14 digit separator (1'000, 0xFF'FF)?"""
    j = i
    while j > 0 and (line[j - 1].isalnum() or line[j - 1] == "_"):
        j -= 1
    return j < i and line[j].isdigit()


def strip_code(text):
    """The text without comments and string / character literals (raw strings included); line
    breaks are kept, so offsets map to the same line numbers."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
            continue
        if text.startswith("/*", i):
            j = text.find("*/", i + 2)
            end = n if j < 0 else j + 2
            out.append("".join("\n" if ch == "\n" else " " for ch in text[i:end]))
            i = end
            continue
        m = re.match(r'(?:u8|u|U|L)?R"([^ ()\\\t\n]{0,16})\(', text[i:i + 24])
        if m and (i == 0 or not (text[i - 1].isalnum() or text[i - 1] == "_")):
            close = ")" + m.group(1) + '"'
            j = text.find(close, i + m.end())
            end = n if j < 0 else j + len(close)
            out.append("".join("\n" if ch == "\n" else " " for ch in text[i:end]))
            i = end
            continue
        if c == "'" and is_digit_separator(text, i):
            out.append(c)
            i += 1
            continue
        if c in "\"'":
            q = c
            i += 1
            while i < n and text[i] != q and text[i] != "\n":
                i += 2 if text[i] == "\\" else 1
            i += 1
            out.append(" ")
            continue
        out.append(c)
        i += 1
    return "".join(out)


def source_files(root):
    src = os.path.join(root, "src")
    skip = os.path.normcase(os.path.join(root, SKIP_DIR))
    for dirpath, dirnames, filenames in os.walk(src):
        dirnames[:] = sorted(d for d in dirnames if os.path.normcase(os.path.join(dirpath, d)) != skip)
        for name in sorted(filenames):
            if name.lower().endswith(EXTS):
                yield os.path.join(dirpath, name)


def line_of(text, pos):
    return text.count("\n", 0, pos) + 1


def check(root):
    """The list of findings (empty = every rule holds)."""
    findings = []
    reputation_sites = []
    creators = []
    one_file = {t.pattern: set() for t in ONE_FILE_TOKENS}
    literal_files = set()
    for path in source_files(root):
        rel = os.path.relpath(path, root)
        with open(path, encoding="utf-8-sig", errors="replace") as f:
            raw = f.read()
        if ARGS_LITERAL in raw:
            literal_files.add(rel)
        if not any(t in raw for t in ("put_IsReputationCheckingRequired", "CreateCoreWebView2",
                                      "put_AdditionalBrowserArguments", "put_IsCustomCrashReportingEnabled")):
            continue
        code = strip_code(raw)
        for m in REPUTATION.finditer(code):
            reputation_sites.append((rel, line_of(code, m.start())))
        for t in ONE_FILE_TOKENS:
            if t.search(code):
                one_file[t.pattern].add(rel)
        if CREATOR.search(code):
            calls = [m for m in HELPER_ANY.finditer(code)
                     if not HELPER_DECL.search(code, max(0, m.start() - 16), m.end())]
            creators.append((rel, len(calls), line_of(code, CREATOR.search(code).start())))

    # G1
    host = os.path.normcase(HOST_FILE)
    if len(reputation_sites) != 1 or os.path.normcase(reputation_sites[0][0]) != host:
        where = ", ".join("%s:%d" % s for s in reputation_sites) or "nowhere"
        findings.append("G1: put_IsReputationCheckingRequired must be written exactly once, in %s "
                        "(TcWebApplyDataFolderSettings); found %d: %s" % (HOST_FILE, len(reputation_sites), where))
    # G2
    if not creators:
        findings.append("G2: no file creates a WebView2 controller - the web view host moved? "
                        "(update tools/check_webview_settings.py)")
    for rel, ncalls, line in creators:
        if ncalls == 0:
            findings.append("G2: %s:%d creates a WebView2 controller but never calls %s() - its web view "
                            "would turn SmartScreen back on for every view of the data folder" % (rel, line, HELPER))
    # G3
    for pattern, files in one_file.items():
        name = pattern.strip("\\b")
        if len(files) > 1:
            findings.append("G3: %s occurs in %d files (%s) - the environment options have one builder, "
                            "TcWebBuildEnvOptions()" % (name, len(files), ", ".join(sorted(files))))
    if len(literal_files) > 1:
        findings.append("G3: the browser-arguments literal '%s' occurs in %d files (%s) - it has one "
                        "definition, TcWebBrowserArguments()" % (ARGS_LITERAL, len(literal_files),
                                                            ", ".join(sorted(literal_files))))
    return findings, len(creators)


def main(argv):
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    args = argv[1:]
    while args:
        a = args.pop(0)
        if a in ("--help", "-h", "/?"):
            print(__doc__.strip())
            return 0
        if a == "--root" and args and os.path.isdir(args[0]):
            root = os.path.abspath(args.pop(0))
            continue
        sys.stderr.write("usage: python tools/check_webview_settings.py [--root <dir>] [--help]\n")
        return 2
    if not os.path.isdir(os.path.join(root, "src")):
        print("check_webview_settings: FAILED - no src folder under " + root)
        return 1
    findings, ncreators = check(root)
    if findings:
        print("check_webview_settings: FAILED")
        for f in findings:
            print("  " + f)
        return 1
    print("check_webview_settings: OK (%d controller creators, each applies the data-folder settings)" % ncreators)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
