// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Tests of the narrative of a run (feature 438, `contracts/narrative-rules.md`): beats from
 * story entries (phases, routine steps joining, kinds), marks and tone (open, fixed and planned
 * failures, stops, limits, restarts, problems, reviews), both languages with Czech plurals, the
 * language stamps of the maintainer's decision, and the recorded trace of the e2e replay told
 * without a tool name, path or command.
 */

import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { describe, expect, it } from "vitest";
import {
  beatCounts,
  LanguageStamps,
  narrate,
  NARRATIVE_LANGUAGE_NAMES,
  phaseName,
  tellBeat,
  type NarrativeBeat,
} from "../src/runs/run-narrative.ts";
import { isDocumentPath, RunStory, type StoryEntry } from "../src/runs/run-story.ts";
import { normalizeTraceLine } from "../src/runs/trace-event.ts";
import type { TraceEvent } from "../src/schemas/runs.ts";
import { NARRATIVE_LANGUAGES, SettingsSchema } from "../src/schemas/app-state.ts";
import { attempt, call, eventsOf, result, say, turnEnd } from "./helpers/trace.ts";

/**
 * The story entries of trace lines.
 *
 * @param lines - Trace lines.
 * @param kind - Run kind.
 * @returns The entries.
 */
function entriesOf(lines: object[], kind: "item" | "triage" = "item"): StoryEntry[] {
  const s = new RunStory(kind);
  for (const e of eventsOf(lines)) s.apply(e);
  return s.view();
}

/**
 * The beats of trace lines.
 *
 * @param lines - Trace lines.
 * @param kind - Run kind.
 * @returns The beats.
 */
function beatsOf(lines: object[], kind: "item" | "triage" = "item"): NarrativeBeat[] {
  return narrate(entriesOf(lines, kind));
}

/**
 * The beats without phase beats.
 *
 * @param beats - Beats.
 * @returns The work beats.
 */
const work = (beats: NarrativeBeat[]) => beats.filter((b) => b.kind !== "phase");

/** Lines that bring a run into its implement phase (failures before it are measurements). */
const IMPLEMENTING = [call("k0", "Skill", { skill: "speckit-implement" })];

/**
 * A command and its result.
 *
 * @param id - The call id.
 * @param command - The command.
 * @param out - Its output.
 * @param isError - It failed.
 * @param description - Its description.
 * @returns Two lines.
 */
const run = (id: string, command: string, out: string, isError = false, description?: string) => [
  call(id, "Bash", description ? { command, description } : { command }),
  result(id, out, isError),
];

