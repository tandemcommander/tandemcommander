#!/usr/bin/env python3
r"""The third-party parts of the product: the list, the SBOM of a release, known vulnerabilities (feature 560).

  python tools/sbom/sbom.py check [--tree <Release tree>]
        the list (tools/sbom/components.json) against the sources: versions, folders, notices; with a tree
        also the shipped files. Offline; build.cmd runs it on every build.
  python tools/sbom/sbom.py generate --version X.Y.Z --out FILE
        the software bill of materials of the release X.Y.Z (CycloneDX 1.6, JSON). The same list and version
        give the same bytes: there is no time and no random number in it.
  python tools/sbom/sbom.py verify --version X.Y.Z FILE
        FILE is what generate makes now
  python tools/sbom/sbom.py cve [--report FILE] [--answers DIR]
        asks the vulnerability databases NVD (by product, the version compared here) and OSV (packages) about
        every shipped part. Only product and package names are sent. --answers reads stored answers instead.

Exit: 0 nothing found; 1 findings - for cve a critical vulnerability of a part we ship that nobody has assessed
      in components.json; 2 usage; 3 cve: a database could not be asked (that is never "nothing found")
Tests: python tools/sbom/test_sbom.py        More: tools/sbom/README.md
"""
import argparse
import json
import os
import re
import sys
import time
import http.client
import urllib.error
import urllib.parse
import urllib.request
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
LIST = "tools/sbom/components.json"
NOTICES = "doc/third_party.txt"
FIELDS = {"id", "name", "version", "licence", "url", "paths", "binaries", "subset", "local_changes", "version_note", "version_source",
          "notice", "cpe", "cpe_note", "cpe_version", "purl", "packages", "packages_source", "commit", "source_sha256", "assessments",
          "shipped", "not_shipped"}
VERDICTS = {"not-affected": "not_affected", "fixed-here": "resolved_with_pedigree"}
NVD = "https://services.nvd.nist.gov/rest/json/cves/2.0"
OSV = "https://api.osv.dev/v1/"
AGENT = "sbom-check"
NAMESPACE = uuid.UUID("6f0f1d3c-6a5e-5c0e-9d1a-560000000560")
LICENCE_FILE = re.compile(r"^(?:LICEN[CS]E|COPYING|VENDORED)(?:[.\-].*)?$", re.I)


class NoAnswer(Exception):
    """a database could not be asked, or its answer cannot be read"""


def text_of(path):
    return path.read_bytes().decode("utf-8-sig", "replace").replace("\r\n", "\n")


def load(root):
    return json.loads(text_of(root / LIST))


def shipped(c):
    return c.get("shipped", True)


def cpes(c):
    """the product names of a part in NVD: one, or several (NVD files the entries of UnZip under two)"""
    return [c["cpe"]] if isinstance(c.get("cpe"), str) else c.get("cpe") or []


def packages(c):
    """(name, version) of the packages a part is made of"""
    return [tuple(p.rsplit("@", 1)) for p in c.get("packages", [])]


# --- check ----------------------------------------------------------------------------------------------------

def notice_sections(root):
    parts = re.split(r"(?m)^=== (.+?) ===$", text_of(root / NOTICES))
    return {parts[i]: " ".join(parts[i + 1].split()) for i in range(1, len(parts), 2)}


