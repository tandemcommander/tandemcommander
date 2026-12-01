---
title: Live run: the Narrative view should tell what the run changes and why, not just "It changed the code"
type: improvement
status: open
severity: 4
area: tooling
source: manual
who: agent
created: 2026-12-01
updated: 2026-12-01
verified: -
effort: L
feature: -
related: []
depends-on: []
reason: -
---

# Live run: the Narrative view should tell what the run changes and why, not just "It changed the code"

## Problem

The maintainer follows a run in the backlog app's live dashboard through the Narrative view (feature 438), and it tells them almost nothing. Its messages are generic sentences fixed per kind of work: "It changed the code.", "It studied the code to understand how things work now.", "All 5 checks passed.". The run is changing code nearly all the time, so "It changed the code" carries no information. The view never says which part of the program the run is working on, what that part does, or what the change is meant to achieve. The maintainer wants a detailed account at a high level, like a manager's summary told as a story. For example: "It changed the code that receives a signal from the operating system and passes it on to the part that handles it, so that this part can work with it further."

The same holds for trying the program: the maintainer saw "Zkouška programu tak, jak ho používá člověk, našla problém" ("Trying the program the way a person uses it found a problem"). That message is useless because it says neither what was tried nor what problem was found.

## Evidence

By reading, at 63b13e7c (branch 446-viewer-find-codepage; the backlog-app files match feature 438's state):
- `tools/backlog-app/packages/shared/src/runs/run-narrative.ts:4-16` (file comment): the narrative "read[s] only what the story recorded, never invent[s]: no tool name, path, command or label word reaches a message".
- Same file, `NarrativeBeat` (:54-73): a beat holds only its kind, phase, tone, marks, count and times. Nothing in it says what was changed or why.
- Same file, `ENGLISH.tell` (:478-558): fixed sentences per kind, e.g. `case "edit"` (:485-486) returns "It is writing the change in the code." / "It changed the code."; `case "study"` (:481-484). The Czech table has the same sentences: "Upravil kód." (:639).
- `kindOf` (:143-176) tells a source edit apart from other edits only by the story entry's boolean `sourceEdit` (`run-story.ts:129`). Which code and why is never passed on.
- `specs/438-live-run-narrative/spec.md:140-141` FR-012: "by rules that read only what the run did, never invent - no AI service and no network request is involved". Clarification at :184: "by deterministic rules ... no AI" is marked "(autonomous run: conservative)". It is not one of the maintainer's decisions (:179-181).
- The app already runs AI jobs: `tools/backlog-app/packages/server/src/ai/runner.ts:8` runs `claude -p` with read-only tools, no session on disk and a budget cap.
- The README describes the view as "no AI, nothing leaves the machine": `tools/backlog-app/README.md:48-62`.
- Probe messages are fixed sentences too: `run-narrative.ts:505-511` (English, e.g. :506 "Trying the program the way a person uses it found a problem.") and `:660-666` (Czech, :661). A probe beat counts only fail / running / fixed / expected / warn; what was tried and what failed are never passed on.

## Expected

Every message of the Narrative view says concretely, in plain language, what the run is doing. This covers every kind of work: studying the code, changing it, trying the program, checks, the review, findings and the run's closing. A message about code names the part of the program involved, what that part does, and what the change is for. Example: "It changed the part that receives the operating system's signal and hands it to the part that processes it, so that this part can use it." A message about trying the program says what was tried and, when it found a problem, what the problem is. A message about checks says what was checked and, on failure, what failed. A message about the review or a finding says what it is about. File names and texts from the run may appear when they make the description more precise. Messages remain faithful to what the run actually did and never invent work. They are told in the chosen narrative language (English / Czech), and the language stamps of feature 438 still hold. The phase, kind icon, marks and counts of each bubble are unchanged.

A bubble first shows the fixed sentence and is replaced by the AI description when it arrives; with the AI unavailable or failing, or the per-run cap of 1 USD reached, the fixed sentence stays and the view keeps working. The same bubble content is described only once (cache). Tests drive the description with a stubbed AI runner (no real AI call in tests) on a replayed real run and cover: every kind of bubble, replacement, fallback on failure, the cap, the cache, and both languages.

## Decisions

- The fix applies to every kind of message of the Narrative view, not only code changes and probes: studying the code, changing it, trying the program, checks, the review, findings and the run's closing all say concretely what is happening - the maintainer wants the whole view to be informative (2026-12-01)
- The content of the messages is taken from every source it can be taken from, so that the best possible description can be composed - the goal is the best description, not a limited set of inputs (2026-12-01)
- The messages may be composed by AI (the app's existing `claude -p` runner); this replaces the "deterministic rules, no AI" choice of feature 438 (spec FR-012), and the README's "no AI, nothing leaves the machine" description of the view is updated to match - the best description cannot be composed by fixed rules (2026-12-01)
- The AI writes each message directly in the chosen narrative language (English / Czech); it is not written in English and then translated - one step and natural wording in each language (2026-12-01)
- The AI does not merely restate what the run did: it analyses it and describes and explains it better, so that the maintainer understands what is going on and why (2026-12-01)
- The descriptions use a cheap, fast model (Haiku 5.5, `claude-haiku-5-5`), are cached by the content of the bubble (the same bubble is never described twice), and are capped at 1 USD per run; once the cap is reached, further bubbles are not described - cost stays bounded over long runs (2026-12-01)
- A bubble shows today's fixed sentence at once and silently replaces it with the AI description when that arrives; if the AI fails, is unavailable, the cap is reached, or the description has not arrived yet, the fixed sentence stays - the view is never empty and never waits (2026-12-01)
- Messages may contain file names and texts from the run whenever that makes the description more precise; there is no filter that removes or rejects them - a precise description matters more than keeping such details out (2026-12-01)

## Log

- 2026-12-01 — created (source manual)
- 2026-12-01 — moved to Next position 1
- 2026-12-01 — planning conversation, auto-applied: The maintainer's second example (2026-12-01)
- 2026-12-01 — planning conversation, auto-applied: Source of the maintainer's second example
- 2026-12-01 — planning conversation, auto-applied: The maintainer's example: probe messages have the same defect (2026-12-01)
- 2026-12-01 — planning conversation, auto-applied: The maintainer's answers to questions 1 and 2 (2026-12-01)
- 2026-12-01 — planning conversation, auto-applied: Decision 1: applies to every kind of message (2026-12-01)
- 2026-12-01 — planning conversation, auto-applied: The maintainer's answers (2026-12-01): AI yes, written directly in the chosen language, AI analyses and explains
- 2026-12-01 — planning conversation, auto-applied: The maintainer agreed to model, cache, cap and fallback (2026-12-01)
- 2026-12-01 — planning conversation, auto-applied: Testable form of the decisions on fallback, cap and cache (2026-12-01)
- 2026-12-01 — planning conversation, auto-applied: The maintainer's answer to the leak-guard question (2026-12-01)
- 2026-12-01 — planning conversation, auto-applied: Drop the 'no file names' wish - superseded by the maintainer's decision (2026-12-01)
- 2026-12-01 — planning conversation, auto-applied: Drop the no-leak rule and its test - superseded by the maintainer's decision (2026-12-01)
