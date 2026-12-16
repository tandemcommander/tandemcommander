# Contract - push with tags (feature 507)

Internal to the Git Client plug-in; no plug-in interface (`spl_*.h`) changes.

## C1 The push's arguments

A push from the Push dialog with *Also push this branch's tags the remote does not have* checked and a
local branch `<b>` chosen:

```text
git push --progress [--set-upstream] [--force-with-lease=... --force-if-includes] --end-of-options
    <remote> refs/heads/<b>:refs/heads/<rb> <tag args>
```

`<tag args>` are added by the step's `Prepare` on the worker, right before the push:

| Case | `<tag args>` |
|---|---|
| no local tag in `<b>` | none |
| explicit list fits `SALGIT_PUSH_TAG_ARGS_BUDGET` | `refs/tags/<t>` for every chosen tag, in Git's listing order |
| else, exclusion list fits | `refs/tags/*:refs/tags/*` then `^refs/tags/<o>` for every other local tag |
| else | none - the step fails with `IDS_E_PUSHTAGSTOOMANY` (count), nothing is sent |
| a listing fails or is cut | none - the step fails with Git's message, nothing is sent |

Never `--follow-tags`, never `--tags`, never a `+` on a tag refspec. With no local branch
(`r.Branch` empty) the arguments stay as before 507 (`--follow-tags`).

The chosen tags: `git for-each-ref --merged=refs/heads/<b> --format=%(refname) refs/tags/`; all
tags: `git for-each-ref --format=%(refname) refs/tags/`. A listed line that is not
`refs/tags/<name>` with a name free of whitespace, control characters, `:`, `^`, `*` and `?` is
dropped (Git never lists one).

## C2 The result

- Success with new tags (Git's ` * [new tag]  <src> -> <dst>` lines): the progress window stays; its
  note is `IDS_PW_TAGSPUSHED` with the first ten `<dst>` names joined by ", ", followed by
  `IDS_PW_TAGSMORE` (the count of the rest) when there are more; a remote's message (461) adds its
  own note on the next line.
- Success without new tags: as before (auto-close, 461).
- A tag refused as `(already exists)` and no other rejected ref: the run fails; headline
  `IDS_E_PUSHTAGEXISTS` with the tag; no Pull / Force Push question.
- A branch refused as behind / stale in the same push: as before 507 (its headline and question).

## C3 Strings (module gitclient)

| Id | Text |
|---|---|
| `IDS_G_PUSH_TAGS` 2699 (changed) | `Also push this branch's t&ags the remote does not have` |
| `IDS_PW_TAGSPUSHED` 2192 | `Tags pushed to the remote: %s.` |
| `IDS_PW_TAGSMORE` 2193 | `%s and %d more` |
| `IDS_E_PUSHTAGEXISTS` 2194 | `The remote already has a different tag named %s, so it was not pushed. Rename the local tag or delete the remote one.` |
| `IDS_E_PUSHTAGSTOOMANY` 2195 | `This branch has %d tags - too many to name in one push. Nothing was pushed. Push without the tags option, then push the tags you need with Push Tag.` |