def check_component(root, c, notices):
    out = []
    unknown = set(c) - FIELDS
    if unknown:
        out.append("unknown field %s" % ", ".join(sorted(unknown)))
    for f in ("name", "licence", "url", "subset", "local_changes"):
        if not str(c.get(f) or "").strip():
            out.append("no %s" % f)
    if not re.match(r"https://\S+$", c.get("url") or ""):
        out.append("url is not an https address")
    version = c.get("version")
    if not version and not c.get("version_note"):
        out.append("no version and no version_note that says why")
    for p in c.get("paths") or [""]:
        if not p or not (root / p).exists():
            out.append("path '%s' does not exist" % p)
    src = c.get("version_source")
    if src:
        try:
            m = re.search(src["pattern"], text_of(root / src["file"]))
        except OSError:
            m = None
        found = m.group(1) if m else None
        if found != src.get("value", version):
            out.append("the list says version %s, %s says %s - correct the list (and read tools/sbom/README.md)"
                       % (src.get("value", version), src["file"], found or "nothing"))
    if packages(c):
        text = text_of(root / c["packages_source"]["file"])
        real = set()
        for start in c["packages_source"]["lines"]:
            m = re.search(r"(?m)^%s (.+)$" % re.escape(start), text)
            real |= {tuple(p.rsplit(" ", 1)) for p in m.group(1).split(", ")} if m else {("no line", start)}
        if real != set(packages(c)):
            out.append("its packages differ from %s: %s" % (c["packages_source"]["file"], sorted(real ^ set(packages(c)))))
    if shipped(c):
        if not c.get("binaries"):
            out.append("shipped, but no binary holds it")
        if c.get("notice") not in notices:
            out.append("%s has no section '%s'" % (NOTICES, c.get("notice")))
        elif version and not re.search(r"(?<![\w.])%s(?![\w]|\.\d)" % re.escape(version), notices[c["notice"]]):
            out.append("the section '%s' of %s does not name the version %s" % (c["notice"], NOTICES, version))
        if not c.get("cpe") and not c.get("cpe_note"):
            out.append("no cpe and no cpe_note that says why")
    elif not c.get("not_shipped"):
        out.append("not shipped, but not_shipped does not say why")
    if c.get("purl") and not re.fullmatch(r"pkg:(?:npm|nuget)/\S+@\S+", c["purl"]):
        out.append("purl is not pkg:npm/... or pkg:nuget/... with a version (cve asks for no other kind)")
    if not all(re.fullmatch(r"[\w.\-]+:[\w.\-+]+", p) for p in cpes(c)):
        out.append("cpe is not vendor:product")
    for a in c.get("assessments", []):
        if a.get("verdict") not in VERDICTS or len((a.get("reason") or "").split()) < 5 or not a.get("id") or \
                not re.fullmatch(r"\d{4}-\d\d-\d\d", a.get("date") or ""):
            out.append("the assessment of %s needs a verdict (%s), a reason and a date" % (a.get("id"), " / ".join(VERDICTS)))
    return out


def check(root, tree=None):
    data = load(root)
    parts, out = data["components"], []
    notices = notice_sections(root)
    ids = [c.get("id") for c in parts]
    out += ["%s: the id is there twice" % i for i in sorted({i for i in ids if ids.count(i) > 1})]
    for c in parts:
        if not re.fullmatch(r"[a-z0-9][a-z0-9\-]*", c.get("id") or ""):
            out.append("%s: not an id" % c.get("id"))
        out += ["%s: %s" % (c.get("id"), what) for what in check_component(root, c, notices)]
    used = {c.get("notice") for c in parts} | set(data["notices_without_component"])
    out += ["%s: no part of the list has the section '%s'" % (NOTICES, n) for n in notices if n not in used]
    out += ["notices_without_component: %s has no section '%s'" % (NOTICES, n) for n in data["notices_without_component"] if n not in notices]
    # code of others that nobody listed: a folder below the vendored roots, or a licence file anywhere in src
    paths = [p.rstrip("/") for c in parts for p in c.get("paths", [])]

    def listed(rel):
        return any(rel == p or rel.startswith(p + "/") for p in paths)

    for base in data["vendored_roots"]:
        out += ["%s: no part of the list has this folder" % rel for rel in
                sorted(p.relative_to(root).as_posix() for p in (root / base).iterdir() if not p.name.startswith("."))
                if not listed(rel)]
    for folder, _, names in os.walk(root / "src"):
        rel = Path(folder).relative_to(root).as_posix()
        out += ["%s/%s: a licence file, but no part of the list has this folder" % (rel, n) for n in names
                if LICENCE_FILE.match(n) and not listed("%s/%s" % (rel, n))]
    if tree is not None:
        for c in parts:
            out += ["%s: %s is not in the tree %s" % (c["id"], b, tree) for b in c.get("binaries", []) if not any(tree.glob(b))]
    return out


# --- generate -------------------------------------------------------------------------------------------------

def licence_entry(licence):
    return [{"expression": licence}] if re.search(r"\s(AND|OR|WITH)\s|^LicenseRef-", licence) else [{"license": {"id": licence}}]