describe("narrate", () => {
  it("starts a beat per phase and tells the phase's first reads as studying", () => {
    const beats = beatsOf([
      call("r1", "Read", { file_path: "D:/repo/src/a.cpp" }),
      result("r1", "x"),
      call("r2", "Grep", { pattern: "foo" }),
      result("r2", "x"),
      ...IMPLEMENTING,
    ]);
    // The run's first phase is told first; the Spec Kit step only starts the implement phase.
    expect(beats.map((b) => b.kind)).toEqual(["phase", "study", "phase"]);
    expect(beats[0]!.phase).toBe("starting");
    expect(beats[1]!.count).toBe(2);
    expect(beats.at(-1)!.phase).toBe("implement");
  });

  it("lets routine steps join the current work instead of starting a beat", () => {
    const beats = work(
      beatsOf([
        ...IMPLEMENTING,
        call("e1", "Edit", { file_path: "D:/repo/src/a.cpp" }),
        result("e1", "ok"),
        call("r1", "Read", { file_path: "D:/repo/src/b.cpp" }),
        result("r1", "x"),
        ...run("g1", "git status --short", ""),
        call("e2", "Edit", { file_path: "D:/repo/src/b.cpp" }),
        result("e2", "ok"),
        say("Now the second file."),
      ]),
    );
    // One edit beat with both edits; the read, git and the message joined it.
    expect(beats.map((b) => b.kind)).toEqual(["edit"]);
    expect(beats[0]!.count).toBe(2);
    expect(beats[0]!.tone).toBe("ok");
    // One mark per edit (FR-004), the count line names them.
    expect(beats[0]!.marks).toEqual(["ok", "ok"]);
    expect(tellBeat(beats[0]!, "en").caption).toBe("2 edits");
  });

  it("counts checks with their outcomes and draws an open failure as a failure", () => {
    const beats = work(
      beatsOf([
        ...IMPLEMENTING,
        ...run("t1", "npm run check", "Tests  10 passed"),
        ...run("t2", "npx vitest run x", "Tests  1 failed", true),
        call("t3", "Bash", { command: "npx playwright test e2e/x.spec.ts" }),
      ]),
    );
    const checks = beats.find((b) => b.kind === "check")!;
    expect(checks.marks).toEqual(["ok", "fail", "running"]);
    expect(checks.tone).toBe("fail");
    expect(checks.running).toBe(true);
    const told = tellBeat(checks, "en");
    expect(told.text).toBe("3 checks: 1 failed - the run must look into it.");
    expect(told.caption).toBe("3 checks · 1 passed · 1 failed · 1 running");
  });

  it("tells checks in flight with what passed so far", () => {
    const checks = work(
      beatsOf([
        ...IMPLEMENTING,
        ...run("t1", "npm run check", "Tests  10 passed"),
        call("t2", "Bash", { command: "npm run check" }),
      ]),
    ).find((b) => b.kind === "check")!;
    expect(checks.tone).toBe("progress");
    expect(tellBeat(checks, "en").text).toBe("Running 2 checks to verify the change… 1 passed so far.");
    expect(tellBeat(checks, "cs").text).toBe("Spouští 2 kontroly k ověření změny… Zatím 1 prošla.");
  });

  it("tells a failure a later build fixed as fixed, not as an open failure", () => {
    const build = work(
      beatsOf([
        ...IMPLEMENTING,
        ...run("b1", "build.cmd", "BUILD FAILED", true),
        ...run("b2", "build.cmd", "BUILD SUCCEEDED"),
      ]),
    ).find((b) => b.kind === "build")!;
    expect(build.marks).toEqual(["fixed", "ok"]);
    expect(build.tone).toBe("warn");
    expect(tellBeat(build, "en").text).toBe("A build failed, a later one succeeded.");
    expect(tellBeat(build, "en").caption).toBe("2 builds · 1 passed · 1 fixed later");
  });

  it("keeps an open build failure until a later build passes", () => {
    const failed = work(beatsOf([...IMPLEMENTING, ...run("b1", "build.cmd", "BUILD FAILED", true)])).find(
      (b) => b.kind === "build",
    )!;
    expect(failed.tone).toBe("fail");
    expect(tellBeat(failed, "en").text).toBe("The build failed - the run has to find out why and fix it.");
    expect(tellBeat(failed, "cs").text).toBe("Sestavení selhalo – běh musí zjistit proč a opravit to.");
  });

  it("tells planned failures (a negative control, a measurement) as expected", () => {
    const control = work(
      beatsOf([
        ...IMPLEMENTING,
        ...run("t1", "npx vitest run x", "Tests  1 failed", true, "Run the negative control"),
      ]),
    ).find((b) => b.kind === "check")!;
    expect(control.marks).toEqual(["expected"]);
    expect(control.tone).toBe("ok");
    expect(tellBeat(control, "en").text).toContain("failed as expected");
    const measuring = work(
      beatsOf([
        ...run(
          "p1",
          "powershell -File tools\\run_on_hidden_desktop.ps1 -CommandLine x.ps1",
          "Rows: PASS 1, FAIL 3",
          true,
        ),
      ]),
    ).find((b) => b.kind === "probe")!;
    expect(measuring.marks).toEqual(["expected"]);
    expect(tellBeat(measuring, "en").text).toBe("Trying the program shows the problem, as expected.");
  });

  it("tells a limit as a pause, a restart as a warning and an error turn as a problem", () => {
    const beats = beatsOf([
      attempt(1),
      ...IMPLEMENTING,
      call("t1", "Bash", { command: "sleep 1" }),
      { type: "rate_limit_event", rate_limit_info: { status: "rejected" } },
      attempt(2, "usage-limit"),
      turnEnd(1, { input: 0, output: 0, read: 0, w5: 0, w1: 0 }, true),
    ]);
    const kinds = Object.fromEntries(beats.map((b) => [b.kind, b]));
    expect(kinds["limit"]?.tone).toBe("pause");
    expect(kinds["restart"]?.tone).toBe("warn");
    expect(kinds["problem"]?.tone).toBe("fail");
    expect(tellBeat(kinds["limit"]!, "en").text).toContain("usage limit");
    expect(tellBeat(kinds["restart"]!, "cs").text).toBe("Běh pokračuje po přerušení.");
  });

  it("tells a stop and the stop phase as failures", () => {
    const beats = beatsOf([
      ...IMPLEMENTING,
      ...run("s1", "bin/backlog.sh block x --reason 'y'", "blocked x"),
    ]);
    const stop = beats.find((b) => b.kind === "stop");
    const stopped = beats.find((b) => b.kind === "phase" && b.phase === "stopped");
    expect(stop?.tone).toBe("fail");
    expect(stopped?.tone).toBe("fail");
    expect(tellBeat(stopped!, "en").text).toContain("The run stopped");
  });

  it("tells a review, its MUST finding as a failure and the finding resolved as fixed", () => {
    const review = [
      ...IMPLEMENTING,
      call("a1", "Agent", { description: "Independent refute-first review", prompt: "x" }),
      result("a1", "Found 1 MUST finding."),
      say("Review 1 has 1 MUST finding: the switch loses a draft."),
    ];
    const open = work(beatsOf(review)).find((b) => b.kind === "review")!;
    expect(open.marks).toEqual(["ok", "fail"]);
    expect(open.tone).toBe("fail");
    expect(tellBeat(open, "en").text).toContain("must be fixed");
    const fixed = work(beatsOf([...review, say("Review 2 found no MUST.")])).find(
      (b) => b.kind === "review",
    )!;
    expect(fixed.marks).toEqual(["ok", "fixed"]);
    expect(fixed.tone).toBe("warn");
    expect(tellBeat(fixed, "en").text).toBe("The problems the reviewer found are fixed.");
  });

  it("tells a decision of the agent without quoting it", () => {
    const beats = work(beatsOf([...IMPLEMENTING, say("I chose the conservative option because x.")]));
    const decision = beats.find((b) => b.kind === "decision")!;
    expect(tellBeat(decision, "en").text).toBe("It made a decision and wrote down why.");
    expect(tellBeat(decision, "en").text).not.toContain("conservative");
  });

  it("tells a triage run", () => {
    const beats = beatsOf([...run("t1", "bin/backlog.sh list --json", "[]")], "triage");
    expect(beats[0]).toMatchObject({ kind: "phase", phase: "triage" });
    expect(tellBeat(beats[0]!, "en").text).toContain("Inbox");
    expect(tellBeat(beats[0]!, "cs").text).toContain("schránce");
    expect(phaseName("triage", "en")).toBe("Sorting the Inbox");
  });

  it("gives every beat a stable key as the story grows", () => {
    const lines = [...IMPLEMENTING, ...run("t1", "npm run check", "Tests  1 passed")];
    const before = beatsOf(lines);
    const after = beatsOf([
      ...lines,
      ...run("t2", "npm run check", "Tests  1 passed"),
      ...run("b1", "build.cmd", "BUILD SUCCEEDED"),
    ]);
    expect(after.slice(0, before.length).map((b) => b.key)).toEqual(before.map((b) => b.key));
    expect(after.find((b) => b.kind === "check")!.count).toBe(2);
  });

  it("never tells a failure as a success (review 2)", () => {
    // A helper (review) agent whose call ended with an error.
    const review = work(
      beatsOf([
        ...IMPLEMENTING,
        call("a1", "Agent", { description: "Independent refute-first review", prompt: "x" }),
        result("a1", "API Error: overloaded", true),
      ]),
    ).find((b) => b.kind === "review")!;
    expect(review.marks).toEqual(["warn"]);
    expect(review.tone).toBe("warn");
    expect(tellBeat(review, "en").text).toBe("The review did not finish cleanly.");
    expect(tellBeat(review, "cs").text).toBe("Posudek neskončil čistě.");
    // A commit that committed nothing.
    const commit = work(
      beatsOf([...IMPLEMENTING, ...run("c1", "git commit -m 'x'", "nothing to commit", true)]),
    ).find((b) => b.kind === "commit")!;
    expect(commit.marks).toEqual(["warn"]);
    expect(tellBeat(commit, "en").text).toBe("Saving the work did not go through.");
    expect(tellBeat(commit, "cs").text).toBe("Uložení práce neprošlo.");
    // A refused backlog change is not "something new for the maintainer".
    const backlog = work(
      beatsOf([
        ...IMPLEMENTING,
        ...run("n1", "bin/backlog.sh new --title 'A bug' --type bug", "refused: x", true),
      ]),
    ).find((b) => b.kind === "backlog")!;
    expect(backlog.marks).not.toContain("attention");
    expect(tellBeat(backlog, "en").text).toBe("A change to the backlog did not go through.");
    // A new Inbox item that went through asks for the maintainer's attention.
    const added = work(
      beatsOf([...IMPLEMENTING, ...run("n2", "bin/backlog.sh new --title 'A bug' --type bug", "a-bug")]),
    ).find((b) => b.kind === "backlog")!;
    expect(added.marks).toEqual(["attention"]);
    expect(tellBeat(added, "en").text).toBe(
      "It recorded something new in the backlog for the maintainer to look at.",
    );
    expect(tellBeat(added, "en").caption).toBe("");
    // For every kind, a warning or a failure never reads like the success sentence.
    for (const kind of ["review", "agent", "docs", "commit", "backlog", "translate", "lookup"] as const)
      for (const mark of ["warn", "fail"] as const) {
        const ok: NarrativeBeat = { ...review, kind, marks: ["ok"], count: 1, tone: "ok" };
        const bad: NarrativeBeat = { ...ok, marks: [mark], tone: mark === "fail" ? "fail" : "warn" };
        for (const language of NARRATIVE_LANGUAGES)
          expect(tellBeat(bad, language).text, `${kind} ${mark} ${language}`).not.toBe(
            tellBeat(ok, language).text,
          );
      }
  });

  it("does not keep an edit cut off by a restart running (review 2)", () => {
    const beats = beatsOf([
      attempt(1),
      ...IMPLEMENTING,
      call("e1", "Edit", { file_path: "D:/repo/src/a.cpp" }),
      attempt(2, "usage-limit"),
      ...run("b1", "build.cmd", "BUILD SUCCEEDED"),
    ]);
    const edit = beats.find((b) => b.kind === "edit")!;
    expect(edit.running).toBe(false);
    expect(edit.marks).toEqual(["ok"]);
    expect(tellBeat(edit, "en").text).toBe("It changed the code.");
  });

  it("tells only an edit of a source file as a change of the code (438 review)", () => {
    const scratch = "C:/Users/me/AppData/Local/Temp/claude/x/scratchpad/specify-input.md";
    // While measuring: a scratch note is no change of the code.
    const measuring = beatsOf([
      ...run("b1", "build.cmd", "BUILD SUCCEEDED"),
      call("n1", "Write", { file_path: scratch }),
    ]);
    expect(measuring.some((b) => b.kind === "edit")).toBe(false);
    for (const b of measuring)
      for (const language of NARRATIVE_LANGUAGES) {
        expect(tellBeat(b, language).text).not.toMatch(/changed the code|Upravil kód/);
        expect(tellBeat(b, language).caption ?? "").not.toMatch(/edit|úprav/);
      }
    // While implementing: the feature's records and a scratch note join the work, a source edit is told.
    const implementing = work(
      beatsOf([
        ...IMPLEMENTING,
        call("n1", "Edit", { file_path: "specs/438-x/fix-log.md" }),
        result("n1", "ok"),
        ...run("b1", "build.cmd", "BUILD SUCCEEDED"),
        call("n2", "Write", { file_path: scratch }),
        result("n2", "ok"),
      ]),
    );
    expect(implementing.map((b) => b.kind)).toEqual(["build"]);
    // A group that wrote a note and then a source file is a change of the code.
    const mixed = work(
      beatsOf([
        ...IMPLEMENTING,
        call("n1", "Write", { file_path: scratch }),
        result("n1", "ok"),
        call("e1", "Edit", { file_path: "D:/repo/src/a.cpp" }),
        result("e1", "ok"),
      ]),
    );
    expect(mixed.map((b) => b.kind)).toEqual(["edit"]);
    expect(tellBeat(mixed[0]!, "en").text).toBe("It changed the code.");
    // The change log and a README edited while the code is checked are no change of the code (438
    // review 2: a CHANGELOG edit in the review phase read "It changed the code").
    const documents = work(
      beatsOf([
        ...IMPLEMENTING,
        ...run("b1", "build.cmd", "BUILD SUCCEEDED"),
        call("d1", "Edit", { file_path: "D:/repo/CHANGELOG.md" }),
        result("d1", "ok"),
        call("d2", "Edit", { file_path: "D:/repo/tools/app/README.md" }),
        result("d2", "ok"),
      ]),
    );
    expect(documents.map((b) => b.kind)).toEqual(["build"]);
  });

  it("knows documentation from code by its file (438 review 2)", () => {
    for (const doc of [
      "CHANGELOG.md",
      "tools/x/README.md",
      "notes.txt",
      "architecture/01-x.html",
      "help\\en\\a.htm",
    ])
      expect(isDocumentPath(doc), doc).toBe(true);
    for (const code of ["src/a.cpp", "tools/x/package.json", "src/lang/lang.rc", "helpers/a.ts"])
      expect(isDocumentPath(code), code).toBe(false);
  });
});

