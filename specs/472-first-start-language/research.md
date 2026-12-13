# Research - 472 first start language

## R-01 Where the selector comes from

- Decision: change only the start-up call site (`WinMainBody`, `src/salamdr1.cpp`, label
  `FIND_NEW_SLG_FILE`): when `Configuration.SLGName` is empty, take
  `GetPreferredLanguageIndex(NULL, FALSE)` (never -1 while a module exists) instead of the exact-only
  call and `slgDialog.Execute()`.
- Rationale: the selector is opened from exactly three places - start-up (`hParent == NULL`),
  the configuration's Languages page (`dialogs4.cpp`, `HWindow`), and a plug-in's alternative
  language (`plugins1.cpp`). Only the first blocks a start; the other two are user actions.
- Alternatives: keep the selector but pre-select English and add a timeout - still a window on
  every logon of a non-persistent profile; rejected.

## R-02 The order of the automatic choice

- Decision: exact UI language → same primary language → `english.slg` → the first installed
  module. This is the order `GetPreferredLanguageIndex(..., FALSE)` already used to pre-select the
  selector's row.
- Rationale: the item says "starts in English"; a primary-language match (de-AT → German) was
  already taken silently before, so it stays (no change for those users).
- Alternatives: English always when no exact match - would change German (Austria) users from
  German to English; rejected (constitution II).

## R-03 The remembered module that is gone

- Decision: keep the "File ... was not found or is not valid language file" box; afterwards the
  automatic choice instead of the selector.
- Rationale: conservative; the box is existing behaviour the item does not name. In a Debug build
  a first box from `HANDLES` ("Zadaný modul nebyl nalezen" / "The specified module could not be
  found") precedes it - Debug-only diagnostics, measured at HEAD.

## R-04 The probe seam

- Decision: Debug-only `TC_PROBE_UI_LANGUAGE=<LANGID in hex, 1-4 digits>` read where the UI
  language is taken for the choice; malformed or 0 = ignored. Pattern of `TC_PROBE_POLICIES_KEY`
  (feature 445, `src/salamdr5.cpp`).
- Rationale: a standard user's UI language cannot be changed without signing out; the probe must
  also cover languages the machine does not have.

## R-05 The machine default language (deviation)

- Decision: not built here; Inbox item depending on `enterprise-decide-policy-root-and-semantics`.
- Rationale: architecture/13 §5.1 and §13 decision 3 - the policy root is a permanent identity the
  maintainer has not decided; an HKLM preference location is registry layout (stop-rules §1). An
  option for that item: read `config.reg`'s `Language` before the choice (it is imported only
  after the language module is loaded, because the import itself shows localized messages).

## R-06 Probe edition

- Decision: the probe runs the portable Debug edition (copies under `%TEMP%`, their own
  `settings\tandemcommander.reg`) when an installed copy runs; HKCU is only compared before/after.
- Rationale: the maintainer's installed copy ran during the run (pid 2488); the installed-edition
  probe deletes and restores the shared key and refuses while any copy runs. The language choice
  code is the same in both editions (`#ifdef TC_PORTABLE` does not touch it). The Debug portable
  build has only `english.slg`; the probe copies the language modules of the Debug build
  (`-LangDir build\tandemcommander\Debug_x64\lang`) - same tree, same version.
