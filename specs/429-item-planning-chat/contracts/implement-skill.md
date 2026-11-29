# Contract: how an autonomous run treats planning (feature 429)

Applies to `.claude/skills/tandem-backlog-implement/SKILL.md` and `stop-rules.md`.

1. **Read** (step 3): `desc.md` including `## Decisions`, `issue.md`, `evidence/`, and every file in
   `attachments/` - images and text with Read, other files listed by name and size.
2. **Check the decisions** (step 3, before measuring): each decision against the *Standing rules*
   of `CLAUDE.md`, the constitution, and the other decisions of the item. A contradiction is a
   stop (step 10, no branch, outcome `blocked`) with a `decision` item: *Question* = which of the
   two wins, *Options* = follow the decision (amend the rule) / follow the rule (change the
   decision), reason `a maintainer decision contradicts <rule>: <decision>`.
3. **Specify input** (step 4.2) carries `Maintainer decisions (binding): <the section verbatim or
   none>` and `Attachments: <paths with sizes or none>`.
4. **Clarify** (stop-rules §1 step 0): a question the item's decisions answer is answered by them:
   `- Q: ... → A: <answer> (the maintainer's decision, item Decisions)`. Only then the other steps.
5. **Plan / tasks / implement** do not contradict a decision; the plan's *Summary* lists the
   decisions it follows.
6. **Review**: the refute-first reviewer gets the decisions; each not followed is a MUST finding.
7. **Never written by a run**: `## Decisions` is not added, changed or removed by a run.
8. An item without decisions and attachments: the flow is unchanged.