describe("tellBeat", () => {
  /**
   * A check beat with marks.
   *
   * @param marks - The marks.
   * @returns The beat.
   */
  const checks = (marks: NarrativeBeat["marks"]): NarrativeBeat => ({
    key: "x",
    kind: "check",
    phase: "verify",
    tone: "ok",
    running: false,
    marks,
    count: marks.length,
    at: null,
    endedAt: null,
  });

  it("uses Czech plurals for 1, 2-4 and 5", () => {
    expect(tellBeat(checks(["ok"]), "cs").text).toBe("Kontrola prošla.");
    expect(tellBeat(checks(["ok", "ok", "ok"]), "cs").text).toBe("Všechny kontroly prošly (3).");
    expect(tellBeat(checks(["ok", "fail"]), "cs").text).toBe("2 kontroly: 1 selhala – běh to musí prověřit.");
    expect(tellBeat(checks(["ok", "ok", "ok", "fail", "fail"]), "cs").text).toBe(
      "5 kontrol: 2 selhaly – běh to musí prověřit.",
    );
    expect(tellBeat(checks(Array(5).fill("fail") as NarrativeBeat["marks"]), "cs").text).toBe(
      "5 kontrol: 5 selhalo – běh to musí prověřit.",
    );
    expect(tellBeat(checks(["ok", "ok", "ok", "ok", "fail"]), "cs").caption).toBe(
      "5 kontrol · úspěšné: 4 · selhané: 1",
    );
    expect(tellBeat(checks(["ok", "ok", "ok", "ok", "fail"]), "en").caption).toBe(
      "5 checks · 4 passed · 1 failed",
    );
    expect(tellBeat(checks(["ok"]), "en").text).toBe("The check passed.");
    expect(tellBeat(checks(["ok", "ok"]), "en").text).toBe("All 2 checks passed.");
  });

  it("tells a try of the program a later attempt fixed as fixed (438 review 2)", () => {
    const probe: NarrativeBeat = { ...checks(["fixed", "fixed"]), kind: "probe", tone: "warn" };
    const plain: NarrativeBeat = { ...checks(["ok"]), kind: "probe" };
    expect(tellBeat(probe, "en").text).toBe(
      "Trying the program found a problem; it is fixed and the program now works.",
    );
    expect(tellBeat(probe, "cs").text).toBe(
      "Zkouška programu našla problém; je opravený a program teď funguje.",
    );
    for (const language of NARRATIVE_LANGUAGES)
      expect(tellBeat(probe, language).text).not.toBe(tellBeat(plain, language).text);
  });

  it("counts the marks", () => {
    expect(beatCounts(checks(["ok", "fail", "fixed", "expected", "warn", "running"]))).toEqual({
      total: 6,
      ok: 1,
      fail: 1,
      fixed: 1,
      expected: 1,
      warn: 1,
      attention: 0,
      running: 1,
    });
  });

  it("names every language and every phase in each", () => {
    expect(Object.keys(NARRATIVE_LANGUAGE_NAMES)).toEqual([...NARRATIVE_LANGUAGES]);
    for (const language of NARRATIVE_LANGUAGES)
      expect(phaseName("implement", language).length).toBeGreaterThan(0);
  });
});

