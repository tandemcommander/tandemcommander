# Data model - 486

- **Target file** (`.reg`, the user's): existing (the user answered *Yes*) or new. Never deleted,
  truncated or written before the replace. Directory -> refused (unchanged). File symbolic link ->
  the file it leads to is the target of the replace; the link stays.
- **Temporary export file** `tcr` + 4 hex digits + `.tmp` in the (resolved) target's folder:
  created new (CREATE_NEW) and closed -> the tool writes it (`/y` / regedit) -> success: it takes
  the target's place (`SalReplaceWithTempW`) -> failure: deleted, except `srrLeftAtTemp` (kept and
  named).

State flow of one Export:

```text
dialog OK -> checks (path, key, target dir?, question) -> reserve temp --fail--> IDS_BADEXPORT+reason, end
  -> build command --fail--> delete temp, IDS_PROCESS2, end
  -> CreateProcessW --fail--> delete temp, IDS_PROCESS2+reason, end
  -> wait -> exit 0 && size > 0 ? --no--> delete temp, IDS_BADEXPORT, end
  -> SalReplaceWithTempW: done -> notify path change, TRUE
                          failedKept / bothGone -> delete temp, IDS_REPLACEERROR+reason, end
                          leftAtTemp -> keep temp, IDS_EXPORTLEFTAT(temp name), end
```
