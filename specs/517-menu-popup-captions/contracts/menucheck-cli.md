# Contract - `python -m translate.menucheck` (feature 517)

Run from `tools/` (like `translate.merge`).

```text
python -m translate.menucheck [--templates DIR] [--translations DIR] [--module NAME]... [--language FOLDER]...
```

- `--templates`: folder of English `<module>.slt` templates (default
  `build/tandemcommander/translator/templates`).
- `--translations`: root holding `<language>/<module>.slt` (default the repository's `translations/`;
  a folder of `.slt` files exported from built `.slg` modules works the same way).
- `--module`: restrict to modules (repeatable; default every enabled module).
- `--language`: restrict to language folders (repeatable; default every folder present under the root,
  registered or not - also the disabled languages).

Rule: within one `[MENU n]` section, two popup rows (id 0) whose translated captions are equal and
whose English captions differ - both compared without the accelerator `&` (`&&` stays a literal `&`),
case-insensitively and stripped - are a finding. A translated popup is paired with the template's
popup of the same key (`#popup:<anchor>:<rank>`, `section_slots` of `match.py`), never by position; a
translated popup without a template popup of that key, or a MENU section the template does not have,
is stale (not yet merged, e.g. a disabled language) and is not a finding. A file that cannot be read
or parsed is a finding (`unreadable`). The build (`build_langs.ps1`) passes `--language` for each
language it builds, so a disabled language never merged after a menu change cannot fail the build;
run without `--language` to check every folder.

Output: one line per finding `<language>/<module> [MENU n]: "<text>" for "<english a>" and "<english b>"`,
then `menucheck: <n> finding(s) in <files> file(s)`.

Exit: 0 no findings; 1 findings; 2 a template or the translations root is missing for a module in scope
(never a pass).

Library: `repeated_popup_captions(template_section, translated_section) -> list[str]` is the one rule,
used by `translate.merge` (findings are reported, the run exits 1 after writing) and by
`src/vcxproj/build_langs.ps1` (through the CLI; the build fails).
