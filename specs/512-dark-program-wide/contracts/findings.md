# Contract - reports of the UI agents (512)

All reports are Markdown files in `specs/512-dark-program-wide/review/`, in English.

## Reviewer report `reviewer_<A|B|C>.md` (role b)

One section per finding:

```text
### <A|B|C>-<nn> <short name of the defect>
- Where: <window / dialog / menu, control>; captures: <file names from index.tsv>
- What: <what is drawn wrong>
- Measured: <colour(s) as #RRGGBB, sampled from the capture; contrast ratio where it matters>
- Why wrong: <against the dark concept: light on dark, low contrast, accent off-palette, inconsistent with <other place>>
- Severity: <1-10 by .claude/skills/tandem-backlog/reference.md §3>
- Proposal: <the look it should have, in palette terms>
```

Plus a closing section *Consistency* - the control kinds whose looks differ across windows - and a
section *Related 511 items* with the reviewer's view of each of the three items.

## Consolidated report `consolidated.md` (role c)

- **Palette table**: one row per control kind and state: fill, border, mark / text, the Dark palette
  entry (`COLOR_*` of `src/common/themes_palette.h`) it comes from, the contrast, the reason.
- **Findings**: `F-nn` - title, where, merged from (`A-03, C-07`), measured, the rule of the palette
  it falls under, severity, status (`fix` / `limit: <why>` / `inbox: <why>` / `next item`), package
  (`I1` viewer menus, `I2` core controls, `I3` plug-in specific).
- **Disagreements** between reviewers and how they were decided.
- **Related items**: the three 511 items and File Comparator's Colors page - which F-nn covers each.

## Addressed report `addressed_<n>.md` (written by the run after fix round n)

Per `F-nn`: what was changed (files, the rule), the capture ids that show it before / after, the
probe row (if measured), or why it is not fixed (limit / inbox).

## Checker report `check_<n>_<x>.md` (role e, iteration n, checker x)

Per `F-nn`: `DONE` or `RETURN` (with what is still wrong, measured colour, severity of what is left),
then *New defects* (anything the after captures show that the before did not, or that the review
missed - named like a reviewer finding), then a one-line verdict `ITERATION PASS` or
`ITERATION RETURN (<n> findings of severity 4+)`.
