// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Unit test of what the Narrative view shows (feature 438): a language switch tells only the
 * beats that come after it - the bubbles shown keep their language, also when their count grows -
 * the stamps are kept per run in the page (never dropped) and taken from the server (a reload,
 * another tab, browser or address of the app: the stamp stored first wins), new stamps are sent
 * (again after a failed send), and another run is told in the language chosen once.
 */

import { beforeEach, describe, expect, it } from "vitest";
import type { NarrativeBeat } from "@backlog-app/shared";
import {
  forgetStamps,
  RunStamps,
  SEND_RETRY_MS,
  stampsFor,
  tellNarrative,
} from "@/features/live/narrative-model.ts";

/**
 * A beat.
 *
 * @param key - Its key.
 * @param kind - Its kind.
 * @param marks - Its marks.
 * @returns The beat.
 */
function beat(key: string, kind: NarrativeBeat["kind"], marks: NarrativeBeat["marks"] = []): NarrativeBeat {
  return {
    key,
    kind,
    phase: "verify",
    tone: "ok",
    running: marks.includes("running"),
    marks,
    count: marks.length,
    at: null,
    endedAt: null,
  };
}

/**
 * The stamps of a run whose stored stamps are loaded.
 *
 * @param runId - The run.
 * @param stored - What the server keeps.
 * @returns The stamps.
 */
function loaded(runId: string, stored: Record<string, "en" | "cs"> = {}): RunStamps {
  const stamps = stampsFor(runId);
  stamps.adoptStored(stored);
  return stamps;
}

beforeEach(() => forgetStamps());

