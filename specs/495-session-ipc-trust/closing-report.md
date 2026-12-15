# Closing report - 495-session-ipc-trust
Backlog item: session-ipc-objects-trust-any-writer-process-list-copy-hook - Session IPC objects trust any writer: process list and copy-hook memory
Outcome: closed

## What changed

The process list (memory, mutex, the command and done events) and the copy-hook memory (mutex,
memory, paste event) now belong to one class - the user's account at one integrity level: names
`<base>_<user SID>_<integrity RID hex>` (session namespace, after the portable scope of 428),
descriptor `D:P(A;;GA;;;<sid>)(A;;GA;;;SY)S:(ML;;NWNRNX;;;S-1-16-<rid>)`. A found object is used
only when its owner is the user (or the token's default owner) and its label is not below the
copy's level; a view only when it holds the whole structure; counts bounded and read once; command
texts terminated; anything untrusted = the copy runs alone (fail closed, first-instance mark
independent). Copy-hook objects are made only when the shell extension is registered; every wait on
their mutex is bounded to 5 s; the Explorer extension opens the names of its own class with the same
checks. The settings import fails closed without the list and also looks for a copy of another class
by image path. `tools/salbreak` uses the new names. Pure rules in `src/common/salipcobj.h`
(saltests `TestIpcObj495`). Details: `fix-log.md`.

## Measurements (before / after, commands)

Probe `specs/495-session-ipc-trust/probe/ipcsquat_probe.ps1` on the hidden desktop
(`tools/run_on_hidden_desktop.ps1`): before (ab6b8830, `-Naming old`) DESC, COUNTSTART, COUNTTASKS,
SMALL, SQUATLOW, HOLD, PASTE FAIL, controls BREAKCTL / ACTIVATE PASS (`result_before*.txt`); after
(`-Naming new`) 9 PASS / 0 FAIL (`result_after.txt`), registry SHA-256 identical. The reviewer
repeated it (9 / 9) and drove the Low integrity case: a Low token is refused (error 5) on all four
process-list objects.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `.\build.cmd` (Debug x64): BUILD SUCCEEDED (no UI strings changed - `full` not needed).
- saltests: 659,474 checks, 0 failed (659,414 before; +60 `TestIpcObj495`).
- Shell extension `salextx64` / `salextx86` (not in the normal build) built separately into
  `%TEMP%`: compile and link without warnings. `tools/salbreak` Release Win32: exit 0.
- Negative controls out of tree: no count bound 5 failed, any view 4 failed (run); trust without the
  label 4 failed, SID text with `)` 2 failed (reviewer).
- Probe: 9 / 9 PASS.

## Reviews (findings and what was done)

Review 1: no MUST; SHOULD 1 (settings import misses a copy from another path or older version,
severity about 3), NOTE 1 (COUNTSTART proof), NOTE 2 (HOLD / PASTE without registered extension -
already a limit), NOTE 3 (self-break hang without the list), NOTE 4 (salbreak without owner / label
check), NOTE 5 (closing). Only severity 1-3: by the maintainer's rule put into the Inbox, not fixed
(sketches written after the review were reverted).

## Owed to a person (the lines added to the release checklist)

- 1 line in `manual-checks-owed-before-the-next-release`: a normal and an elevated copy together with
  the shell extension registered (both start, Tasks per class, `-o` handover, Ctrl+C in a ZIP /
  Ctrl+V in Explorer, no Explorer hang with only the elevated copy running).
- `CHANGELOG.md` has no `## [Unreleased]` section: add the entry below under the next version.

Entry for `CHANGELOG.md`:

- **Another program of your session could break, end or freeze Tandem Commander, or crash every new start** (feature 495).
  - **Before:** the shared list of running copies (used by Tasks, "only one instance" and Break) and the memory of the Explorer copy hook could be opened and written by any program of the Windows session, even one at a lower integrity level or started under another account. A wrong item count or a too small shared block crashed the next start or the Tasks dialog, a held lock kept a new copy from opening its window, and a forged paste request froze the main window.
  - **Now:** these objects belong to your account at one integrity level: only you and the system can open them, a lower level can neither read nor write them, and one made by someone else is not used (the copy then runs alone). Counts and sizes are checked before use, and waits on the copy hook end after 5 seconds. The copy hook's objects are made only when the Explorer extension is registered.
  - **Limits:** copies of 0.6.0 and older and this version do not see each other while both run; a copy started as administrator and a normal copy are separate (each its own "only one instance" and Tasks list), and Explorer's copy hook reaches only a normal copy.

`PRIVACY.md`: unchanged - no network communication, nothing stored; the objects are session kernel
objects that live only while a copy runs.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- `~CTaskList` treated a failed wait as taken and released a mutex it did not hold.
- `GetItems` read the count twice (copy and return) - now once, bounded.
- `RemoveKilledItems` in `Init` did nothing (tested `OK`, still FALSE) - now tests the mapped list.
- `GetLengthSid(PSID*)` in the shell extension's and salbreak's Everyone helper - now the SID.
- salbreak's `Init` kept the list mutex on a failure after taking it - now released.

## New Inbox items (slug - title)

- settings-import-misses-a-running-copy-from-another-folder - Settings import misses a running copy from another folder, level or older version
- a-self-break-hangs-without-a-report-when-the-process-list-is - A self-break hangs without a report when the process list is unavailable
- ipc-probe-countstart-does-not-prove-the-count-bound-salbreak - IPC probe COUNTSTART does not prove the count bound; salbreak opens objects unchecked