def bom_component(c):
    b = {"type": "library", "bom-ref": c["id"], "name": c["name"]}
    if c.get("version"):
        b["version"] = c["version"]
    b["scope"] = "required" if shipped(c) else "excluded"
    b["licenses"] = licence_entry(c["licence"])
    if c.get("cpe") and c.get("version"):
        b["cpe"] = "cpe:2.3:a:%s:%s:*:*:*:*:*:*:*" % (cpes(c)[0], c.get("cpe_version") or c["version"])
    if c.get("purl"):
        b["purl"] = c["purl"]
    b["externalReferences"] = [{"type": "website", "url": c["url"]}]
    if c.get("source_sha256"):
        b["externalReferences"].append({"type": "source-distribution", "url": c["url"],
                                        "hashes": [{"alg": "SHA-256", "content": c["source_sha256"]}]})
    notes = "Taken: %s Changes: %s" % (c["subset"], c["local_changes"])
    b["pedigree"] = dict({"commits": [{"uid": c["commit"]}]} if c.get("commit") else {}, notes=notes)
    props = [("source", p) for p in c["paths"]] + [("binary", x) for x in c.get("binaries", [])]
    props += [("version-note", c["version_note"])] if c.get("version_note") else []
    props += [("not-shipped", c["not_shipped"])] if c.get("not_shipped") else []
    b["properties"] = [{"name": "tandemcommander:" + k, "value": v} for k, v in props]
    if packages(c):
        b["components"] = [{"type": "library", "bom-ref": "%s/%s" % (c["id"], n), "name": n, "version": v, "purl": npm_purl(n, v)}
                           for n, v in packages(c)]
    return b


def npm_purl(name, version):
    return "pkg:npm/%s@%s" % (name.replace("@", "%40"), version)


def own_licence(version):
    """the licence the packages of this version were offered under: version 2 or later up to 0.8.0 (feature 571)"""
    return "GPL-2.0-or-later" if tuple(int(x) for x in version.split(".")) <= (0, 8, 0) else "GPL-3.0-or-later"


def generate(root, version):
    parts = load(root)["components"]
    bom = {
        "$schema": "http://cyclonedx.org/schema/bom-1.6.schema.json", "bomFormat": "CycloneDX", "specVersion": "1.6",
        "serialNumber": "", "version": 1,
        "metadata": {"component": {
            "type": "application", "bom-ref": "tandemcommander", "name": "Tandem Commander", "version": version,
            "licenses": [{"license": {"id": own_licence(version)}}],
            "externalReferences": [{"type": "website", "url": "https://tandemcommander.org"},
                                   {"type": "vcs", "url": "https://github.com/tandemcommander/tandemcommander"}]}},
        "components": [bom_component(c) for c in parts],
        "dependencies": [{"ref": "tandemcommander", "dependsOn": [c["id"] for c in parts if shipped(c)]}],
    }
    known = [{"id": a["id"], "analysis": {"state": VERDICTS[a["verdict"]], "detail": a["reason"]}, "affects": [{"ref": c["id"]}]}
             for c in parts for a in c.get("assessments", [])]
    if known:
        bom["vulnerabilities"] = known
    bom["serialNumber"] = "urn:uuid:%s" % uuid.uuid5(NAMESPACE, json.dumps(bom, sort_keys=True))
    return (json.dumps(bom, indent=2, ensure_ascii=False) + "\n").encode("utf-8")


# --- cve ------------------------------------------------------------------------------------------------------

def version_key(v):
    """1.10 > 1.9, 1.0.1c > 1.0.1b, 1.0 == 1.0.0, 1.11.1 > 1.11.1-rc2 > 1.11.1-rc1 > 1.11.1-beta3"""
    v = re.split(r"[-_ ]?(rc|alpha|beta|dev|pre)", v.lower(), maxsplit=1)
    key = [(1, int(x), "") if x.isdigit() else (2, 0, x) for x in re.findall(r"\d+|[a-z]+", re.sub(r"-\d+-g[0-9a-f]+$", "", v[0]))]
    while key and key[-1] == (1, 0, ""):
        key.pop()
    if len(v) == 1:
        return key + [(1, 0, "")]
    return key + [(0, ("dev", "alpha", "beta", "pre", "rc").index(v[1]), "")] + [(1, int(x), "") for x in re.findall(r"\d+", v[2])]


def match_applies(m, cpe, version):
    """does a cpeMatch entry of NVD name this version of the product?"""
    f = re.split(r"(?<!\\):", m.get("criteria", ""))
    if not m.get("vulnerable") or len(f) < 7 or (f[2], ":".join(f[3:5]).replace("\\", "")) != ("a", cpe):
        return False
    limits = {k: m[k] for k in ("versionStartIncluding", "versionStartExcluding", "versionEndIncluding", "versionEndExcluding") if k in m}
    if not version or re.fullmatch(r"(?=.*[a-f])[0-9a-f]{7,40}", version):
        return True  # no version, or a commit, has no place in an order of versions: somebody has to look at every entry
    ours = version_key(version)
    if not limits:
        exact = f[5].replace("\\", "") + ("" if f[6] in ("*", "-") else "-" + f[6].replace("\\", ""))
        return f[5] in ("*", "-") or version_key(exact) == ours  # an entry without a version counts: somebody has to look
    return not ("versionStartIncluding" in limits and ours < version_key(limits["versionStartIncluding"])
                or "versionStartExcluding" in limits and ours <= version_key(limits["versionStartExcluding"])
                or "versionEndIncluding" in limits and ours > version_key(limits["versionEndIncluding"])
                or "versionEndExcluding" in limits and ours >= version_key(limits["versionEndExcluding"]))


