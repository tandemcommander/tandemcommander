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
| `LastFailure` (ULONGLONG ms) | the row's last renderer failure (meaningful when `Reloads > 0`) |
| `Reloads` (int) | reloads granted in the row |

Transitions (`SalWebViewerProcFailDecide(kind, budget, now)`):

- ignore kinds → `SWPF_IGNORE`, budget unchanged;
- reload kinds: if `Reloads > 0` and (`now - LastFailure >= 60000` or the clock went back) → a new
  row (`Reloads = 0`); then `LastFailure = now`; `Reloads < 2` → `Reloads++`, `SWPF_RELOAD`; else
  `SWPF_FAIL`;
- fail kinds / unknown → `SWPF_FAIL`, budget unchanged.
