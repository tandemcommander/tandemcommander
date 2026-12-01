// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file The narrative of a run (feature 438, `specs/438-live-run-narrative/contracts/narrative-rules.md`):
 * the story of a run (feature 415) retold the way a person explains it to a manager - a short
 * sequence of plain-language messages ("beats"), one per phase and one per stretch of the same kind
 * of work within a phase. Routine steps (reading, searching, to-do updates, the agent's own words)
 * join the current beat and never start one, except as the first work of a phase ("it studies the
 * code"). A beat is language-neutral data - its kind, phase, counts and outcome - and is told in a
 * language by {@link tellBeat}; the reader's page stamps each beat with the language in effect when
 * it first told it ({@link LanguageStamps}), so a switch changes only the beats told after it.
 *
 * The rules read only what the story recorded, never invent: no tool name, path, command or label
 * word reaches a message.
 */

import type { NarrativeLanguage } from "../schemas/app-state.ts";
import type { Phase } from "../schemas/runs.ts";
import type { StoryEntry } from "./run-story.ts";

/** The kind of work a beat tells. */
export type BeatKind =
  | "phase"
  | "study"
  | "edit"
  | "build"
  | "check"
  | "probe"
  | "review"
  | "agent"
  | "docs"
  | "commit"
  | "backlog"
  | "translate"
  | "lookup"
  | "decision"
  | "limit"
  | "restart"
  | "problem"
  | "stop";

/** How a beat is drawn: normal progress, done, a warning, an open failure, a pause. */
export type BeatTone = "progress" | "ok" | "warn" | "fail" | "pause";

/**
 * The outcome of one counted step: passed, an open failure, a failure a later step fixed, a planned
 * failure (measuring the problem, a negative control), a warning (it did not go through cleanly),
 * done but asking for the maintainer's attention (a new Inbox item, a person step), still running.
 */
export type BeatMark = "ok" | "fail" | "fixed" | "expected" | "warn" | "attention" | "running";

/** One message of the narrative, before it is told in a language. */
export interface NarrativeBeat {
  /** Stable key: the id of its first story entry. */
  key: string;
  /** The kind of work. */
  kind: BeatKind;
  /** The phase it belongs to (a phase beat: the phase it starts). */
  phase: Phase;
  /** How it is drawn. */
  tone: BeatTone;
  /** A step of it is still in flight. */
  running: boolean;
  /** One mark per counted step, in order (empty for phase and study beats). */
  marks: BeatMark[];
  /** Counted steps: marks, edits of an edit beat, reads of a study beat. */
  count: number;
  /** When it began (ISO), if known. */
  at: string | null;
  /** When its last step ended (ISO), if known. */
  endedAt: string | null;
}

/** The phases of an item's flow the stepper of a phase beat shows, in order. */
export const NARRATIVE_FLOW: readonly Phase[] = [
  "measure",
  "specify",
  "clarify",
  "plan",
  "tasks",
  "analyze",
  "implement",
  "verify",
  "review",
  "close",
  "merge",
];

/** Kinds whose steps are counted with a mark each. */
const MARKED = new Set<BeatKind>([
  "edit",
  "build",
  "check",
  "probe",
  "review",
  "agent",
  "docs",
  "commit",
  "backlog",
  "translate",
  "lookup",
  "decision",
  "limit",
  "restart",
  "problem",
  "stop",
]);

/** The phases in which the run writes documents rather than code. */
const DOC_PHASES = new Set<Phase>([
  "specify",
  "clarify",
  "plan",
  "tasks",
  "analyze",
  "close",
  "merge",
  "done",
]);

/** Beat kinds of the story's actions, by label (anything else is routine). */
const ACTION_KINDS: Readonly<Partial<Record<StoryEntry["label"], BeatKind>>> = {
  BUILD: "build",
  TEST: "check",
  CHECK: "check",
  PROBE: "probe",
  SCREENSHOT: "probe",
  "SPEC KIT": "docs",
  COMMIT: "commit",
  BACKLOG: "backlog",
  TRANSLATE: "translate",
  WEB: "lookup",
  STOP: "stop",
};

/**
 * The beat kind of a story entry, or null for a routine step.
 *
 * @param e - The entry (not a phase).
 * @returns The kind, or null.
 */
function kindOf(e: StoryEntry): BeatKind | null {
  let kind: BeatKind | null;
  switch (e.kind) {
    case "limit":
      return "limit";
    case "attempt":
      return "restart";
    case "group":
      // Before and after the code, edits write the feature's documents; while the code is worked on,
      // only an edit of a source file is a change of the code - a note, the feature's records or a
      // temporary file is routine (review of 438: a scratch note while measuring read "It changed
      // the code").
      kind = e.label !== "EDIT" ? null : DOC_PHASES.has(e.phase) ? "docs" : e.sourceEdit ? "edit" : null;
      break;
    case "agent":
      kind = e.label === "REVIEW" ? "review" : "agent";
      break;
    case "message":
      kind = e.label === "DECISION" ? "decision" : e.label === "REVIEW" ? "review" : null;
      break;
    case "action":
      kind = ACTION_KINDS[e.label] ?? null;
      // A Spec Kit step outside the document phases only starts a phase the phase beat tells.
      if (kind === "docs" && !DOC_PHASES.has(e.phase)) kind = null;
      break;
    default:
      kind = null;
  }
  // A routine step that went wrong and stays wrong is a problem of its own (an error turn, a
  // failed command nothing later passed).
  if (kind === null && e.outcome === "fail" && (e.label === "ERROR" || (e.critical && !e.resolved)))
    return "problem";
  return kind;
}

/** Labels whose planned failures the story keeps as warnings (a negative control, a measurement). */
const PLANNED_LABELS = new Set<StoryEntry["label"]>(["BUILD", "TEST", "CHECK", "PROBE"]);

/**
 * The notes `RunStory` gives a planned failure (`run-story.ts`, the result of a call meant to fail
 * or failing while the problem is measured): such a step is "expected", not a warning.
 */
const PLANNED_NOTE = /failed while measuring the problem|failed, as intended/;

/**
 * The mark of a counted step.
 *
 * @param e - The entry.
 * @returns The mark.
 */
function markOf(e: StoryEntry): BeatMark {
  // A message that reports a problem (a review's MUST finding) is its failure until resolved.
  if (e.kind === "message" && e.critical) return e.resolved ? "fixed" : "fail";
  switch (e.outcome) {
    case "running":
      return "running";
    case "warn":
      return PLANNED_LABELS.has(e.label) && PLANNED_NOTE.test(e.title) ? "expected" : "warn";
    case "fail":
      // A failure the run does not count as critical (a helper's error) is still no success
      // (review 2); planned failures reach the story as warnings with their note.
      return e.resolved ? "fixed" : e.critical ? "fail" : "warn";
    default:
      // Done, but it asks for the maintainer's attention (a new item, a person step).
      return e.critical && !e.resolved ? "attention" : "ok";
  }
}

/** A beat being built. */
interface Draft {
  /** The beat. */
  beat: NarrativeBeat;
  /** A routine or edit step of it is still running. */
  busy: boolean;
}

/**
 * Starts a beat.
 *
 * @param kind - Its kind.
 * @param e - Its first entry.
 * @returns The draft.
 */
function open(kind: BeatKind, e: StoryEntry): Draft {
  return {
    beat: {
      key: e.id,
      kind,
      phase: e.phase,
      tone: "ok",
      running: false,
      marks: [],
      count: 0,
      at: e.at,
      endedAt: null,
    },
    busy: false,
  };
}

/**
 * Adds a step to a beat.
 *
 * @param draft - The beat.
 * @param e - The step.
 * @param counted - The step counts (not a routine step joining another beat).
 */
function add(draft: Draft, e: StoryEntry, counted: boolean): void {
  const beat = draft.beat;
  beat.endedAt = e.endedAt ?? e.at ?? beat.endedAt;
  if (!counted) return;
  if (beat.kind === "edit" && e.kind === "group") {
    // One mark per edit; a call the tool refused and the agent repeated is routine, not a warning; a
    // call cut off by a restart (the group no longer runs) is not running (review 2).
    const groupRuns = e.outcome === "running";
    for (const child of e.children)
      beat.marks.push(groupRuns && child.outcome === "running" ? "running" : "ok");
    for (let i = e.children.length; i < e.childCount; i++) beat.marks.push("ok");
    beat.count = beat.marks.length;
    return;
  }
  if (MARKED.has(beat.kind)) {
    beat.marks.push(markOf(e));
    beat.count = beat.marks.length;
    return;
  }
  // Edits and reads: their number of calls (a group holds several).
  beat.count += e.kind === "group" ? Math.max(1, e.childCount) : 1;
  if (e.outcome === "running") draft.busy = true;
}

/**
 * The tone and running state of a finished draft.
 *
 * @param draft - The draft.
 * @param last - It is the newest beat.
 * @returns The beat.
 */
function finish(draft: Draft, last: boolean): NarrativeBeat {
  const beat = draft.beat;
  const marks = beat.marks;
  beat.running = marks.includes("running") || (draft.busy && last);
  if (beat.kind === "phase") beat.tone = beat.phase === "stopped" ? "fail" : "ok";
  else if (beat.kind === "stop" || beat.kind === "problem") beat.tone = "fail";
  else if (beat.kind === "limit") beat.tone = "pause";
  else if (beat.kind === "restart") beat.tone = "warn";
  else if (marks.includes("fail")) beat.tone = "fail";
  else if (beat.running) beat.tone = "progress";
  else if (marks.includes("fixed") || marks.includes("warn") || marks.includes("attention"))
    beat.tone = "warn";
  else beat.tone = "ok";
  return beat;
}

/**
 * The narrative of a run: its story entries retold as beats.
 *
 * @param entries - The story's entries, oldest first (`RunStory.view()`).
 * @returns The beats, oldest first; fresh objects on every call.
 */
export function narrate(entries: readonly StoryEntry[]): NarrativeBeat[] {
  const drafts: Draft[] = [];
  let current: Draft | null = null;
  for (const e of entries) {
    if (e.kind === "phase") {
      current = open("phase", e);
      current.beat.endedAt = e.at;
      drafts.push(current);
      continue;
    }
    if (current === null) {
      // A run's first phase has no phase line of its own (the story starts in it): tell it first.
      current = open("phase", e);
      current.beat.key = `${e.id}:phase`;
      current.beat.endedAt = e.at;
      drafts.push(current);
    }
    const kind = kindOf(e);
    const samePhase = current !== null && current.beat.phase === e.phase;
    if (kind === null) {
      // A routine step joins the work of its phase; reading as the phase's first work is "studying".
      const reading = e.kind === "group" && e.label === "READ";
      if (samePhase && !(reading && current.beat.kind === "phase")) {
        add(current, e, reading && current.beat.kind === "study");
        continue;
      }
      current = open(reading ? "study" : "phase", e);
      if (!reading) current.beat.phase = e.phase;
      drafts.push(current);
      add(current, e, reading);
      continue;
    }
    if (!current || !samePhase || current.beat.kind !== kind) {
      current = open(kind, e);
      drafts.push(current);
    }
    add(current, e, true);
  }
  return drafts.map((d, i) => finish(d, i === drafts.length - 1));
}

/** The counts of a beat's marks. */
export interface BeatCounts {
  /** All counted steps. */
  total: number;
  /** Passed. */
  ok: number;
  /** Open failures. */
  fail: number;
  /** Failures fixed later. */
  fixed: number;
  /** Planned failures. */
  expected: number;
  /** Warnings. */
  warn: number;
  /** Done, for the maintainer's attention. */
  attention: number;
  /** Still running. */
  running: number;
}

/**
 * The counts of a beat.
 *
 * @param beat - The beat.
 * @returns The counts.
 */
export function beatCounts(beat: NarrativeBeat): BeatCounts {
  const counts: BeatCounts = {
    total: beat.count,
    ok: 0,
    fail: 0,
    fixed: 0,
    expected: 0,
    warn: 0,
    attention: 0,
    running: 0,
  };
  for (const m of beat.marks) counts[m]++;
  return counts;
}

/** A beat told in a language. */
export interface ToldBeat {
  /** The message: one or two plain sentences. */
  text: string;
  /** The count line of the graphic ("5 checks · 4 passed · 1 failed"), or empty. */
  caption: string;
}

/** One language: phase names, phase sentences, plural forms and the sentences of the work. */
interface Language {
  /** Short phase names (the chip). */
  phaseNames: Readonly<Record<Phase, string>>;
  /** What a phase does and why. */
  phaseTexts: Readonly<Record<Phase, string>>;
  /** Tells a work beat. */
  tell: (beat: NarrativeBeat, c: BeatCounts) => string;
  /** The count line. */
  caption: (beat: NarrativeBeat, c: BeatCounts) => string;
}

/**
 * English plural.
 *
 * @param n - The number.
 * @param one - The singular.
 * @param many - The plural.
 * @returns The word.
 */
function en(n: number, one: string, many: string): string {
  return n === 1 ? one : many;
}

/**
 * Czech plural: 1, 2-4, 5 and more (and 0).
 *
 * @param n - The number.
 * @param forms - The three forms.
 * @returns The word.
 */
function cs(n: number, forms: readonly [string, string, string]): string {
  return n === 1 ? forms[0] : n >= 2 && n <= 4 ? forms[1] : forms[2];
}

/**
 * Joins the non-empty parts of a count line.
 *
 * @param parts - The parts.
 * @returns The line.
 */
function line(parts: (string | false)[]): string {
  return parts.filter((p): p is string => Boolean(p)).join(" · ");
}

/** English. */
const ENGLISH: Language = {
  phaseNames: {
    starting: "Starting",
    selection: "Choosing the item",
    measure: "Checking the problem",
    specify: "Specification",
    clarify: "Open questions",
    plan: "Design",
    tasks: "Tasks",
    analyze: "Consistency check",
    implement: "Implementation",
    verify: "Verification",
    review: "Review",
    close: "Closing",
    merge: "Merging",
    done: "Finished",
    stopped: "Stopped",
    triage: "Sorting the Inbox",
  },
  phaseTexts: {
    starting: "The run is starting up.",
    selection: "It picks the item to work on and locks it, so that no other run takes it at the same time.",
    measure:
      "First it checks that the problem still exists in today's code - so that the work fixes something real.",
    specify:
      "The problem is understood. Now it writes down exactly what the change must do: the specification.",
    clarify: "It settles the open questions of the specification, so that nothing is left to guesswork.",
    plan: "Next it designs the solution: which parts change and how they fit together.",
    tasks: "The design is ready. Now it breaks the work into small tasks that can each be checked.",
    analyze: "Before writing any code it checks that the specification, the design and the tasks agree.",
    implement: "Now the change itself is being written.",
    verify: "The change is written. Next the program must prove that it works: it is built and tested.",
    review: "An independent reviewer now examines the change and tries to prove it wrong.",
    close: "The work holds up. Now it closes the item and writes down what was done.",
    merge: "Last step: the finished work joins the main line of the project.",
    done: "Done - the item is finished.",
    stopped: "The run stopped: something needs the maintainer's decision, so the item is put on hold.",
    triage: "It sorts the new ideas and reports waiting in the Inbox.",
  },
  tell(beat, c) {
    const n = c.total;
    switch (beat.kind) {
      case "study":
        return beat.running
          ? "It reads the code to understand how things work now."
          : "It studied the code to understand how things work now.";
      case "edit":
        return beat.running ? "It is writing the change in the code." : "It changed the code.";
      case "build":
        if (c.fail > 0) return "The build failed - the run has to find out why and fix it.";
        if (c.running > 0) return "It builds the program to see that the change compiles…";
        if (c.fixed > 0) return "A build failed, a later one succeeded.";
        if (c.expected > 0) return "The build fails as expected - that confirms the problem.";
        if (c.warn > 0) return "A build did not finish cleanly.";
        return "The program builds without errors.";
      case "check":
        if (c.fail > 0)
          return `${n} ${en(n, "check", "checks")}: ${c.fail} failed - the run must look into it.`;
        if (c.running > 0)
          return `Running ${n} ${en(n, "check", "checks")} to verify the change…${c.ok > 0 ? ` ${c.ok} passed so far.` : ""}`;
        if (c.fixed > 0)
          return `${n} ${en(n, "check", "checks")}: a failure was fixed and the checks pass now.`;
        if (c.expected > 0)
          return `${n} ${en(n, "check", "checks")}: ${c.expected} failed as expected, which shows the problem is real.`;
        if (c.warn > 0) return `${n} ${en(n, "check", "checks")}: ${c.warn} did not finish cleanly.`;
        return n === 1 ? "The check passed." : `All ${n} checks passed.`;
      case "probe":
        if (c.fail > 0) return "Trying the program the way a person uses it found a problem.";
        if (c.running > 0) return "It tries the program the way a person would use it…";
        if (c.fixed > 0) return "Trying the program found a problem; it is fixed and the program now works.";
        if (c.expected > 0) return "Trying the program shows the problem, as expected.";
        if (c.warn > 0) return "Trying the program did not finish cleanly.";
        return "It tried the program the way a person would use it.";
      case "review":
        if (c.fail > 0)
          return "The reviewer found problems that must be fixed before the work can be closed.";
        if (c.running > 0) return "An independent reviewer examines the change and looks for mistakes…";
        if (c.fixed > 0) return "The problems the reviewer found are fixed.";
        if (c.warn > 0) return "The review did not finish cleanly.";
        return "The independent review is finished.";
      case "agent":
        if (c.running > 0) return "A helper is working on a part of the task…";
        if (c.warn > 0 || c.fail > 0) return "A helper ran into a problem.";
        return n === 1 ? "A helper finished a part of the task." : `Helpers finished ${n} parts of the task.`;
      case "docs":
        if (c.running > 0) return "It works on the feature's documents…";
        if (c.warn > 0 || c.fail > 0) return "Work on the feature's documents did not go through cleanly.";
        return "The feature's documents are updated.";
      case "commit":
        if (c.running > 0) return "It saves the work so far…";
        if (c.warn > 0 || c.fail > 0) return "Saving the work did not go through.";
        return n === 1 ? "It saved the work so far." : `It saved the work so far (${n} times).`;
      case "backlog":
        if (c.warn > 0 || c.fail > 0) return "A change to the backlog did not go through.";
        return c.attention > 0
          ? "It recorded something new in the backlog for the maintainer to look at."
          : "It updated the backlog.";
      case "translate":
        if (c.running > 0) return "It translates the program's new texts into the other languages…";
        if (c.warn > 0 || c.fail > 0) return "Translating the new texts did not go through.";
        return "The program's new texts are translated.";
      case "lookup":
        if (c.warn > 0 || c.fail > 0) return "A look-up on the web did not work.";
        return "It looked something up on the web.";
      case "decision":
        return n === 1
          ? "It made a decision and wrote down why."
          : `It made ${n} decisions and wrote down why.`;
      case "limit":
        return "Paused: the usage limit was reached. The run waits and then continues.";
      case "restart":
        return "The run continues after an interruption.";
      case "problem":
        return `Something went wrong${n > 1 ? ` (${n} times)` : ""}; the run has to deal with it.`;
      case "stop":
        return "The run stops here and records why.";
      default:
        return "";
    }
  },
  caption(beat, c) {
    const n = c.total;
    const results = [
      c.ok > 0 && `${c.ok} passed`,
      c.fail > 0 && `${c.fail} failed`,
      c.fixed > 0 && `${c.fixed} fixed later`,
      c.expected > 0 && `${c.expected} failed as expected`,
      c.warn > 0 && `${c.warn} with a warning`,
      c.attention > 0 && `${c.attention} for the maintainer`,
      c.running > 0 && `${c.running} running`,
    ];
    switch (beat.kind) {
      case "phase":
        return "";
      case "study":
        return `${n} ${en(n, "place read", "places read")}`;
      case "edit":
        return `${n} ${en(n, "edit", "edits")}`;
      case "build":
        return line([`${n} ${en(n, "build", "builds")}`, ...results]);
      case "check":
        return line([`${n} ${en(n, "check", "checks")}`, ...results]);
      case "probe":
        return line([`${n} ${en(n, "try", "tries")}`, ...results]);
      default:
        return n > 1 || c.fail > 0 || c.fixed > 0
          ? line([`${n} ${en(n, "step", "steps")}`, ...results.slice(1)])
          : "";
    }
  },
};

/** Czech. */
const CZECH: Language = {
  phaseNames: {
    starting: "Start",
    selection: "Výběr položky",
    measure: "Ověření problému",
    specify: "Specifikace",
    clarify: "Otevřené otázky",
    plan: "Návrh",
    tasks: "Úkoly",
    analyze: "Kontrola souladu",
    implement: "Implementace",
    verify: "Ověřování",
    review: "Posudek",
    close: "Uzavření",
    merge: "Sloučení",
    done: "Hotovo",
    stopped: "Zastaveno",
    triage: "Třídění schránky",
  },
  phaseTexts: {
    starting: "Běh se spouští.",
    selection: "Vybírá položku k práci a zamyká ji, aby ji současně nevzal jiný běh.",
    measure:
      "Nejdřív ověřuje, že problém v dnešním kódu stále existuje – aby práce opravovala něco skutečného.",
    specify: "Problém je pochopený. Teď přesně sepisuje, co má změna dělat: specifikaci.",
    clarify: "Vyjasňuje otevřené otázky specifikace, aby nic nezůstalo na odhadu.",
    plan: "Dál navrhuje řešení: které části se změní a jak do sebe zapadnou.",
    tasks: "Návrh je hotový. Teď rozděluje práci na malé úkoly, z nichž každý jde ověřit.",
    analyze: "Než začne psát kód, kontroluje, že specifikace, návrh a úkoly spolu souhlasí.",
    implement: "Teď se píše samotná změna.",
    verify: "Změna je napsaná. Teď musí program prokázat, že funguje: sestavuje se a testuje.",
    review: "Nezávislý posuzovatel teď změnu prověřuje a snaží se najít chybu.",
    close: "Práce obstála. Teď uzavírá položku a zapisuje, co se udělalo.",
    merge: "Poslední krok: hotová práce se připojuje do hlavní větve projektu.",
    done: "Hotovo – položka je dokončená.",
    stopped: "Běh se zastavil: něco potřebuje rozhodnutí správce, a tak je položka odložená.",
    triage: "Třídí nové nápady a hlášení, které čekají ve schránce.",
  },
  tell(beat, c) {
    const n = c.total;
    const checks = cs(n, ["kontrola", "kontroly", "kontrol"]);
    switch (beat.kind) {
      case "study":
        return beat.running
          ? "Čte kód, aby pochopil, jak věci fungují teď."
          : "Prostudoval kód, aby pochopil, jak věci fungují teď.";
      case "edit":
        return beat.running ? "Píše změnu v kódu." : "Upravil kód.";
      case "build":
        if (c.fail > 0) return "Sestavení selhalo – běh musí zjistit proč a opravit to.";
        if (c.running > 0) return "Sestavuje program, aby ověřil, že se změna přeloží…";
        if (c.fixed > 0) return "Jedno sestavení selhalo, pozdější už prošlo.";
        if (c.expected > 0) return "Sestavení podle očekávání selhává – to potvrzuje problém.";
        if (c.warn > 0) return "Sestavení neskončilo čistě.";
        return "Program se sestaví bez chyb.";
      case "check":
        if (c.fail > 0)
          return `${n} ${checks}: ${c.fail} ${cs(c.fail, ["selhala", "selhaly", "selhalo"])} – běh to musí prověřit.`;
        if (c.running > 0)
          return `Spouští ${n} ${cs(n, ["kontrolu", "kontroly", "kontrol"])} k ověření změny…${
            c.ok > 0 ? ` Zatím ${c.ok} ${cs(c.ok, ["prošla", "prošly", "prošlo"])}.` : ""
          }`;
        if (c.fixed > 0) return `${n} ${checks}: selhání bylo opraveno a kontroly teď procházejí.`;
        if (c.expected > 0)
          return `${n} ${checks}: ${c.expected} ${cs(c.expected, ["selhala", "selhaly", "selhalo"])} podle očekávání – to ukazuje, že problém je skutečný.`;
        if (c.warn > 0)
          return `${n} ${checks}: ${c.warn} ${cs(c.warn, ["neskončila", "neskončily", "neskončilo"])} čistě.`;
        return n === 1 ? "Kontrola prošla." : `Všechny kontroly prošly (${n}).`;
      case "probe":
        if (c.fail > 0) return "Zkouška programu tak, jak ho používá člověk, našla problém.";
        if (c.running > 0) return "Zkouší program tak, jak by ho používal člověk…";
        if (c.fixed > 0) return "Zkouška programu našla problém; je opravený a program teď funguje.";
        if (c.expected > 0) return "Zkouška programu podle očekávání ukazuje problém.";
        if (c.warn > 0) return "Zkouška programu neskončila čistě.";
        return "Vyzkoušel program tak, jak by ho používal člověk.";
      case "review":
        if (c.fail > 0) return "Posuzovatel našel problémy, které se musí opravit, než se práce uzavře.";
        if (c.running > 0) return "Nezávislý posuzovatel prověřuje změnu a hledá chyby…";
        if (c.fixed > 0) return "Problémy, které posuzovatel našel, jsou opravené.";
        if (c.warn > 0) return "Posudek neskončil čistě.";
        return "Nezávislý posudek je hotový.";
      case "agent":
        if (c.running > 0) return "Pomocník pracuje na části úkolu…";
        if (c.warn > 0 || c.fail > 0) return "Pomocník narazil na problém.";
        return n === 1 ? "Pomocník dokončil část úkolu." : `Pomocníci dokončili části úkolu (${n}).`;
      case "docs":
        if (c.running > 0) return "Pracuje na dokumentech funkce…";
        if (c.warn > 0 || c.fail > 0) return "Práce na dokumentech funkce neprošla čistě.";
        return "Dokumenty funkce jsou aktualizované.";
      case "commit":
        if (c.running > 0) return "Ukládá dosavadní práci…";
        if (c.warn > 0 || c.fail > 0) return "Uložení práce neprošlo.";
        return n === 1 ? "Uložil dosavadní práci." : `Uložil dosavadní práci (${n}×).`;
      case "backlog":
        if (c.warn > 0 || c.fail > 0) return "Změna backlogu neprošla.";
        return c.attention > 0
          ? "Zapsal do backlogu něco nového, na co se má správce podívat."
          : "Aktualizoval backlog.";
      case "translate":
        if (c.running > 0) return "Překládá nové texty programu do dalších jazyků…";
        if (c.warn > 0 || c.fail > 0) return "Překlad nových textů neprošel.";
        return "Nové texty programu jsou přeložené.";
      case "lookup":
        if (c.warn > 0 || c.fail > 0) return "Vyhledání na webu nevyšlo.";
        return "Něco si vyhledal na webu.";
      case "decision":
        return n === 1 ? "Rozhodl se a zapsal proč." : `Učinil ${n} rozhodnutí a zapsal proč.`;
      case "limit":
        return "Pauza: byl dosažen limit použití. Běh počká a pak pokračuje.";
      case "restart":
        return "Běh pokračuje po přerušení.";
      case "problem":
        return `Něco se nepovedlo${n > 1 ? ` (${n}×)` : ""}; běh se s tím musí vypořádat.`;
      case "stop":
        return "Běh tady končí a zapisuje proč.";
      default:
        return "";
    }
  },
  caption(beat, c) {
    const n = c.total;
    const results = [
      c.ok > 0 && `úspěšné: ${c.ok}`,
      c.fail > 0 && `selhané: ${c.fail}`,
      c.fixed > 0 && `opravené později: ${c.fixed}`,
      c.expected > 0 && `selhané podle očekávání: ${c.expected}`,
      c.warn > 0 && `s varováním: ${c.warn}`,
      c.attention > 0 && `pro správce: ${c.attention}`,
      c.running > 0 && `běží: ${c.running}`,
    ];
    switch (beat.kind) {
      case "phase":
        return "";
      case "study":
        return `${n} ${cs(n, ["přečtené místo", "přečtená místa", "přečtených míst"])}`;
      case "edit":
        return `${n} ${cs(n, ["úprava", "úpravy", "úprav"])}`;
      case "build":
        return line([`${n} ${cs(n, ["sestavení", "sestavení", "sestavení"])}`, ...results]);
      case "check":
        return line([`${n} ${cs(n, ["kontrola", "kontroly", "kontrol"])}`, ...results]);
      case "probe":
        return line([`${n} ${cs(n, ["zkouška", "zkoušky", "zkoušek"])}`, ...results]);
      default:
        return n > 1 || c.fail > 0 || c.fixed > 0
          ? line([`${n} ${cs(n, ["krok", "kroky", "kroků"])}`, ...results.slice(1)])
          : "";
    }
  },
};

/** The languages. */
const LANGUAGES: Readonly<Record<NarrativeLanguage, Language>> = { en: ENGLISH, cs: CZECH };

/** The name of each language in itself (the language control). */
export const NARRATIVE_LANGUAGE_NAMES: Readonly<Record<NarrativeLanguage, string>> = {
  en: "English",
  cs: "Čeština",
};

/**
 * The short name of a phase.
 *
 * @param phase - The phase.
 * @param language - The language.
 * @returns The name.
 */
export function phaseName(phase: Phase, language: NarrativeLanguage): string {
  return LANGUAGES[language].phaseNames[phase];
}

/**
 * A beat told in a language.
 *
 * @param beat - The beat.
 * @param language - The language.
 * @returns The message and its count line.
 */
export function tellBeat(beat: NarrativeBeat, language: NarrativeLanguage): ToldBeat {
  const lang = LANGUAGES[language];
  if (beat.kind === "phase") return { text: lang.phaseTexts[beat.phase], caption: "" };
  const counts = beatCounts(beat);
  return { text: lang.tell(beat, counts), caption: lang.caption(beat, counts) };
}

/**
 * The language each beat of one run was first told in (feature 438, the maintainer's decision: a
 * switch applies from the next message on; a message shown keeps its language). The first call
 * for a key stamps the current language; later calls return the stamp, whatever is current.
 */
export class LanguageStamps {
  /** Stamps by beat key. */
  private readonly stamps = new Map<string, NarrativeLanguage>();

  /**
   * The language of a beat.
   *
   * @param key - The beat's key.
   * @param current - The language in effect now.
   * @returns The language the beat is told in.
   */
  languageOf(key: string, current: NarrativeLanguage): NarrativeLanguage {
    const known = this.stamps.get(key);
    if (known) return known;
    this.stamps.set(key, current);
    return current;
  }

  /**
   * Whether a beat has a stamp.
   *
   * @param key - The beat's key.
   * @returns True when stamped.
   */
  has(key: string): boolean {
    return this.stamps.has(key);
  }

  /**
   * Takes a stamp made elsewhere (stored earlier, another tab) unless the beat already has one: the
   * first stamp wins.
   *
   * @param key - The beat's key.
   * @param language - The stamp.
   */
  adopt(key: string, language: NarrativeLanguage): void {
    if (!this.stamps.has(key)) this.stamps.set(key, language);
  }

  /**
   * Every stamp.
   *
   * @returns Key and language pairs.
   */
  entries(): [string, NarrativeLanguage][] {
    return [...this.stamps];
  }

  /**
   * The number of beats stamped.
   *
   * @returns The count.
   */
  get size(): number {
    return this.stamps.size;
  }
}
