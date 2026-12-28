# Data model

`tools/sbom/components.json`: `{"schema": 1, "components": [...], "vendored_roots": [...]}`

| Field of a component | |
|---|---|
| `id` | unique, lower-case |
| `name`, `licence` (SPDX expression, or `LicenseRef-*`), `url` | required |
| `version` | text, or `null` with `version_note` (why there is none) |
| `version_source` | `{file, pattern}`: where the source says it; compared on every build |
| `paths` | folders / files of the repository that belong to it |
| `subset`, `local_changes` | texts; "none" when none |
| `binaries` | shipped files that contain it (`*` patterns); empty = `shipped: false` with `not_shipped` = the reason |
| `notice` | heading in `doc/third_party.txt` |
| `cpe` | `vendor:product` for NVD, or `null` with `cpe_note` |
| `purl` | package address, e.g. `pkg:npm/shiki@4.4.3` |
| `commit`, `source_sha256` | origin, where known |
| `assessments` | list of `{id, verdict: not-affected / fixed-here, reason, date}` |

Rules: a folder below a `vendored_roots` entry that belongs to no component is an error; every heading of `doc/third_party.txt` belongs to a component
or is listed as not a component; `shipped` binaries exist in the Release tree (checked when a tree is given).