describe("tellNarrative", () => {
  it("keeps the bubbles shown before a switch in their language and tells new ones in the new one", () => {
    const before = [beat("p", "phase"), beat("c", "check", ["ok", "running"])];
    const english = tellNarrative(before, loaded("run-1"), "en");
    expect(english.map((b) => b.language)).toEqual(["en", "en"]);
    expect(english[1]!.text).toBe("Running 2 checks to verify the change… 1 passed so far.");

    // The maintainer switches to Czech; the checks finish and a build follows.
    const after = [beat("p", "phase"), beat("c", "check", ["ok", "ok"]), beat("b", "build", ["ok"])];
    const mixed = tellNarrative(after, stampsFor("run-1"), "cs");
    expect(mixed.map((b) => b.language)).toEqual(["en", "en", "cs"]);
    // The phase bubble is word for word what it was.
    expect(mixed[0]!.text).toBe(english[0]!.text);
    // The updated count is still told in English.
    expect(mixed[1]!.text).toBe("All 2 checks passed.");
    expect(mixed[2]!.text).toBe("Program se sestaví bez chyb.");
    expect(mixed[2]!.caption).toBe("1 sestavení · úspěšné: 1");
  });

  it("keeps a run's stamps however many other runs are told in between (review 1)", () => {
    tellNarrative([beat("a1", "edit")], loaded("run-A"), "en");
    for (const other of ["run-B", "run-C", "run-D", "run-E", "run-F"])
      tellNarrative([beat("x", "edit")], loaded(other), "cs");
    expect(stampsFor("run-A")).toBeInstanceOf(RunStamps);
    expect(tellNarrative([beat("a1", "edit")], stampsFor("run-A"), "cs")[0]!.language).toBe("en");
  });

  it("tells a bubble shown elsewhere in the language the server keeps for it (review 2)", () => {
    // A reload, another tab, browser or address: the page knows nothing, the server has the stamps.
    const told = tellNarrative(
      [beat("p", "phase"), beat("e", "edit", ["ok"]), beat("b", "build", ["ok"])],
      loaded("run-1", { p: "en", e: "en" }),
      "cs",
    );
    expect(told.map((b) => b.language)).toEqual(["en", "en", "cs"]);
  });

  it("keeps what the page showed when stored stamps arrive later", () => {
    const stamps = loaded("run-1");
    tellNarrative([beat("a", "edit")], stamps, "en");
    stamps.adoptStored({ a: "cs", b: "cs" });
    const told = tellNarrative([beat("a", "edit"), beat("b", "edit")], stamps, "en");
    expect(told.map((b) => b.language)).toEqual(["en", "cs"]);
  });

  it("tells only known bubbles until the stored stamps are read afresh (review 3)", () => {
    // Tab A showed the first bubble, then looked at another view; meanwhile tab B showed the next
    // ones in English, and A's language became Czech.
    const stamps = loaded("run-1");
    tellNarrative([beat("p", "phase")], stamps, "en");
    const beats = [beat("p", "phase"), beat("e", "edit", ["ok"]), beat("b", "build", ["ok"])];
    // Back on the view, before the fresh read settles: only what A knows, nothing stamped in Czech.
    const waiting = tellNarrative(beats, stamps, "cs", false);
    expect(waiting.map((b) => [b.beat.key, b.language])).toEqual([["p", "en"]]);
    expect(stamps.has("e")).toBe(false);
    // The fresh read brings B's stamps: B's bubbles keep English, only a bubble nobody showed is Czech.
    stamps.adoptStored({ p: "en", e: "en" });
    const told = tellNarrative(beats, stamps, "cs", true);
    expect(told.map((b) => b.language)).toEqual(["en", "en", "cs"]);
  });

  it("hands new stamps over once, and again after a failed send", () => {
    const stamps = loaded("run-1", { p: "en" });
    tellNarrative([beat("p", "phase")], stamps, "cs");
    // Nothing new: nothing to send.
    expect(stamps.takeUnsaved()).toBeNull();
    tellNarrative([beat("p", "phase"), beat("e", "edit")], stamps, "cs");
    expect(stamps.takeUnsaved()).toEqual({ p: "en", e: "cs" });
    expect(stamps.takeUnsaved()).toBeNull();
    // A failed send waits - a live run re-renders on nearly every event (438 review 3) - until its
    // time comes (a time, kept across re-renders and a hidden view, 438 review 4) or a new bubble is
    // stamped.
    stamps.markUnsaved(false, 1000);
    tellNarrative([beat("p", "phase"), beat("e", "edit")], stamps, "cs");
    expect(stamps.takeUnsaved(1000)).toBeNull();
    expect(stamps.retryIn(1000)).toBe(SEND_RETRY_MS);
    expect(stamps.retryIn(1000 + SEND_RETRY_MS - 1)).toBe(1);
    expect(stamps.takeUnsaved(1000 + SEND_RETRY_MS - 1)).toBeNull();
    expect(stamps.takeUnsaved(1000 + SEND_RETRY_MS)).toEqual({ p: "en", e: "cs" });
    expect(stamps.retryIn(1000 + SEND_RETRY_MS)).toBeNull();
    stamps.markUnsaved(false, 2000);
    expect(stamps.takeUnsaved(2000)).toBeNull();
    tellNarrative([beat("p", "phase"), beat("e", "edit"), beat("b", "build")], stamps, "cs");
    expect(stamps.takeUnsaved(2000)).toEqual({ p: "en", e: "cs", b: "cs" });
    // A refused send waits for a new bubble only: no time to wake for.
    stamps.markUnsaved(true, 3000);
    expect(stamps.retryIn(3000)).toBeNull();
    expect(stamps.takeUnsaved(1e15)).toBeNull();
    tellNarrative(
      [beat("p", "phase"), beat("e", "edit"), beat("b", "build"), beat("c", "check")],
      stamps,
      "cs",
    );
    expect(stamps.takeUnsaved(3000)).toEqual({ p: "en", e: "cs", b: "cs", c: "cs" });
  });

  it("wakes the views shown when a send failed, not the ones gone (438 review 5)", () => {
    const stamps = new RunStamps();
    const woken: string[] = [];
    const stopA = stamps.onWake(() => woken.push("a"));
    stamps.onWake(() => woken.push("b"));
    stopA(); // view a hidden
    stamps.markUnsaved(false, 0);
    expect(woken).toEqual(["b"]);
    stamps.markUnsaved(true, 0);
    expect(woken).toEqual(["b", "b"]);
  });

  it("tells another run in the language in effect", () => {
    tellNarrative([beat("a", "edit")], loaded("run-1"), "en");
    const other = tellNarrative([beat("a", "edit")], loaded("run-2"), "cs");
    expect(other[0]).toMatchObject({ language: "cs", text: "Upravil kód." });
  });
});
