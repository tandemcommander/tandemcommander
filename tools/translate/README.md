# `tools/translate` — offline translation tooling

Produces the translation source that `src\vcxproj\build_langs.cmd` turns into
shipped `.slg` language modules.

**This package is never invoked by the build.** It is hand-run by a maintainer,
like `tools/brand/gen_icons.py`. Its output is committed to `translations/` and
the build consumes it as ordinary source. That is what keeps `build.cmd` offline
and reproducible (spec FR-023, FR-024).

Full workflow: `specs/038-translations-build-integration/quickstart.md`.

---

## Install

```bat
pip install -e tools
set ANTHROPIC_API_KEY=sk-ant-...     :: stage 2 only
```

`ant auth login` works too — the SDK picks up the profile automatically.

---

## The three stages

```
                 build.cmd full
                       │
                       ▼
  ┌──────────────────────────────────────────┐
  │ 1. english.slg  ──►  template .slt       │   build_langs.cmd --export-templates
  └──────────────────────────────────────────┘   (not committed)
                       │
                       ▼
  ┌──────────────────────────────────────────┐
  │ 2. template + legacy + machine           │   python -m translate.merge
  │      ──►  translations/<lang>/<mod>.slt  │   (COMMITTED)
  └──────────────────────────────────────────┘
                       │
                       ▼
  ┌──────────────────────────────────────────┐
  │ 3. english.slg + .slt  ──►  <lang>.slg   │   build_langs.cmd
  └──────────────────────────────────────────┘   (shipped)
```

Only stage 3 runs on every build.

---

## Modules

| Module | Purpose |
|---|---|
| `config.py` | Reads `translations/languages.cfg` and `plugins.cfg`; enumerates the (module × language) matrix. `load_languages()` returns **enabled languages only** unless asked otherwise — see the language policy below |
| `slt.py` | `.slt` reader/writer with byte-exact round-trip; `--verify` mode |
| `rebrand.py` | Predecessor product/vendor names and legacy URLs → Tandem Commander identity |
| `validate.py` | Placeholder / accelerator / shortcut-label / plural / file-filter preservation checks; an address, a command-line option, `Connect to:` and the `;` of a comment line stay as in English (feature 549) |
| `translate.py` | Anthropic Batches API driver (`claude-opus-5`) |
| `match.py` | Entry identity: which template entry a legacy translation belongs to (see *Entry identity* below) |
| `merge.py` | Orchestrates: template + legacy + machine → committed `.slt` |
| `style.py` | The writing habits of the people who translated a language (colon, quotes, brackets, `ё`, apostrophe), applied to every translated row of a merge (feature 549) |
| `fit.py` | Lays the dialogs out after the measured width of their texts (feature 549, see *Room for the texts*) |
| `menukeys.py` | Access keys that stand twice in a menu, a window of the Git Client or a message box the code builds from strings: it reads the arrays `MENU_TEMPLATE_ITEM` and the calls that add an item; `python -m translate.menukeys --free` names the free letters (feature 549) |
| `runtime_texts.py`, `.tsv` | The texts the program writes into the controls of a dialog while it runs, for `fit.py` (feature 549) |
| `relayout.py` | Refreshes only the geometry of committed files from the templates (`--module <name> --language <folder>`) |
| `menucheck.py` | Fails when a translated menu gives two popups one caption whose English differs (feature 517) |

---

## The language policy (feature 039)

Each `[language]` section in `translations/languages.cfg` carries
`enabled = on|off`. A language switched `off` is not built and not shipped;
its committed `.slt` files and `.origin` sidecars are never touched, so
re-enabling it costs nothing.

These tools honour that policy:

| Tool | Default | Opt-in for a disabled language | Why |
|---|---|---|---|
| `merge` | enabled only | `--language <folder>` | it spends DeepL characters — translating a language that will not ship is waste |
| `rebrand` | **all languages** | *(it is the opt-in)* | it spends nothing and is a correctness sweep; missed brand residue would surface the moment a language is re-enabled |
| `config` (printer) | **all languages** | *(it is the opt-in)* | its job is to show the policy, not act on it |
| `build_langs.cmd` | enabled only | none — it errors instead | it is a build tool; the policy stage would delete the result anyway |

