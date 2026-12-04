# Measurements of 2026-12-04 (GitHub #38)

Release x64 build of 0.4.0 + 449 (`build/tandemcommander/Release_x64`, built
2026-12-04 08:37), WebView2 Runtime 158.0.4370.45, Windows 11, ESET Endpoint
Security 13.1.2036 active. Every run on the hidden desktop
(`tools/run_on_hidden_desktop.ps1`), a separate instance with its own WebView2
user data folder (`WEBVIEW2_USER_DATA_FOLDER`), a net-log through
`WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS` (it is appended to the product's own
arguments - the net-log's command line shows both). The probe instance writes
its panel paths into the product's registry key at exit: the key was exported
before and imported after each run (hash identical afterwards).

- `f3probe.ps1` - starts the program, presses F3 (posted `CM_VIEW` 742) three
  times on small `.txt` files (a, b, a), lists the instance's
  `msedgewebview2.exe` processes with their PIDs and types.
- `run*.cmd` - the variants; `out*.txt` - their output.
- `netlog_summary.py` - prints the URL requests, the navigation's preconnect
  and the PAC decider from a net-log (raw net-logs not kept: they hold the
  machine's network details).

| Run | Variant | Result |
|---|---|---|
| `run` | as shipped | every F3 a new renderer (PIDs 37372, 45628, 47140), keeper renderer stays; per view 3 resolver requests for `codeview.invalid` (5-40 ms here), WPAD lookups, `POST https://nav-edge.smartscreen.microsoft.com/api/browser/edge/navigate/3` on views 1 and 2 (+ `data-edge`), none on view 3 (cached verdict) |
| `run2` | `--host-resolver-rules="MAP codeview.invalid ~NOTFOUND"` | no real DNS work for `codeview.invalid` (resolved as not found in 0 ms); content served normally |
| `run3` | DoH template via `--enable-features=DnsOverHttps:...` | flag ignored by WebView2 (still `dns.google`) - no result |
| `run4` | `--proxy-pac-url=http://10.255.255.1/proxy.pac` (PAC fetch hangs 21 s) | preconnect waits 21 s, SmartScreen POST waits 15 s, **content served at +34 ms**: proxy resolution and the SmartScreen response do not gate the content |
| `run5` | `MAP codeview.invalid tcnope7731.local` (`.local` resolution takes 7.3 s here) | a non-speculative `NETWORK_SERVICE_HOST_RESOLVER` request for `<host>:443` starts at navigation, is cut at **2.00 s**; the page's resources are served 6-10 ms after it ends - **content at +2.01 s on 3 of 3 views**; SmartScreen POST right after the cut |
| `run6` | as `run5`, Code Viewer `KeepReady=0` (registry, restored after) | no keeper -> only viewers, all with reputation checking off: no SmartScreen request, no non-speculative resolve, **content at +57 ms** although the speculative lookup takes 2.7 s |

Conclusion: the keeper's hidden controller leaves `IsReputationCheckingRequired`
at its default (TRUE), which turns SmartScreen on for every web view of the
user data folder; SmartScreen's navigation check resolves the page's host first
and holds the navigation until that resolution ends or is cut at about 2 s, and
then sends the URL to Microsoft. With a DNS server that answers slowly or not at
all for `codeview.invalid`, every view waits. Not shown: that this is the whole
~10 s of the reporter (the cut was 2 s here).

## The pair experiment (2026-12-04, feature 450 research R2)

`f3pair.ps1` with `run_pair.cmd old-first|new-first` and `run_pair_ctl.cmd` (outputs
`out_pair_*.txt`): two instances of the Release build in one engine data folder, the second one's
browser arguments differing by `--host-resolver-rules="MAP codeview.invalid ~NOTFOUND, MAP
mdview.invalid ~NOTFOUND"`. In both orders the second instance's Code Viewer showed a message box
(`Code Viewer`, engine unavailable) and had no engine processes; with identical arguments
(`ctl`) both worked. The resolver rule was therefore left out of feature 450.
