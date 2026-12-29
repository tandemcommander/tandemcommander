"""Feature 568: takes the findings in third-party code out of the results of CodeQL.

CodeQL analyzes everything the build compiles; for a language that is built its 'paths-ignore' has no effect.
A finding is left out when the place it is reported at lies in one of the FOREIGN folders or outside of the
repository (headers of Windows and Visual Studio). A finding without a place stays. Old code that was taken over
and changed here (src/plugins/zip, src/salinflt.cpp, src/common/regexp.cpp, ...) is ours and stays too.

Prints numbers only: the log of a run on GitHub is public, the findings are not.

Usage: python tools/codeql/filter_sarif.py <folder with *.sarif> <output folder>
Exit code 0 when the files were written, 1 when there is nothing to read or a file is not a CodeQL result.
"""

import json
import sys
from pathlib import Path
from urllib.parse import unquote

# Kept as their authors publish them; their known vulnerabilities are watched by vulnerabilities.yml.
FOREIGN = (
    "src/common/dep",
    "src/plugins/7zip/7za",
    "src/plugins/checksum/tomcrypt",
    "src/plugins/pictview/exif/libexif",
    "src/plugins/pictview/exif/libjpeg",
    "src/plugins/portables/wtl",
    "src/plugins/unchm/chmlib",
)


def path_of(result):
    """The path a finding is reported at, None when it has none."""
    for location in result.get("locations") or []:
        uri = location.get("physicalLocation", {}).get("artifactLocation", {}).get("uri")
        if uri:
            return unquote(uri).replace("\\", "/")
    return None


def is_own(result):
    path = path_of(result)
    if path is None:
        return True
    path = path.lower()
    if path.startswith(("/", "../")) or ":" in path:  # absolute, file:///..., C:/...
        return False
    return not any(path.startswith(folder.lower() + "/") for folder in FOREIGN)


def filter_sarif(sarif):
    """Removes the foreign findings from a parsed SARIF file; returns (kept, left out)."""
    kept = dropped = 0
    if not sarif.get("runs"):
        raise ValueError("no run in the file")
    for run in sarif["runs"]:
        if run.get("results") is None:
            raise ValueError("a run without a list of results")
        own = [r for r in run["results"] if is_own(r)]
        dropped += len(run["results"]) - len(own)
        kept += len(own)
        run["results"] = own
    return kept, dropped


def main(argv):
    if len(argv) != 2 or argv[0] in ("-h", "--help"):
        print(__doc__)
        return 0 if argv and argv[0] in ("-h", "--help") else 1
    source, target = Path(argv[0]), Path(argv[1])
    files = sorted(source.glob("*.sarif"))
    if not files:
        print("error: no .sarif file to read", file=sys.stderr)
        return 1
    target.mkdir(parents=True, exist_ok=True)
    for file in files:
        try:
            sarif = json.loads(file.read_text(encoding="utf-8"))
            kept, dropped = filter_sarif(sarif)
        except (ValueError, AttributeError, TypeError) as e:
            print(f"error: {file.name}: {type(e).__name__}, not a result of CodeQL", file=sys.stderr)
            return 1
        (target / file.name).write_text(json.dumps(sarif), encoding="utf-8")
        print(f"{file.name}: {kept} finding(s) in our code, {dropped} left out (third-party code, system headers)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
