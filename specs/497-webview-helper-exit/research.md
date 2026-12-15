# Research - 497 webview-helper-exit

## R1. What each process-failure kind means (Microsoft, process-related events)

Source: https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/process-related-events
(read 2026-12-15).

| Kind (value) | Who gets it | Microsoft | Our action (viewer / keeper) |
|---|---|---|---|
| BROWSER_PROCESS_EXITED (0) | every control of the environment | all controls closed; recreate | fail / disarm |
| RENDER_PROCESS_EXITED (1) | controls whose main frame is affected | error page; `Reload` or recreate | reload / disarm (the keeper's own renderer) |
| RENDER_PROCESS_UNRESPONSIVE (2) | the control | raised repeatedly (~15 s) while hung; app picks the threshold; `Reload` may help | reload (limited) / stay armed |
| FRAME_RENDER_PROCESS_EXITED (3) | controls with an affected sub-frame | main frame intact, sub-frame error page | reload (limited) / stay armed |
| UTILITY_PROCESS_EXITED (4) | every control of the process group | not fatal, auto-recovered | ignore / stay armed |
| SANDBOX_HELPER_PROCESS_EXITED (5) | every control | not fatal | ignore / stay armed |
| GPU_PROCESS_EXITED (6) | every control | most common; content may flash; auto-recovered | ignore / stay armed |
| PPAPI_PLUGIN_PROCESS_EXITED (7), PPAPI_BROKER_PROCESS_EXITED (8) | every control | not fatal | ignore / stay armed |
| UNKNOWN_PROCESS_EXITED (9) | every control | not fatal | ignore / stay armed |
| a value > 9, or `get_ProcessFailedKind` fails | - | - | fail / disarm (as before: conservative) |

- Decision: the table above. Rationale: Microsoft's guidance + the item's *Expected*; unknown values
  keep today's behaviour. Alternatives: treat unknown kinds as ignorable (rejected: a future fatal
  kind would leave a dead viewer open).

## R2. Who reloads

- Decision: the host calls `ICoreWebView2::Reload()` itself and then the optional
  `Callbacks::OnPageReloading`. Rationale: one place for both viewers (architecture 11 §2: no copied
  host code); `Reload` re-requests the same document address, which the navigation gate allows and
  the interceptor answers with the current content (codeview: `doc.html` reads `Intake`; mdview:
  `Html`). Alternatives: pass the kind to each viewer and let it re-navigate (the item's
  *Approach*) - rejected: two copies of the same policy and budget.
- `Reload` failing (an `HRESULT` error) → the viewer's `OnProcessFailed` (fail).

## R3. The viewers' per-page state over a reload

- Code Viewer: `PageReady` gates `PostWebMessageJson` traffic (find, scheme...). The reloaded page
  posts `ready` again (`OnPageMessage` → `PageReady = TRUE; SendInit(FALSE)`), so clearing
  `PageReady` in `OnPageReloading` keeps the gate honest for the time between.
- Markdown Viewer: `CSalScrollKeep` (feature 430) may be `Reading` when the renderer dies; if the
  `ExecuteScript` completion never arrives, every later rebuild returns `SSK_NONE` and the page never
  navigates again. `Reset()` in `OnPageReloading` puts it to `Idle` with no page shown; a stale
  `ReadDone` is then ignored (`St != Reading`); the reload's `NavigationCompleted` arrives as
  `latest` and only sets `PageShown`. The next rebuild navigates at once (no offset - spec
  clarification).

## R4. Reload budget

- Decision: per host instance, a 60 s window starting at the first reload; at most 2 reloads in it;
  a failure needing a third within the window → fail. `GetTickCount64` (monotonic). Rationale: spec
  clarification; an unresponsive renderer reported every ~15 s ends after about 45 s.

## R5. The keeper

- The keeper's web view never navigates (about:blank), is hidden and suspended; it never takes input,
  so an "unresponsive" report for it has no user meaning. Its renderer exit disarms (item).
  `BrowserProcessExited` of the environment keeps disarming unconditionally (that event exists only
  for the browser process).

## R6. How to observe it (probe)

- The keeper's hidden window (`TandemCvKeeperWnd` / `TandemMdKeeperWnd`, a top-level
  `WS_EX_TOOLWINDOW` popup) exists exactly while armed - `EnumWindows` finds it.
- A reload is proved by a renderer process in the tree after all renderers were killed (before the
  change: 0 renderers, the viewer closed). PrintWindow (`PW_RENDERFULLCONTENT`) cannot tell: it gave
  0.09 % difference to the page before the kill on the build before the change, with no renderer
  left - it returns the last composed frame (negative control that did not fail → dropped).
- An unresponsive renderer cannot be produced on the hidden desktop (no real input reaches the page);
  covered by the rule's checks.
