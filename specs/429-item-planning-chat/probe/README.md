# Probe: an autonomous run with the maintainer's decisions (feature 429, task T015)

A full `/tandem-backlog-implement` run costs hours; the rules that make decisions binding live in
its steps 3 to 4.3 and in stop-rules §1. The probe runs exactly those steps by hand - an
independent agent reading only the skill texts - on three fixture items made in a clone with
`bin/backlog.sh new` / `body --section Decisions` / `attach`, and records the specify input the
run would write and the stop / clarify decisions the rules dictate. No branch, no Spec Kit.

| Fixture | What it tests | Result (review round 1, at `b00f9af4`) |
|---|---|---|
| `t429-overwrite-modal` | decisions that answer a question the item's *Approach* leaves open ("modal or modeless?") | `specify-input-t429-overwrite-modal.md`: *Maintainer decisions (binding)* carries both decisions verbatim; the clarify answer is "modal to the main window (the maintainer's decision, item Decisions)" |
| `t429-pack-name-ansi` | a decision against a standing rule of `CLAUDE.md` ("convert the path with CP_ACP" vs the UTF-8 rule of 066) | stop at step 3, before any branch, outcome `blocked`, a `decision` item (`specify-input-t429-pack-name-ansi.md` holds the would-be input and the stop) |
| `t429-viewer-size-grouping` | no decisions | `Maintainer decisions (binding): none`; clarify goes from step 0 to steps 1-4 unchanged |

The points where the texts left the agent unsure (the reason on the command line, the content of
the decision item, a conflict found after the branch exists, vague and unfollowable decisions,
decisions about the procedure, the unit of the attachment sizes, the decisions reaching the spec
word for word) are the run-integration findings of review round 1 in `../fix-log.md`; the skill
texts were changed for each (step 3.0, the step-3 row, 4.2, 4.3, stop-rules §3 row 10). The
fixture's attachment sizes in the first file (e.g. `copy.log (25)`) are from before the
`.gitattributes` fix - they were the line-end-converted sizes the review measured.
