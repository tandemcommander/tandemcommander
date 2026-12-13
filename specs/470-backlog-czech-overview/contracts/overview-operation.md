# Contract: the `overview` operation of `/tandem-backlog`

## Invocation

```text
/tandem-backlog overview <selection> [in English | anglicky | in <language>] [into a file [<path>] | do souboru [<path>]]
```

Recognised by its first word: `overview`, `summary`, `explain`, and the Czech `přehled`,
`shrnutí`, `vysvětli`, `manažerský přehled`, `laicky`. A request in other words that asks to
explain an item in plain words is the same operation.

`<selection>`: a slug; part of a title; several slugs or titles; a section name
(`next`, `decisions`, `person`, `inbox`, `parked`, `rejected`, `progress`); or the filters of
`list` (area, type, status, who, minimum severity, what waits for an item, what refers to it).

## Mode and safety

- Changes nothing in the backlog; skips §0.5 steps 1 and 3; allowed in maintainer mode, in agent
  mode and while a run or the loop holds the lock (like `list`, `show`, `check`).
- The only write is the output file, and only when the request asks for one; never under
  `backlog/`; an existing file is not overwritten unless the request says so (otherwise a new name
  with a numeric suffix is chosen and reported).

## Reading

- One item: `BL show <slug> --json` (header, every body section, section, position, `dependents`);
  titles of `depends-on` / `related` / `dependents` from
  `BL list --json`; meanings of values from `BL legend` (or reference.md §3).
- Several: `BL list <filters> --json` for the order and membership, then one
  `BL board --json --with-body` for the bodies (or `BL show <slug> --json` per item for a few).

## Output

Language: Czech with diacritics unless the request names another language.

**One item**

```text
**<title in the output language>** (`<slug>`)

<2-6 sentences: what is wrong or missing / the goal; whom it affects; why it matters;
what changes when it is done. decision: what must be decided, what the options mean,
what waits on it. person-step: what a person does and why it needs a person.>

- Závažnost: <n> z 10 - <band in words>
- Náročnost: <S/M/L/? in words>
- Kde je: <section>, pozice <p> | bez pořadí; stav <status in words> [; důvod: <reason in words>]
- Kdo: <agent / člověk / oba in words>
- Čeká na: <titles or "nic">
- Čekají na ni: <titles or "nic">
- Souvisí s: <titles or "nic">
```

(In English the labels are *Severity* / *Importance*, *Effort*, *Where*, *Who*, *Waits for*, *Waited for by*,
*Related*. The severity bands in words apply to bugs only; other types give "importance N of 10". The final
layouts and value words are those of reference.md §7.)

**Several items**

```text
| # | Sekce | Typ | Záv./Důl. | Položka | Laicky |
|---|---|---|---|---|---|
| <position or -> | <section> | <type> | <n> | <title> (`<slug>`) | <1-2 sentences> |

<n> položek
```

Into a file: the same text, as a Markdown document with a heading naming the selection and the
date; the chat answer is then the file's full path and the item count.

## Content rules (reference.md §7)

- Only what the item states; no new facts, opinions, estimates or decisions.
- No file paths, `file:line`, code identifiers, commit hashes, feature numbers without their
  meaning, unexplained abbreviations; product and feature names as users know them are fine.
- Binding `## Decisions`: say the maintainer has decided how it is to be done; give the gist
  only if it can be said without changing the meaning.
- `(to be written)` left in the body: say the item is not fully described yet.
- Unknown name: say so, do not guess; ambiguous: one question (maintainer) / report (agent).
