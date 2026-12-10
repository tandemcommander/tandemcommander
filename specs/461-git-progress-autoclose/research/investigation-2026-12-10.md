# Investigation 2026-12-10 — why the Pull progress window "sometimes closes, sometimes stays"

Three independent agents, read-only on the source (agent C built Debug x64 of HEAD 9f7586b8).

## A — code analysis (refute-first)

Decision: `SalGitWindowWanted` (`src/common/salgitprogress.h:643-653`): a successful / cancelled
end view stays while `Interacted || Hover || (succeeded && HasMessage)`, else closes 1.5 s after
max(`VisibleSince`, `End`); applied by `TickRuns` every 100 ms (`gcprogress.cpp:2172-2326`).

| Scenario | Outcome | Decided by |
|---|---|---|
| run < 1.5 s | no window | `WasVisible` false |
| up to date / ff / merge / rebase | closes 1.5 s | ordinary output is not a message |
| Azure DevOps `remote: Found N objects to send` | stays, only when objects came | `IsMessage` |
| `warning:` / `hint:` lines | stays | `IsMessage` |
| sign-in question while the window is visible | stays | dialog owned by the window → `WM_ACTIVATE` → `Interacted` (`gcsignin.cpp:123-136`, `gcprogress.cpp:1607`) |
| sign-in question in the first 1.5 s | closes | owner is the Git window |
| pointer over the window at the end | stays until the pointer leaves, then 1.5 s | `Hover` = `GetCursorPos` + `GetWindowRect` (incl. resize border), no z-order check |
| any click / Show Output / move / Cancel in the window | stays for good | `Interacted` |
| cancel from the strip | 1.5 s | no `Interacted` |
| tab inactive at the end | dropped | `Acknowledged` |

Confirmed defects: (1) sign-in owner activation keeps the window depending on timing; (2) hover is
pure geometry — after *Pull* from the dialog the pointer is left at the OK button near the window;
(3) the window never says why it stays / that it will close; (4) *Cancel* in the window keeps it,
contradicting 451 spec.md:100. Suspicions: an external GCM prompt closing may activate the
progress window (z-order); a progress window created while a sign-in question is open can cover
it (against 458 R7-2).

## B — specification intent and history

- 451 FR-021: success closes after 1.5 s visible; stays for a message or "the user interacted".
  Settled *without asking* (UX proposal decision 2); hover came from review S12
  (`contracts/progress-window.md:147`), never a maintainer decision.
- `SalGitWindowWanted` / `SalGitStripWanted` byte-identical since 451; 457 added *Sign In*
  setting `Interacted` (deliberate). No regression from 455 / 457 / 458 / 459 / 460.
- Not documented for the user (help page, Options hint).
- Owed person check: `backlog/items/manual-checks-owed-before-the-next-release` line on 451's
  auto-close, still open.

## C — measurement on the hidden desktop (`measure-2026-12-10/`)

About 100 pulls, slow transport 3 s / 30 KB/s, each scenario ×3 with identical outcomes:

- closes 1.48–1.60 s after the end: fast-forward, up to date, merge, rebase, new branch / tag,
  forced update, pull with stash;
- stays: `warning:` / `hint:` on stderr, post-merge hook output, `WM_ACTIVATE` during the run or
  0.5 s after the end, *Show Output* during the run, failure, cancel from the window;
- tab inactive at the end: hidden, **never shown again** (not via *View > Operation Progress*);
- minimised and restored 3 s after the end: shown, closed ~0.9 s later;
- NOT DRIVEN: pointer over the window (`SetCursorPos` / `GetCursorPos` fail with error 5 on the
  hidden desktop — and the plug-in does not check `GetCursorPos`'s result), real clicks, real
  foreground.

Registry restored after every run (SHA-256 identical before / after).
