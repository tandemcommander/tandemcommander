# Closing report - 458-git-credential-security-audit
Backlog item: git-client-sign-in-security-audit - Git Client security and stability audit of sign-in and password storage
Outcome: closed

## What changed

This is an audit of feature 457 (the Git Client's sign-in and DPAPI password store), the
maintainer's request of 2026-12-08. It fixes defects and adds no new function.

**The audit.** A coordinator agent mapped the area and eight reviewers covered it:
- R1: askpass channel
- R2: store
- R3: routing
- R4: configuration and trust
- R5: askpass and SSH
- R6: secrets
- R7: UI and threads
- R8: plumbing

They reported 58 findings (`evidence/FINDINGS.md`). All of them were fixed, each with a test
that fails before and passes after (`fix-log.md`, *Findings fixed*). The one exception is R3-5:
Git's `erase` for a redirecting remote is not a defect (decisions Q1).

The main changes, in six groups (decisions Q1-Q9 in `decisions.md`):
- **G1 Pure rules** (`src/common/salgitcred.h`, `salgitparse.h`, `salgitprogress.h`):
  - the refusal decisions, the portable store's name, the secret classification of configuration keys;
  - redaction for the log, failure messages and the progress window: `-c` / `config set` / `--value` arguments, Git 2.46 `config list` / `get` output, the shell's echo of a failing configured command, cut texts.
- **G4 Process and SSH:**
  - one refusal function ends the asking ssh on every refused path: cancel, an unreachable channel, a malformed reply (R5-1, severity 7: checkout / reset in a partial or LFS clone had sent 6 / 78 empty SSH passwords; R5-2: the background fetch with `core.sshCommand`);
  - an inherited `SSH_ASKPASS_PROMPT` is dropped;
  - a cancelled question no longer kills a write step (R8-2) or leaves a cloned folder (R8-1).
- **G2 Channel:**
  - the pipe carries a mandatory label at the token's own integrity level, so a squatter instance no longer passes the askpass's server check (R1-2);
  - a stalling client no longer holds a server thread (a bounded read replaces `FlushFileBuffers`; a Low-integrity client is refused, R1-1).
- **G3 Store:**
  - the portable store is one file per account and computer (`credentials-<SID>-<16 hex>.dat`), and the older file is adopted once;
  - on volumes without persistent ACLs (FAT / exFAT / CDFS) DPAPI decides whether a left copy is this account's, so copies are recovered and no longer deleted (R2-1);
  - the Passwords page names the per-computer file after the adoption (probe row G3-R2-2).
- **G5 Sign-In dialog and windows:**
  - Git calls from the dialog are time-limited (R7-1);
  - the question is thread-modal (Q6);
  - texts for an address without a host ("the server") and a stopped merge tool.
- **G6 Secrets hygiene and documents:**
  - every copy of a typed password is wiped;
  - inline helper text is hidden;
  - `PRIVACY.md` updated (the portable file name, the wiping claim);
  - the 457 contracts corrected in place.

**The maintainer's decisions during the run (2026-12-08):**
- **Security before readability** for the echo redaction (`decisions.md`). After review rounds
  11-14 kept finding regressions, round 16 set the final rule: a shell echo hides every earlier
  line of its stream back to the step's start, except Git's unambiguous own lines. Over-hiding a
  hook's own output is the accepted cost.
- **Severity 1-3 to the Inbox**: findings of severity 1-3 are no longer fixed in the run.

## Measurements (before / after, commands)

- **Audit reproductions** (`evidence/R1` .. `R8`, each harness's `README`):
  - R5-1, empty SSH passwords to a local logging server: 6 / 78 -> 0;
  - R1-2, `r1.exe squat`: passed the check -> refused;
  - R2-1, CDFS image: copies recovered 0 -> all;
  - R7-1, an 8 s helper: the window blocked -> it answers.
- **Echo-redaction matrix** of real Git 2.51.1 / bash runs (`probe/r13/matrix.sh` + `mkmatrix.py`,
  `src/saltests/git458_matrix.inc`): 8,107 runs, 6,211 texts.
  - After round 16: hidden 6,062 / 6,062, readable 149 / 149.
  - Accepted cost: in 124 of 149 readable cases a line of the program's own output is hidden.
- **Cut texts** (round 17): 263 of 1,171 cut positions leaked -> 0.
- **Cost:** linear. 64 MiB of cut text: message 31 ms, log 16 ms. 100k lines / 1 MiB lines / 100k markers: each at most 94 ms (Release).

## Checks (encoding guard, build, saltests, probes - with numbers)

- **Build:**
  - `build.cmd full` BUILD SUCCEEDED, and `build.cmd portable` BUILD SUCCEEDED (build of round 17, `4a437cd9`).
  - The translations: gitclient's new texts in the 8 enabled languages with pins in `translations/ui-overrides.json`.
- **saltests:** 647,760 at the baseline (`25a60858`) -> 657,532 checks, 0 failed.
- **Encoding guard:** `python tools/check_encoding.py --strict` TOTAL 0.
- **GUI probe** `probe/probe458/probe458.ps1`, on the hidden desktop with `-PortableExe`:
  - 32 pass, 0 fail, 1 owed to a person (G2-R1-2, elevated program);
  - the registry and the Git Client folder are identical before and after every run;
  - the result files write the profile folder as `<profile>`.
- **457 regression probes:** `signin.ps1`, `rm_askpass.ps1` and `flicker.ps1` pass.

## Reviews (findings and what was done)

17 refute-first review rounds with independent agents:
- **Rounds 1-15:** every finding was fixed in the run, with a test (`fix-log.md`, *Review*, rounds 1-17).
- **Round 16:**
  - MUST 1 (severity 5, a cut text) was fixed in round 17;
  - MUST 2 / MUST 3 (severity 3) and the NOTE (2) went to the Inbox (the maintainer's severity rule).
- **Round 17:** nothing of severity 4 or more. Its SHOULD (3) and three NOTEs (1) went to the Inbox.

## Owed to a person (the lines added to the release checklist)

Five checks were added to `manual-checks-owed-before-the-next-release`:
- a real FAT32 / exFAT stick (recovery of the store's copies);
- the portable store on two computers (one file per computer, the older file adopted);
- a FIDO security key over SSH (the touch notice);
- Tandem Commander running as administrator (`r1 squat` / `stall` against its pipe, probe row G2-R1-2);
- the translated sign-in failure texts with "the server".

## CHANGELOG entry (no `## [Unreleased]` section in the tree - for the maintainer to add)

- **The Git Client no longer sends empty SSH passwords and keeps passwords out of its log**
  (feature 458).
  - **Before:**
    - a checkout or reset in a partial or LFS clone, and a background fetch with `core.sshCommand`, could send empty SSH passwords to the server and lock the account;
    - on a FAT or exFAT stick the portable password store could lose passwords after an interrupted write;
    - a secret written in a configured helper, filter, hook or ssh command could appear in the Git Client's log or a failure message when that command failed.
  - **Now:**
    - every refused or cancelled question ends the asking ssh;
    - the portable store is one file per account and computer, and the earlier file is taken over;
    - interrupted writes are recovered on any drive;
    - the Sign In dialog no longer freezes the window;
    - the log, the messages and the progress window hide such commands and every line of output before them.
  - **Limitation:** when a configured command fails, output of the program before it is hidden too (security first).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

All fixed in the run. The sections *Round 1* .. *Round 17* of `fix-log.md` name each one, for example:
- the window's 64 KiB line cut (round 17);
- the status line's exact progress form (round 16);
- a CR before `: ` in every sink (round 15).

## New Inbox items (slug - title)

- `git-client-log-shows-a-configured-command-when-its-last-line` - Git Client log shows a configured command when its last line starts with remote:
- `git-client-log-ends-a-quoted-command-early-at-a-quote-or-end` - Git Client log ends a quoted command early at a quote or end text inside it
- `git-client-log-keeps-a-command-line-that-looks-like-a-git` - Git Client log keeps a command line that looks like a Git line before an echo
- `git-client-hides-the-stash-kept-line-after-a-cut-long-filter` - Git Client hides the stash-kept line after a cut long filter error
- `git-client-progress-window-cut-line-check-misjudges-64-kib` - Git Client progress window cut-line check misjudges 64 KiB lines
- `git-client-drops-an-internal-looking-echo-line-before-the` - Git Client drops an internal-looking echo line before the echo redaction

The older Git Client items in the Inbox were left untouched (decision Q7). `git-client-trust-value-is-a-32-bit-hash-and-a-hook-is` is the one recommended next.

## Notes for the maintainer

- **GitPath registry value:** the program's registry value `GitPath` still holds
  `C:\tc455_probe\bin\git.exe`, left there by an earlier feature's probe (455). This run did not
  change it. Clear it in Options if the Git Client should find Git by itself.
- **Git Credential Manager:** one audit agent once ran a read-only `git credential fill` through
  Git Credential Manager (G5, early in the run), against the rule set later. Nothing was stored or
  changed.
- **Probe count correction:** commit `553582bd`'s subject says 32 pass, but that run was 31 / 1 / 1.
  It is corrected in `8a2ca451` and the fix-log.
- **Nothing pushed:** nothing was pushed, tagged or published.