Naming a disabled language *is* the opt-in — there is no extra flag — and it
is never silent:

```bat
python -m translate.merge --all                    :: every enabled language
python -m translate.merge --language ukrainian     :: one language (a disabled one: prints a notice, then processes it)
```

In code, `load_languages(include_disabled=True)` returns the whole registry.
The default is the safe one deliberately: a tool that forgets about the
policy fails *closed* rather than quietly spending budget.

Modules compose the same way: `--exclude-module <name>` (repeatable) drops a
module from any run — including `--all` — while the remaining modules keep
their cross-module deduplication of identical `(context, text)` pairs.

---

## Commands

```bat
:: Inspect the whole registry and what ships
python -m translate.config

:: Verify the .slt reader/writer round-trips every committed file byte-for-byte
python -m translate.slt --verify

:: Preview what merging would change (no API calls, no writes)
python -m translate.merge --dry-run

:: Fill gaps for everything
python -m translate.merge --all

:: Scope to one language or one module
python -m translate.merge --language ukrainian
python -m translate.merge --module sftp

:: Re-translate every machine-provenance entry with the current context
:: descriptions (feature 055); human and skip entries are untouched.
:: --exclude-module keeps a module out while preserving cross-module
:: dedup for the rest (sftp was already context-translated in 051).
python -m translate.merge --all --redo-machine --exclude-module sftp

:: Check that no translated menu repeats a popup caption whose English differs
:: (feature 517; every language folder, also disabled ones; exit 1 = findings,
:: 2 = a template missing). build_langs.cmd runs it on every build of the
:: language modules, with templates it exports itself.
python -m translate.menucheck --templates <templates dir>
```

---

## Chinese access keys, journal, pins (feature 549)

- **Chinese access keys** stand in brackets behind the text, before a colon or
  dots: `文件(&F)`, `名称(&N):`. DeepL gets the text without the key, the tools put
  it back and part keys that stand twice in a dialog
  (`specs/549-chinese-russian-ukrainian-on/contracts/chinese-access-keys.md`).
  A key before a Chinese letter cannot be typed.
- **`--journal FILE`** keeps every answer of DeepL as a JSON line. A run that
  breaks (HTTP 429, a lost connection) is repeated with the same file and pays
  only for the rest.
- **A pin** in `translations/ui-overrides.json` is keyed by the symbol or by
  `#<English text>`; the symbol wins. A pin of a text (`IDS_...`) is not used for a
  dialog control that happens to carry the same number and another text.
- **Plural texts** (`{!}...`) are always pins: DeepL cannot write their syntax.
  Russian and Ukrainian need three forms, `{один|1|два|4|пять}`
  (`specs/549-chinese-russian-ukrainian-on/contracts/plural-rule.md`).
- The forms of a plural text (`{!}%d Verzeichni{sse|0|s|1|sse}`) are often only the
  ends of words, so nobody sees a wrong one in the file. `plural.py` makes the
  sentence as the program does; the checks refuse a text the program cannot read;
  `plural_words.tsv` holds the words that were read, and
  `python tools/test_translate_fit.py` names a new one: read its sentence for
  1, 2 and 5, then add it.

## Room for the texts

