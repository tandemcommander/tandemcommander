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

A bubble first shows the fixed sentence and is replaced by the AI description when it arrives; with the AI unavailable or failing, the fixed sentence stays and the view keeps working. There is no spending cap. The same bubble content is described only once (cache). Tests drive the description with a stubbed AI runner (no real AI call in tests) on a replayed real run and cover: every kind of bubble, replacement, fallback on failure, the cache, and both languages.

## Decisions

- The fix applies to every kind of message of the Narrative view, not only code changes and probes: studying the code, changing it, trying the program, checks, the review, findings and the run's closing all say concretely what is happening - the maintainer wants the whole view to be informative (2026-12-01)
- The content of the messages is taken from every source it can be taken from, so that the best possible description can be composed - the goal is the best description, not a limited set of inputs (2026-12-01)
- The messages may be composed by AI (the app's existing `claude -p` runner); this replaces the "deterministic rules, no AI" choice of feature 438 (spec FR-012), and the README's "no AI, nothing leaves the machine" description of the view is updated to match - the best description cannot be composed by fixed rules (2026-12-01)
- The AI writes each message directly in the chosen narrative language (English / Czech); it is not written in English and then translated - one step and natural wording in each language (2026-12-01)
- The AI does not merely restate what the run did: it analyses it and describes and explains it better, so that the maintainer understands what is going on and why (2026-12-01)
- The descriptions use a cheap, fast model (Haiku 5.5, `claude-haiku-5-5`), are cached by the content of the bubble (the same bubble is never described twice), and are capped at 1 USD per run; once the cap is reached, further bubbles are not described - cost stays bounded over long runs (2026-12-01)
- A bubble shows today's fixed sentence at once and silently replaces it with the AI description when that arrives; if the AI fails, is unavailable, the cap is reached, or the description has not arrived yet, the fixed sentence stays - the view is never empty and never waits (2026-12-01)
- Messages may contain file names and texts from the run whenever that makes the description more precise; there is no filter that removes or rejects them - a precise description matters more than keeping such details out (2026-12-01)
- There is no spending cap per run: the 1 USD cap of the decision on model and cache above is dropped and bubbles are always described - runs mostly go through a subscription (2026-12-01)

## Approach

Where things are (at 63b13e7c):
- The narrative is computed in the browser: `packages/web/src/features/live/narrative-model.ts` builds `NarrativeBeat`s with `packages/shared/src/runs/run-narrative.ts` and tells them with the fixed sentence tables; `narrative-view.tsx` draws them. Each beat already has a stable `key` (the id of its first story entry, `run-narrative.ts:55-56`).
- AI runs only on the server: `packages/server/src/ai/runner.ts` (`claude -p`, read-only tools, budget cap, stdin prompt, `--json-schema`, tests replace claude via `BACKLOG_APP_CLAUDE`, :23-24).

Idea:
1. **Server: a narrative describer.** It watches the live run's story or trace. When a beat is finished (no step in flight), it builds an input from every source available for it (decision 2): the beat's story entries and the trace lines behind them (the agent's texts, tool inputs and results, edits/diffs, probe and check output), plus the item (`desc.md`), the feature's spec / plan / tasks / fix-log, and the phase. It asks `claude-haiku-5-5` for one description in the chosen narrative language. The prompt tells the model to analyse and explain, not restate (decision 5), and never to claim work the inputs do not show.
2. **Its own queue, not the job slot.** `runner.ts` allows one job at a time (`409 busy`, :17). Narrative descriptions must not block the item chat or other jobs, nor be blocked by them. Reuse the runner's process and stream parsing, but give the describer its own sequential queue, and do not count it as a job.
3. **Cache and cap.** Key = run + beat key + a hash of the beat's content + language; stored in the app's state folder next to the run, so a reload or a second browser does not pay again. A per-run spend counter (from the `result` event's reported cost) stops new requests at 1 USD (decision 6).
4. **Delivery.** Publish `narrative.described` (run, beat key, language, text) on the existing event stream, plus a GET that returns all known descriptions of a run for a client that connects late. `narrative-model.ts` overlays a description on the beat with that key; any beat without one keeps the fixed sentence (decision 7).
5. **Language switch.** Switching the narrative language shows the fixed sentences in the new language at once, then describes the visible finished beats in that language (cached separately).
6. **Docs.** Update the README (`:48-62`) and the file comment of `run-narrative.ts` (:4-16). Record in the feature's spec that FR-012 of 438 is replaced by this item's decision 3.

Risks and what to measure first:
- Measure on one real past run (a trace in `.agent-traces/`): how many beats it has, the input size per beat, and the cost per description with Haiku. This shows whether 1 USD covers a typical run. If it does not, report it in the fix-log; the cap stays as decided.
- Latency: a running beat keeps its fixed sentence; only a finished beat is described, so a growing beat is never described twice.
- Inputs can be large (diffs, probe logs): trim each source to a fixed size, keeping the beginning and the end. Never drop a whole source silently; mention the trim in the prompt.
- Tests: stub claude via `BACKLOG_APP_CLAUDE` and replay a real trace. Check every beat kind, overlay and fallback (stub fails or times out), the cap, the cache (second request not made), both languages, and late-joining clients. The existing tests of the fixed sentences (`shared/test/run-narrative.test.ts`, `web/test/narrative-stamps.test.ts`) stay green.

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
- 2026-12-01 — planning conversation, auto-applied: The maintainer asked to fill in Approach (2026-12-01)
- 2026-12-01 — planning conversation, auto-applied: The maintainer cancelled the 1 USD cap (2026-12-01)
- 2026-12-01 — planning conversation, auto-applied: Cap dropped by the maintainer (2026-12-01)
