# Data model - 456

- **Licence file** - `doc/license/<name>.txt`; byte-equal to its source (SPDX text, vendored file or
  generator output); carried by both packages through `licence_files()`.
- **Notice entry** - a `=== <name> ===` section of `doc/third_party.txt`: part, user, licence,
  copyright lines, reference to a licence file.
- **Code Viewer notice block** - `Files:` (one or more shipped assets), `Licence:`, `Source:`, verbatim
  text; key = the upstream block; every shipped asset maps to exactly one block.
- **Manual licence text** - `tools/codeview/manual-licence-texts.json`: `{name: {url, spdx, text}}` for
  the assets the upstream NOTICE lacks (the 9 TextMate-permissive grammars).
- **Engine record** - `Engine-SHA256` header line; equal to the SHA-256 of the WebAssembly module in
  `engine.js`.
