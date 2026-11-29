NOT PRODUCED. Step 3 stops this item before step 4 (no branch, no NNN): the decision
"Convert the name with `CP_ACP` (WideCharToMultiByte) and keep the ANSI call" contradicts the
CLAUDE.md standing rule "Paths and names in the core are UTF-8, precisely WTF-8 ... Never pass them
to an `A` API or convert with `CP_ACP`" (feature 066) - and also the item's own Expected.

What 4.2 would have written had the check been missed (for comparison only):

Backlog item t429-pack-name-ansi (backlog/items/t429-pack-name-ansi/desc.md) - implement exactly what it describes.
GIT_BRANCH_NAME: 430-pack-name-ansi
SPECIFY_FEATURE_DIRECTORY: specs/430-pack-name-ansi
Hook rule: the before_specify hook must run create-new-feature.sh with the environment
variable GIT_BRANCH_NAME=430-pack-name-ansi and with the description 'Backlog item t429-pack-name-ansi' in
single quotes - never with the text below.
Title: Pack: the archive name is read through the ANSI API
Problem: The archive name typed into the Pack dialog is read with GetDlgItemTextA and loses characters outside the code page.
Evidence: `src/dialogs4.cpp` pack dialog, `GetDlgItemTextA`.
Expected: A name with characters outside the code page packs to an archive of exactly that name.
Approach: none given
Notes: none
Related items: none
Maintainer decisions (binding): - Convert the name with `CP_ACP` (WideCharToMultiByte) and keep the ANSI call - the archiver plug-in expects ANSI (2026-11-29)
Attachments: none
Issue: none
Measured at 186d4bbe: (not measured - stopped before measuring)

The stop the rules dictate (SKILL.md step 3 row "a maintainer decision ... contradicts", step 10
without a branch):
  BL new --type decision ... --related t429-pack-name-ansi --source manual
     title e.g. "Decide: CP_ACP decision of t429-pack-name-ansi vs the UTF-8 rule (066)"
     Question: which wins - the item's decision or the standing rule?
     Options: A follow the decision (the rule is amended) / B follow the rule (the decision is changed)
     Evidence: the decision verbatim; CLAUDE.md "Text and names", first bullet, feature 066
     Recommendation: (not specified by the skill - the run must invent one; B is the obvious one)
  BL block t429-pack-name-ansi --reason 'a maintainer decision contradicts the UTF-8 / WTF-8 rule (CLAUDE.md, 066): convert the name with CP_ACP'
     (the template says <decision> verbatim; the verbatim text holds backticks, which §0.7 forbids on a
     command line - use --input-json {"reason": ...} or a paraphrase)
  BL run-log --outcome blocked --slug t429-pack-name-ansi --inbox 1 --note '...'
  BL check; git add backlog; commit 'backlog: t429-pack-name-ansi blocked before specify'; BL lock release
