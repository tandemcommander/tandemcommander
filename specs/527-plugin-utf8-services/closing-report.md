# Closing report - 527-plugin-utf8-services

Backlog item: plugin-ansi-services-interface-decision - Plug-in services get UTF-8 or wide variants beside the code-page ones
Outcome: closed

## What changed

- Plug-in interface **112**: a UTF-8 or UTF-16 variant of each service of the item, appended (`contracts/plugin-api-112.md`). Places that keep
  one form have their reason in the contract and in `service-encodings.tsv`.
- The old services keep their place, signature and answers.
- The plug-ins of the tree use the new services: shipped, switched off and sample ones.
- Names of conversion tables saved by older versions are still recognised.
- SDK headers (`// encoding:`), `architecture/06` and the migration guide state the encodings.
- `tools/check_plugin_services.py`, run by `build.cmd`, refuses a call of a replaced service.
- Registry Editor takes files, folders and an external editor as long as Windows does (it counted UTF-8 bytes).

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Plug-ins showed `?` or broken letters in sizes, times, counts and error texts, and could be given another folder than the one
  picked** (feature 527): the program handed these texts to plug-ins in the system code page. The plug-ins now get them whole, in
  any language. Registry Editor exports into folders with long names in any script. Plug-ins built for older versions work as before
  (plug-in interface 112). Limit: titles of some plug-in dialogs, their buttons and the names of panel columns are still limited to the
  letters of the system code page.

## Measurements (before / after, commands)

| What | Before | After |
|---|---|---|
| `gui527_probe.ps1`, languages with letters outside the code page | 4 FAIL (`probe/before/gui_base.txt`) | 32 PASS, 0 FAIL (`probe/result_gui_after.txt`) |
| `svcold.spl`, built before the change, in en / cs / patched en | recorded answers | 0 different of 654 lines and 41 module texts, each |
| `svcnew.spl`, the new services | - | 498 texts, 358 outside the code page, 0 wrong |

The Registry Editor rows (REGLEN) were added in the reviews; they fail on the builds before each fix.

## Checks

- `build.cmd`, `build.cmd portable`: BUILD SUCCEEDED. Release was not built.
- `saltests`: 663,102 checks, 0 failed.
- `check_encoding.py --strict` TOTAL 0; `check_plugin_services.py` 0 findings in 1599 files, with a negative control.
- The switched-off plug-ins were compiled one by one; they were not run.
- FTP case again in passive mode: 4 PASS, no listening socket seen.
- No UI string changed: no `.slt` refresh.
- **Not driven:** see `fix-log.md`, *NOT DRIVEN* (SFTP menu, disk-change messages of ZIP and UnCAB, PictView's message, the clipboard, the
  system's own file dialogs).

## Reviews (findings and what was done)

The contract was reviewed before any code (2 MUST, worked in). The whole feature: round 1 one MUST (Registry Editor's 259-byte limit), round 2
one MUST (a stale long value read first), both fixed; round 3 none. `codex` gave 8 claims, triaged in `fix-log.md`; `agy` was out of quota.

## Owed to a person (the lines added to the release checklist)

- One check in `manual-checks-owed-before-the-next-release`.
- Add the CHANGELOG entry above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

See `fix-log.md`: cut target paths of FTP, code-page names in the Multimedia Viewer, long script folders in Automation, UnRAR's volume field.

The parked items `geterrortext-utf8-contract` and `plug-in-interface-does-not-say-that-column-names-are-code` are covered in passing by the
comments in the headers; their status is the maintainer's and was not changed.

## New Inbox items (slug - title)

- plug-in-captions-and-column-names-only-in-the-code-page - Captions, check box texts and column names of plug-ins are taken only in the code page
- the-plug-in-service-check-can-overlook-a-call-after-a-wide - The plug-in service check can overlook a call after a wide character constant or in a macro
