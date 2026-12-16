# Feature Specification: Git Client - Push with tags pushes every new tag of the branch and says which

**Feature Branch**: `507-push-tags-lightweight`
**Created**: 2026-12-16
**Status**: Draft
**Input**: User description: "Backlog item git-client-push-with-tags-skips-lightweight-tags - implement exactly what it describes." From backlog item git-client-push-with-tags-skips-lightweight-tags.

## Clarifications

### Maintainer decisions

- none (the item has no `## Decisions` section)

### Session 2026-12-16

- Q: When are the tags to push chosen? → A: right before the push runs (not when the dialog opens): every local tag whose commit is contained in the pushed local branch, lightweight or annotated (a tag of a tag counts by the commit it finally names; a tag of a tree or a file is not a branch's tag) (autonomous run: item)
- Q: How is "the remote does not have it" decided - a separate look at the remote first, or by the push itself? → A: by the push itself: every chosen tag is named in the same push as the branch; the remote keeps one it already has with the same content without any transfer, and refuses one it has under the same name for something else - that refusal is reported. One connection, one sign-in (autonomous run: conservative - no second network round trip, the item's Approach allows "the push's own report")
- Q: A branch with so many tags that one push cannot name them all (the Windows command line holds at most 32,767 characters)? → A: the push names the tags it must exclude instead (all tags except those listed for exclusion), when that list fits; when neither list fits, the push is refused before anything is sent, with a message saying why and how many tags there are - never silent, never every tag (autonomous run: conservative)
- Q: The quick-sync push (no dialog) and the push after a commit? → A: unchanged - no tag choice exists there; whether quick sync should remember a tag choice is the maintainer's question (the item says so) and is not part of this feature (autonomous run: item)
- Q: A push with no local branch chosen (a detached HEAD)? → A: unchanged (it keeps Git's own follow-tags behaviour); there is no branch whose tags could be chosen (autonomous run: conservative)
- Q: A force push from the dialog with the box checked? → A: the tags are pushed the same way; a tag is never forced - only the branch is, under its lease (autonomous run: conservative)
- Q: How does the result name the pushed tags? → A: a push that sent new tags keeps its progress window open after the success, and the window's note names the tags (up to ten by name, the rest as a count); a push whose tags were all on the remote already closes as before (autonomous run: conservative - the progress window is where a success with something to read stays, feature 461)
- Q: How is a refused tag reported? → A: the push ends as failed; the headline says in user terms that the remote already has a different tag of that name and it was not pushed; Git's output with its own line stays below (autonomous run: item)
- Q: When the same push is refused both for the branch (the remote has newer commits) and for a clashing tag, which explanation does the user get? → A: the branch's refusal leads - its headline and its Pull / Force Push question as before; the tag's line stays in Git's output below (autonomous run: recommended - the branch must be brought up to date first anyway)
- Q: What does the checkbox say? → A: "Also push this branch's t&ags the remote does not have" - in user terms, no "annotated"; its access key `a` is not used by any other field of the Push dialog (R, L, N, T, F, P) (autonomous run: item)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A tag made without a message reaches the remote (Priority: P1)

A user tags a commit of their branch in the *New Tag* dialog and leaves the message empty. Later they
push the branch with the tags option checked. The tag appears on the remote, whether the branch itself
had anything new to push or not, and the result names the tag.

**Why this priority**: this is the defect - a release tag silently stayed local.

**Independent Test**: a fixture repository with a local bare remote; a tag without a message and one with
a message on the branch; one Push with the box checked; both tags are on the remote.

**Acceptance Scenarios**:

1. **Given** the branch is already up to date on the remote and has a new tag without a message, **When** the user pushes with the box checked, **Then** the tag is on the remote and the result names it.
2. **Given** the branch has a new commit with a tag without a message and an older commit with a tag with a message, neither on the remote, **When** the user pushes with the box checked, **Then** the branch and both tags are on the remote.
3. **Given** a tag on a commit of another branch only, **When** the user pushes this branch with the box checked, **Then** that tag is not pushed.
4. **Given** every tag of the branch is already on the remote, **When** the user pushes with the box checked, **Then** the push succeeds and closes as any other clean success.

---

### User Story 2 - A tag that cannot be pushed is reported (Priority: P2)

The remote already has a tag of the same name that points at something else. The push does not look
successful: it ends as failed, the headline names the tag and says the remote has a different one, and
the branch and the other tags are pushed as Git does.

**Why this priority**: the item's second half - nothing is skipped silently.

**Independent Test**: the fixture's remote has a tag `clash` on another commit; the local `clash` points
into the branch; Push with the box checked ends failed with the headline naming `clash`.

**Acceptance Scenarios**:

1. **Given** the remote has `clash` on another commit, **When** the user pushes with the box checked, **Then** the push ends failed, the headline names `clash`, the remote's `clash` is unchanged, the other new tags are pushed.
2. **Given** that refusal, **Then** no Pull / Force Push question is offered for it (it is no branch rejection).

---

### User Story 3 - The option says what it does (Priority: P3)

The Push dialog's checkbox says that it pushes this branch's tags the remote does not have, without the
word "annotated" and without an access key that another field of the dialog already uses.

**Independent Test**: the dialog's checkbox text, read by the probe.

**Acceptance Scenarios**:

1. **Given** the Push dialog, **Then** the checkbox reads "Also push this branch's tags the remote does not have" with the access key `a`, unchecked by default.

### Edge Cases

- A tag of a tag (nested annotated tag) whose final commit is in the branch: pushed.
- A tag of a tree or a file: never pushed by this option.
- More tags than one command line holds: the exclusion form, else a refusal with a message (no push).
- The branch's tag list cannot be read (Git fails): the push is refused with Git's message; nothing is sent.
- A tag deleted between the choice and the push: Git refuses the push naming it (visible, nothing silent).
- The remote refuses a tag through a hook: Git's `[remote rejected]` handling (feature 451) reports it.
- Force push with the box checked: tags pushed unforced; the branch's lease unchanged.
- The push names the branch under another name on the remote (remote branch name field): tags are still the local branch's.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: With the tags option checked and a local branch chosen, the push MUST name every local tag whose commit is contained in that branch - lightweight and annotated alike - by its full tag name, in the same push as the branch.
- **FR-002**: The tags MUST be chosen right before the push runs, from the repository as it is then.
- **FR-003**: A tag not contained in the pushed branch MUST NOT be pushed; all tags (`--tags`) MUST never be pushed by this option.
- **FR-004**: A tag MUST never be pushed with force, also in a force push.
- **FR-005**: When the names do not fit one command line, the push MUST use the exclusion form (all tags except every tag not chosen) when that fits, otherwise refuse before sending anything with a message naming the number of tags.
- **FR-006**: A push that sent new tags MUST keep its progress window after the success with a note naming the tags pushed (at most ten by name, the rest counted).
- **FR-007**: A tag the remote refuses because it has another tag of that name MUST make the push end as failed with a headline naming the tag; it MUST NOT lead to the branch's Pull / Force Push question.
- **FR-007a**: When the branch itself is refused as behind the remote in the same push, the branch's headline and question MUST lead as before; the tag's refusal stays in Git's output.
- **FR-008**: The checkbox MUST read "Also push this branch's t&ags the remote does not have", unchecked by default.
- **FR-009**: The quick-sync push, the push after a commit, the *New Tag* dialog's push and *Push Tag* MUST push what they pushed before (their arguments unchanged). Amended after review 1 (S1): their failure line shares the push headline rule, so a tag the remote has for another commit is now said in words there too (`IDS_E_PUSHTAGEXISTS`) instead of Git's raw `! [rejected] ... (already exists)` line.
- **FR-010**: New and changed texts MUST be translated in every enabled language (the two-stage `.slt` refresh).

### Key Entities

- **Chosen tags**: the local tags whose commit is in the pushed branch, read before the push.
- **Pushed tags**: those Git reports as new on the remote; the note names them.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the GUI probe, one Push with the box checked puts a tag without a message and a tag with a message of the branch on the remote: 2 of 2 (before the fix: 1 of 2).
- **SC-002**: With the branch already up to date, a new tag without a message reaches the remote (before: 0).
- **SC-003**: A tag of another branch is on the remote after the push: 0 times.
- **SC-004**: A name clash ends the push as failed with the tag named in the headline in 100 % of the runs (before: a success).
- **SC-005**: The pure rules (choosing the refspecs, reading the new tags, the clash headline) pass their saltests checks; each fails on a negative control.

## Assumptions

- Assumption (autonomous run): Git's ordinary push compares the named tags with the remote; the plug-in does not contact the remote separately.
- Assumption (autonomous run): the Git floor of the plug-in (2.41) supports explicit tag refspecs and negative refspecs (added in Git 2.29); measured with Git 2.51.1.
- Assumption (autonomous run): a tag created by another program in the milliseconds between the choice and the push of the exclusion form may be pushed along; the explicit form (the usual one) has no such window.
