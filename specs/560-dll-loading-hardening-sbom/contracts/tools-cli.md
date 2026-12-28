# Contract: tools

| Command | Exit |
|---|---|
| `python tools/check_dll_loads.py [--root DIR]` | 0 clean, 1 findings; last line `check_dll_loads TOTAL: n` |
| `python tools/check_binary_hardening.py <Release tree> [--list]` | 0 clean, 1 findings (file and protection), 2 no tree / no file |
| `python tools/sbom/sbom.py check [--tree DIR]` | the list against the sources (and a Release tree); offline, on every build |
| `python tools/sbom/sbom.py generate --version X.Y.Z --out FILE` | the CycloneDX 1.6 file |
| `python tools/sbom/sbom.py verify --version X.Y.Z FILE` | 0 when FILE is what `generate` makes |
| `python tools/sbom/sbom.py cve [--report FILE]` | asks NVD and OSV; 0 no unassessed critical one, 1 found, 3 a source could not be asked |

Release file: `setup/output/tandemcommander-<x.y.z>-sbom.cdx.json`, the third file of a release.