The merge starts from the English geometry and measures each text with GDI in
the fonts and at the scalings Windows uses (Chinese also in SimSun, the font of a
Chinese Windows); then labels grow, the fields behind them move as one column,
what stood behind a field stays behind it, two controls on one place (one shown
instead of the other) leave each other alone, a button with an arrow keeps room
for it, notes grow downwards and a window of its own gets up to a quarter wider
(what reaches to its right side follows, and a field in front of a button that
follows gets the room, so no gap opens between them);
a page of a property sheet keeps its size. A text the program writes into a
control at run time is measured when it has its row in `runtime_texts.tsv`.
(`module:IDS_X` there is a text of another module, such as the description of a
plug-in in the *Plugins manager*.)
`python tools/test_translate_fit.py` fails for a call that names the control
(`SetDlgItemText*(dlg, IDC_X, …)`, `SetWindowText*(GetDlgItem(dlg, IDC_X), …)`,
`WM_SETTEXT`, `CStaticText`) when the control has no row, or when the string the
call names is not in it. Which texts a variable holds, and a control named by a
variable (`IDE_LEFTENC + f`, a stored window handle), nobody finds but a person:
look when you write such a call. What still does not fit needs a
shorter text (a pin). `specs/549-chinese-russian-ukrainian-on/probe/layout549.py`
measures the built modules and must report 0 for every language. Off Windows
nothing can be measured: the older widening (`layout.py`) estimates the width
from the number of letters.

---

## Entry identity

The merge carries a translation over by identity, never by position
(`match.py`; feature 517 for the popup and string rules):

| Row | Identity | `.origin` key |
|---|---|---|
| dialog caption | the dialog | `DIALOG:<n>:#caption` |
| dialog control | control id | `DIALOG:<n>:<id>` |
| menu command | command id | `MENU:<n>:<id>` |
| menu popup (id 0) | anchor + rank | `MENU:<n>:#popup:<anchor>:<rank>` |
| string | string id (the bundle ordinal `n` is ignored) | `STRINGTABLE:<n>:<id>` |

- A popup's *anchor* is the id of the first command row after it (`end` if
  none); its *rank* separates popups with the same anchor (an outer popup and
  the submenu it opens with). Before 517 every popup was keyed `0`, so every
  popup of a menu received the last popup's caption (66 menus).
- A popup's caption is carried only when its shape agrees with the legacy
  popup of that key: as many popups share the anchor, one popup's commands
  (up to the next popup) contain the other's, and no command came from or
  went to another popup. A popup moved, nested, or whose commands moved
  between popups becomes a gap - translated again rather than given another
  popup's caption (a command added or removed keeps it). A `.origin` from before 517 kept one
  `MENU:<n>:0` key; it is applied to the last popup of the section only.
- `python -m translate.menucheck` (and the build) fails when a translated
  menu gives popups with different English one caption; it pairs popups by
  key, and a popup the template does not have (a stale, disabled language)
  is not a finding.
- `[STRINGTABLE n]` numbers bundles by ordinal, so removing a whole 16-id
  bundle renumbers every later one. A string is matched by its id, and its
  provenance is read under the key the legacy row had - no re-key is needed
  (before 517, 084 had to re-key the committed files by hand).

---

## Why `.slt` files are regenerated, never hand-edited

`CData::ImportTextArchive` (`src/translator/trldata.cpp:2301`) walks the
module's parsed resources in array order and requires the file to line up
**positionally**:

```cpp
for (i = 0; i < DlgData.Count; i++) {
    ret &= ITACheckSection(buff, lineNumber, L"DIALOG", dialog->ID);
    for (int j = 0; j < dialog->Controls.Count; j++) { ... }
}
```

One extra, missing, or reordered row and the **entire import is rejected**. This
is why the repository's Salamander-4.0-era `.slt` files cannot be used directly,
and why stage 1 exists: the template establishes the correct structure, and the
merge only ever replaces quoted text (and, where a translation overflows, control
geometry).

Editing a committed `.slt` by hand is fine for a text or width fix. Adding or
removing rows is not.

---

## Provenance

Each `.slt` has a sibling `<module>.origin` recording, per entry, whether the
text is `human`, `machine`, or `english_fallback`. The `.slt` grammar is fixed by
the C++ parser and has no comment syntax, so provenance cannot live inside the
file itself. The sidecar is what lets a translator find exactly the
machine-produced text to review.