def nvd_score(cve):
    return max([float(x["cvssData"]["baseScore"]) for group in cve.get("metrics", {}).values() for x in group
                if "baseScore" in x.get("cvssData", {})] or [None], key=lambda s: s or 0.0)


def nvd_findings(answer, cpe, version):
    """[(id, critical, text)] of an answer of NVD for a product"""
    if not isinstance(answer.get("vulnerabilities"), list) or \
            answer.get("totalResults") != len(answer["vulnerabilities"]):
        raise NoAnswer("NVD: the answer for %s is not complete" % cpe)
    if not answer["vulnerabilities"]:  # a wrong name gives the same answer as a part without a fault
        raise NoAnswer("NVD knows nothing about %s - is the name right? A part without entries has a cpe_note instead" % cpe)
    out = []
    for v in answer["vulnerabilities"]:
        cve = v["cve"]
        matches = [m for conf in cve.get("configurations", []) for node in conf.get("nodes", []) for m in node.get("cpeMatch", [])]
        if cve.get("vulnStatus") != "Rejected" and any(match_applies(m, cpe, version) for m in matches):
            score = nvd_score(cve)
            what = next((d["value"] for d in cve.get("descriptions", []) if d.get("lang") == "en"), "")
            # no score yet: treated as critical, so that somebody looks
            out.append((cve["id"], score is None or score >= 9.0, "%s %s" % ("no score" if score is None else score, " ".join(what.split())[:140])))
    return out


def osv_finding(v):
    severity = str(v.get("database_specific", {}).get("severity", "")).upper()
    ids = [v["id"]] + v.get("aliases", [])
    # no severity: treated as critical, so that somebody looks
    return ids, severity in ("", "CRITICAL"), "%s %s" % (severity or "no severity", v.get("summary", "")[:140])


class Net:
    """the databases themselves; NVD takes 5 questions in 30 s without a key"""

    def __init__(self, sleep=time.sleep, tries=3):
        self.sleep, self.tries, self.asked = sleep, tries, 0
        self.key = os.environ.get("NVD_API_KEY")

    def ask(self, url, body=None, headers=None):
        for i in range(self.tries):
            try:
                r = urllib.request.Request(url, data=json.dumps(body).encode() if body is not None else None,
                                           headers={"User-Agent": AGENT, "Content-Type": "application/json", **(headers or {})})
                with urllib.request.urlopen(r, timeout=60) as f:
                    return json.loads(f.read().decode("utf-8"))
            except (OSError, ValueError, http.client.HTTPException) as e:  # the last one: the answer was cut off
                error = e
                if i + 1 < self.tries:
                    self.sleep(10 * (i + 1))
        raise NoAnswer("%s: %s" % (url.split("?")[0], error))

    def nvd(self, cpe):
        if self.asked and not self.key:
            self.sleep(6.2)
        self.asked += 1
        return self.ask(NVD + "?" + urllib.parse.urlencode({"virtualMatchString": "cpe:2.3:a:" + cpe}) + "&noRejected",
                        headers={"apiKey": self.key} if self.key else None)

    def osv(self, queries):
        return self.ask(OSV + "querybatch", {"queries": queries})

    def osv_entry(self, ident):
        return self.ask(OSV + "vulns/" + urllib.parse.quote(ident))


class Stored:
    """answers read from files: nvd_<vendor>_<product>.json, osv.json, osv_<id>.json"""

    def __init__(self, folder):
        self.folder = Path(folder)

    def read(self, name):
        try:
            return json.loads(text_of(self.folder / name))
        except (OSError, ValueError) as e:
            raise NoAnswer("%s: %s" % (name, e))

    def nvd(self, cpe):
        return self.read("nvd_%s.json" % cpe.replace(":", "_"))

    def osv(self, queries):
        return self.read("osv.json")

    def osv_entry(self, ident):
        return self.read("osv_%s.json" % ident)


def purl_query(purl):
    m = re.fullmatch(r"pkg:(\w+)/(.+)@([^@]+)", purl)
    return {"package": {"ecosystem": {"npm": "npm", "nuget": "NuGet"}[m.group(1)], "name": urllib.parse.unquote(m.group(2))},
            "version": m.group(3)}


