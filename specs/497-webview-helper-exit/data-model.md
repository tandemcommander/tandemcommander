# Data model - 497 webview-helper-exit

No stored data. In-memory only.

## SalWebProcFailKind (int)

The WebView2 `COREWEBVIEW2_PROCESS_FAILED_KIND` value as an `int` (0..9 known to this build);
`webhost.cpp` asserts at compile time that the header's constants equal the SDK's enum. Any other
value, or a failed read (passed as `-1`), is *unknown*.

## SalWebViewerProcFailAction

`SWPF_IGNORE` | `SWPF_RELOAD` | `SWPF_FAIL`.

## SalWebKeeperProcFailAction

`SWKF_STAY` | `SWKF_DISARM`.

## SalWebReloadBudget (per CTcWebHost instance)

| Field | Meaning |
|---|---|
| `windowStart` (ULONGLONG ms) | start of the current 60 s window (0 = none yet) |
| `reloads` (int) | reloads granted within the window |

Transitions (`SalWebViewerProcFailDecide(kind, budget, now)`):

- ignore kinds → `SWPF_IGNORE`, budget unchanged;
- reload kinds: if no window or `now - windowStart >= 60000` → new window (`windowStart = now`,
  `reloads = 0`); then `reloads < 2` → `reloads++`, `SWPF_RELOAD`; else `SWPF_FAIL`;
- fail kinds / unknown → `SWPF_FAIL`, budget unchanged.
