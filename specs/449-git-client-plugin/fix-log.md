# Fix log - 449 Git Client plug-in

## Resume state (read this first after any interruption)

Autonomous implementation ordered by the maintainer on 2026-12-03 (session message): run the
whole Spec Kit flow (plan, tasks, analyze, implement) by the rules of
`.claude/skills/tandem-backlog-implement/` **except that the item is never blocked** - the Git
Client must be implemented. The maintainer is AFK: no questions; decide by stop-rules §1 steps
2-4. Avoid many parallel agents (usage limit). One dedicated agent validates the visual side of
the window. Nothing is pushed. A session cron job wakes the session to resume after a usage
limit.

- Cron job of this session: `371187b8` (17,47 * * * *), delete it at the end.
- Run lock: acquired by this session (`bin/backlog.sh lock status` → item `-`, host PC-Doma).
- Branch: `449-git-client-plugin`.
- Current phase: **implement** (next: the first unchecked task of tasks.md, starting at T001).
- Last completed step: analyze done, findings C1-C11 fixed in tasks.md (100 tasks).

## Phases

| Phase | State |
|---|---|
| specify | done |
| clarify | done (94 answers) |
| plan | done (plan.md, research.md D1-D30, data-model.md, contracts/ x5, quickstart.md) |
| tasks | done (98 tasks) |
| analyze | done (0 critical, 2 high, 7 medium, 2 low - all fixed in tasks.md) |
| implement I1 | - |
| implement I2 | - |
| implement I3 | - |
| implement I4 | - |
| translations, help, PRIVACY, changelog | - |
| visual review | - |
| independent reviews | - |
| close (FEATURE-HISTORY, closing report, ff main) | - |

## Measurements

## Decisions taken autonomously

- D6 ahead/behind: `rev-list --left-right --count` per changed branch, cached by the two ids.
- D11 safe replace: the plug-in implements temp file + replace like `salsafereplace.h` if the header is not usable from a plug-in.
- D12 journal: index trees recorded only for staging operations.
- D14 lock removal offered only when no `git.exe` runs at all and the lock is older than 60 s.
- D18 a Fluent glyph not available offline is drawn in the Fluent 2 stroke style and recorded here.
- D26 no probe-only seam in the product; probes drive menu command ids and read UI Automation / control texts.
- D28 `gitclient` `.slt` files are created by the closing change that turns the plug-in on (the module is outside `build.cmd full` before that; Q091's purpose - a green full build at every commit - holds).
- D29 `plugins.cfg` is committed `gitclient=off` until the closing change; the working tree carries `on` unstaged.

## Findings fixed on the way

## Translations

## Probes

## Review