def cve(parts, net):
    """(lines of the report, number of critical ones nobody assessed, the failures of the databases)"""
    lines, bad, failures, queries = [], 0, [], []

    def add(c, ids, critical, what):
        nonlocal bad
        known = next((a for a in c.get("assessments", []) if a["id"] in ids), None)
        state = "assessed: %s (%s)" % (known["verdict"], known["reason"]) if known else "CRITICAL, NOT ASSESSED" if critical else "below critical"
        bad += critical and not known
        lines.append("%s %s: %s - %s - %s" % (c["name"], c.get("version") or "", ids[0], what, state))

    for c in parts:
        if not shipped(c):
            continue
        for cpe in cpes(c):
            try:
                for ident, critical, what in nvd_findings(net.nvd(cpe), cpe, c.get("cpe_version") or c["version"]):
                    add(c, [ident], critical, what)
            except (NoAnswer, KeyError, TypeError, AttributeError) as e:
                failures.append("%s: NVD gave no answer that can be used about %s: %s" % (c["name"], cpe, e))
        queries += [(c, purl_query(p)) for p in sorted({npm_purl(*x) for x in packages(c)} | ({c["purl"]} if c.get("purl") else set()))]
    if queries:
        try:
            results = net.osv([q for _, q in queries])["results"]
            if len(results) != len(queries):
                raise NoAnswer("%d answers to %d questions" % (len(results), len(queries)))
            for (c, _), r in zip(queries, results):
                if r.get("next_page_token"):
                    raise NoAnswer("the answer is not complete")
                for v in r.get("vulns") or []:
                    add(c, *osv_finding(net.osv_entry(v["id"])))
        except (NoAnswer, KeyError, TypeError, AttributeError) as e:
            failures.append("packages: OSV gave no answer that can be used: %s" % e)
    return lines, bad, failures


# --- commands -------------------------------------------------------------------------------------------------

def main(argv=None):
    if argv is None:
        argv = sys.argv[1:]
    if not argv or "--help" in argv or "-h" in argv:
        print(__doc__)
        return 0 if argv else 2
    ap = argparse.ArgumentParser(add_help=False)
    ap.add_argument("command", choices=("check", "generate", "verify", "cve"))
    ap.add_argument("file", nargs="?")
    for o in ("--version", "--out", "--tree", "--report", "--answers"):
        ap.add_argument(o)
    ap.add_argument("--root", type=Path, default=ROOT)
    a = ap.parse_intermixed_args(argv)  # before Python 3.13 parse_args refuses the file after an option
    if a.command in ("generate", "verify"):
        target = a.out if a.command == "generate" else a.file
        if not re.fullmatch(r"\d+\.\d+\.\d+", a.version or "") or not target:
            print("give --version X.Y.Z and the file; see --help")
            return 2
        findings = check(a.root)
        if findings:
            print(*findings, "sbom: the list is not in order, no SBOM can be made from it", sep="\n")
            return 1
        data = generate(a.root, a.version)
        if a.command == "generate":
            Path(target).write_bytes(data)
            print("sbom: %s, %d parts" % (target, len(load(a.root)["components"])))
            return 0
        same = Path(target).is_file() and Path(target).read_bytes() == data
        print("sbom: %s %s" % (target, "is the SBOM of %s" % a.version if same else "is not what generate makes for %s - make it again" % a.version))
        return 0 if same else 1
    if a.command == "check":
        findings = check(a.root, Path(a.tree) if a.tree else None)
        print(*findings, sep="\n", end="\n" if findings else "")
        print("sbom check TOTAL: %d (feature 560)" % len(findings))
        return 1 if findings else 0
    parts = load(a.root)["components"]
    lines, bad, failures = cve(parts, Stored(a.answers) if a.answers else Net())
    asked = [c for c in parts if shipped(c)]
    lines = ["Known vulnerabilities of the shipped third-party parts (tools/sbom, feature 560)", ""] + (lines or ["none"]) + [""]
    lines += ["Not asked: %s - %s" % (c["name"], c["cpe_note"]) for c in asked if not c.get("cpe") and not c.get("purl") and not packages(c)]
    lines += failures
    lines += ["%d parts, %d critical without an assessment, %d not answered" % (len(asked), bad, len(failures))]
    text = "\n".join(lines) + "\n"
    print(text, end="")
    if a.report:
        Path(a.report).write_text(text, encoding="utf-8", newline="\n")
    return 1 if bad else 3 if failures else 0


if __name__ == "__main__":
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.exit(main())
