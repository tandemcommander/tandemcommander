# Data model - 441-installer-licence-texts

## Licence file set

| Installed / packed name | Source in the repository |
|---|---|
| `LICENSE.txt` | `LICENSE` (GPL 2) |
| `doc\third_party.txt` | `doc/third_party.txt` |
| `doc\license\<n>.txt` for every `*.txt` of `doc/license/` (today: bsd3, gpl, gpl3, mit, zlib) | `doc/license/<n>.txt` |
| `doc\license\license_lgpl21.txt` | `src/plugins/7zip/7za/DOC/copying.txt` (GNU LGPL 2.1) |
| `doc\license\7zip_license.txt` | `src/plugins/7zip/7za/DOC/License.txt` (7-Zip, unRAR restriction) |

Rules: names relative to the installation folder (installer) or to the ZIP's top folder (portable);
contents byte-equal to the source; the same set in both packages; every source must exist or the package
is not produced.
