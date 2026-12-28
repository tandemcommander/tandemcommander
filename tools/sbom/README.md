# Third-party parts, SBOM, known vulnerabilities (feature 560)

`components.json` is the one list of the code of others in this repository: name, version, licence, origin, what of it we use, our changes, the
binaries that hold it. `sbom.py` (`--help`) works with it:

| Command | When | What it does |
|---|---|---|
| `check` | every `build.cmd` | the list against the sources: the version in the vendored header, the folders, the section and version in `doc/third_party.txt`, no vendored folder or licence file without an entry; with `--tree` (full Release build) also the shipped files |
| `generate` | `build.cmd dist` | `setup\output\tandemcommander-<x.y.z>-sbom.cdx.json` (CycloneDX 1.6), attached to the release; the same list and version give the same bytes |
| `verify`, `release.py artifacts` | before publishing | the file is the one this list makes for this version |
| `cve` | the workflow *Known vulnerabilities*: every Monday, on a change here, by hand | asks NVD (by product, versions compared here) and OSV (npm and NuGet packages) |

Tests: `python tools/sbom/test_sbom.py` (offline, stored answers in `fixtures/`).

## A dependency was updated

Change `version` (and `commit`, `source_sha256`, `packages`, when the entry has them), the section in `doc/third_party.txt`, and remove assessments
that the new version makes needless. `check` finds a forgotten one of the first two.

## A new part

Add an entry; the neighbours show the fields. It needs either `cpe` (`vendor:product` of NVD; look it up at <https://nvd.nist.gov/products/cpe/search>)
and / or `purl` (npm, NuGet), or a `cpe_note` that says why no database can be asked. `version_source` names the file and pattern the version is read
from. Without a version, `version_note` says why. Not shipped: `"shipped": false` and `not_shipped` with the reason.

`cpe` can be a list: NVD files the entries of one program under several names (UnZip: `info-zip:unzip` and `unzip_project:unzip`). Search for all of
them. What the check cannot see: an entry NVD has not analysed yet names no product, it appears here only after that.

## The workflow is red

- *CRITICAL, NOT ASSESSED*: read the entry, then the code. Is the function in our subset, can a user's file or server reach it, have we the
  correction already? Concerned: correct it (update or patch). Not concerned, or corrected here: an assessment in the entry of the part -
  `{"id": "CVE-...", "verdict": "not-affected" | "fixed-here", "reason": "...", "date": "YYYY-MM-DD"}`. The reason names the function or file, so
  that the next reader can check it. It is published in the SBOM.
- An entry without a score counts as critical, and so does every entry of a part without a version or with a commit for a version: somebody looks once
  and writes the assessment.
- *not answered*: the database did not answer after several tries. Run it again; it is never "nothing found". The same is said when NVD has no entry
  at all under a name: a wrong name looks the same. Correct the name, or write a `cpe_note` when the part really has no entries.
- Lower entries are listed, they do not make it red.

`cve` sends product and package names only. An `NVD_API_KEY` in the environment makes it faster; it is not needed.
