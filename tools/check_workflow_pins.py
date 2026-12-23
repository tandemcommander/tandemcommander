"""Feature 535: every outside action of the GitHub workflows is pinned to one commit.

A tag or a branch can be moved to other code after it was reviewed. In .github/workflows and
.github/actions (*.yml, *.yaml) every 'uses:' must therefore read

    uses: owner/repository@<40 hex digits> # <version>

(a docker:// image needs @sha256:<64 hex digits>; an action of this repository, ./.github/actions/...,
has nothing to pin and is checked itself), and every step with actions/checkout must state
'persist-credentials: false' below 'with:', so that later steps do not find the token in the clone.
'uses' written in another form (flow mapping, value on the next line) and keys that can hide one
('? key', '*alias :', a quoted key with an escape) are refused, because this check could not read them. build.cmd runs it on every build;
.github/dependabot.yml proposes newer commits.

Usage: python tools/check_workflow_pins.py [--help]
Exit code 0 when everything is pinned, 1 with one line per finding otherwise.
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FOLDERS = (".github/workflows", ".github/actions")

USES = re.compile(r"""^\s*(?:-\s+)?uses:\s+(?P<q>["']?)(?P<ref>[^\s"'#]+)(?P=q)(?:\s+#\s*(?P<note>\S.*))?\s*$""")
ANY_USES = re.compile(r"""(?:^|[\s{,\-"'])uses["']?\s*:""")
HIDDEN_KEY = re.compile(r"""^\s*(?:-\s+)*(?:[{,]?\s*\?(?:\s|$)|\*[^\s:]+\s*:(?:\s|$))|"[^"]*\\[^"]*"\s*:(?:\s|$)""")
ACTION = re.compile(r"^[\w.-]+/[\w./-]+@[0-9a-f]{40}$")
DOCKER = re.compile(r"^docker://\S+@sha256:[0-9a-f]{64}$")
NO_CREDENTIALS = re.compile(r"^\s*persist-credentials:\s+(?:false|'false'|\"false\")\s*(?:#.*)?$")


def indent(line):
    return len(line) - len(line.lstrip(" "))


def step_of(lines, i):
    """The lines of the step (list item) that holds line i."""
    first = i
    while first > 0 and not (lines[first].lstrip().startswith("- ") and
                             (first == i or indent(lines[first]) < indent(lines[i]))):
        first -= 1
    level = indent(lines[first])
    last = first + 1
    while last < len(lines) and (not lines[last].strip() or indent(lines[last]) > level):
        last += 1
    return lines[first:last]


def drops_token(step):
    """TRUE when the step's 'with:' holds 'persist-credentials: false'."""
    level = child = None
    for line in step:
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        if level is not None and indent(line) > level:
            child = indent(line) if child is None else child
            if indent(line) == child and NO_CREDENTIALS.match(line):  # deeper: the text of another value
                return True
            continue
        level = indent(line) if re.match(r"^\s*with:\s*(?:#.*)?$", line) else None
        child = None
    return False


def check_text(rel, text):
    """(findings, number of 'uses:') of one file."""
    found = []
    count = 0
    lines = text.splitlines()
    for i, line in enumerate(lines):
        if line.lstrip().startswith("#"):
            continue
        if HIDDEN_KEY.search(line):
            found.append("%s:%d: a key in a form that can hide 'uses': %s" % (rel, i + 1, line.strip()))
        m = USES.match(line)
        if not m:
            if ANY_USES.search(line):
                count += 1
                found.append("%s:%d: 'uses' in a form this check cannot read: %s" % (rel, i + 1, line.strip()))
            continue
        count += 1
        ref = m.group("ref")
        if ref.startswith("./"):
            if not ref.startswith("./.github/actions/") or ".." in ref:
                found.append("%s:%d: %s is outside .github/actions, which this check reads" % (rel, i + 1, ref))
            continue
        if not ACTION.match(ref) and not DOCKER.match(ref):
            found.append("%s:%d: %s is not pinned to a commit" % (rel, i + 1, ref))
        elif not m.group("note"):
            found.append("%s:%d: %s has no '# <version>' behind the commit" % (rel, i + 1, ref))
        if ref.lower().startswith("actions/checkout@") and not drops_token(step_of(lines, i)):
            found.append("%s:%d: the checkout keeps the token - add 'persist-credentials: false'" % (rel, i + 1))
    return found, count


def check(root):
    """(findings, number of 'uses:') of all workflow files below 'root'."""
    found = []
    count = 0
    for folder in FOLDERS:
        for path, _, names in os.walk(os.path.join(root, *folder.split("/"))):
            for name in sorted(names):
                if not name.lower().endswith((".yml", ".yaml")):
                    continue
                full = os.path.join(path, name)
                with open(full, encoding="utf-8-sig") as f:
                    more, n = check_text(os.path.relpath(full, root).replace("\\", "/"), f.read())
                found += more
                count += n
    if count == 0:
        found.append("no 'uses:' found below .github - the check reads the wrong folder")
    return found, count


def main(argv):
    if len(argv) > 1 and argv[1] in ("--help", "-h", "/?"):
        print(__doc__.strip())
        return 0
    found, count = check(ROOT)
    for x in found:
        print(x)
    print("check_workflow_pins: %s" % ("OK (%d actions pinned)" % count if not found else "%d finding(s)" % len(found)))
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