describe("LanguageStamps", () => {
  it("keeps the language a beat was first told in; new beats take the current one", () => {
    const stamps = new LanguageStamps();
    expect(stamps.languageOf("a", "en")).toBe("en");
    expect(stamps.languageOf("b", "en")).toBe("en");
    // The maintainer switches to Czech: the beats shown keep English, the next one is Czech.
    expect(stamps.languageOf("a", "cs")).toBe("en");
    expect(stamps.languageOf("b", "cs")).toBe("en");
    expect(stamps.languageOf("c", "cs")).toBe("cs");
    // And back: Czech stays Czech.
    expect(stamps.languageOf("c", "en")).toBe("cs");
    expect(stamps.languageOf("d", "en")).toBe("en");
    expect(stamps.size).toBe(4);
  });

  it("takes a stamp made elsewhere only for a beat without one (the first stamp wins)", () => {
    const stamps = new LanguageStamps();
    stamps.languageOf("a", "en");
    stamps.adopt("a", "cs");
    stamps.adopt("b", "cs");
    expect(stamps.languageOf("a", "en")).toBe("en");
    expect(stamps.languageOf("b", "en")).toBe("cs");
    expect(stamps.has("b")).toBe(true);
    expect(stamps.has("c")).toBe(false);
    expect(stamps.entries()).toEqual([
      ["a", "en"],
      ["b", "cs"],
    ]);
  });
});

describe("the narrative setting", () => {
  it("defaults to English and reads an unknown value as English, keeping the other settings", () => {
    expect(SettingsSchema.parse({}).narrativeLanguage).toBe("en");
    expect(SettingsSchema.parse({ narrativeLanguage: "cs" }).narrativeLanguage).toBe("cs");
    const odd = SettingsSchema.safeParse({ narrativeLanguage: "klingon", theme: "dark", aiBudgetUsd: 7 });
    expect(odd.success).toBe(true);
    expect(odd.data).toMatchObject({ narrativeLanguage: "en", theme: "dark", aiBudgetUsd: 7 });
  });
});

describe("the recorded run of the e2e replay", () => {
  /** The trace's events. */
  const events: TraceEvent[] = [];
  const bytes = readFileSync(
    fileURLToPath(new URL("../../../e2e/fixtures/live-run-trace.jsonl", import.meta.url)),
  );
  let start = 0;
  for (let i = 0; i < bytes.length; i++) {
    if (bytes[i] !== 0x0a) continue;
    events.push(
      ...normalizeTraceLine(bytes.subarray(start, i).toString("utf8").replace(/\r$/, ""), start, i + 1),
    );
    start = i + 1;
  }
  const story = new RunStory("item");
  for (const e of events) story.apply(e);
  const entries = story.view();
  const beats = narrate(entries);

  /** Words that would betray the trace: tool names, commands, paths, label words. */
  const TECHNICAL =
    /\b(Bash|PowerShell|Read|Grep|Glob|Edit|Write|Agent|Skill|TodoWrite|npm|npx|git|python|cmd|saltests|vitest|playwright|BL|speckit)\b|[A-Za-z]:[\\/]|\/[\w.-]+\/|\\|\.(?:ts|tsx|cpp|h|md|ps1|json|cmd)\b|`|\b(?:SPEC KIT|BUILD|TEST|PROBE|CHECK|COMMIT|GIT|BACKLOG|EDIT|READ|SEARCH|SHELL|PLAN|TRANSLATE|DECISION|MESSAGE|LIMIT|RESTART|STOP|ERROR|INFO)\b/;

  it("is much shorter than the story and tells every phase the run reached", () => {
    expect(beats.length).toBeGreaterThan(5);
    expect(beats.length).toBeLessThan(entries.length);
    const phases = entries.filter((e) => e.kind === "phase").map((e) => e.phase);
    // The run's first phase (no phase line of its own in the story) is told first.
    expect(beats[0]).toMatchObject({ kind: "phase", phase: "starting" });
    expect(beats.filter((b) => b.kind === "phase").map((b) => b.phase)).toEqual(["starting", ...phases]);
    for (const kind of ["build", "check", "review"] as const)
      expect(
        beats.some((b) => b.kind === kind),
        kind,
      ).toBe(true);
    // The failed build the replay resolves later is fixed, not open.
    expect(beats.some((b) => b.kind === "build" && b.marks.includes("fixed"))).toBe(true);
  });

  it("never shows a tool name, a path, a command or a label word, in either language", () => {
    for (const language of NARRATIVE_LANGUAGES)
      for (const beat of beats) {
        const told = tellBeat(beat, language);
        expect(told.text.length, `${beat.kind} in ${language}`).toBeGreaterThan(0);
        expect(`${told.text} ${told.caption}`, `${beat.kind} in ${language}`).not.toMatch(TECHNICAL);
      }
  });
});
