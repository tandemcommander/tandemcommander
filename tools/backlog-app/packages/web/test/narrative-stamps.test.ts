// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Unit test of what the Narrative view shows (feature 436): a language switch tells only the
 * beats that come after it - the bubbles shown keep their language, also when their count grows -
 * the stamps are kept per run in the page and in the browser's storage (a reload, other runs in
 * between, another tab), and another run is told in the language chosen once.
 */

import { afterEach, beforeEach, describe, expect, it, vi } from "vitest";
import type { NarrativeBeat } from "@backlog-app/shared";
import { forgetStamps, MAX_STORED_RUNS, stampsFor, tellNarrative } from "@/features/live/narrative-model.ts";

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

beforeEach(() => {
  forgetStamps();
  window.localStorage.clear();
});

afterEach(() => vi.restoreAllMocks());

describe("tellNarrative", () => {
  it("keeps the bubbles shown before a switch in their language and tells new ones in the new one", () => {
    const before = [beat("p", "phase"), beat("c", "check", ["ok", "running"])];
    const english = tellNarrative(before, stampsFor("run-1"), "en");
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

  it("keeps the stamps of a run across views (the same stamps come back)", () => {
    const stamps = stampsFor("run-1");
    tellNarrative([beat("a", "edit")], stamps, "en");
    expect(stampsFor("run-1")).toBe(stamps);
    expect(tellNarrative([beat("a", "edit")], stampsFor("run-1"), "cs")[0]!.language).toBe("en");
  });

  it("never re-translates a bubble after a reload (the stamps are stored)", () => {
    tellNarrative([beat("p", "phase"), beat("e", "edit", ["ok"])], stampsFor("run-1"), "en");
    forgetStamps();
    const again = tellNarrative(
      [beat("p", "phase"), beat("e", "edit", ["ok", "ok"]), beat("b", "build", ["ok"])],
      stampsFor("run-1"),
      "cs",
    );
    expect(again.map((b) => b.language)).toEqual(["en", "en", "cs"]);
  });

  it("keeps a run's stamps however many other runs are told in between (review 1, MUST 1)", () => {
    tellNarrative([beat("a1", "edit")], stampsFor("run-A"), "en");
    for (const other of ["run-B", "run-C", "run-D", "run-E", "run-F"])
      tellNarrative([beat("x", "edit")], stampsFor(other), "cs");
    expect(tellNarrative([beat("a1", "edit")], stampsFor("run-A"), "cs")[0]!.language).toBe("en");
    // Also when the page forgot them (a reload).
    forgetStamps();
    expect(tellNarrative([beat("a1", "edit")], stampsFor("run-A"), "cs")[0]!.language).toBe("en");
  });

  it("takes the stamp another tab stored first", () => {
    tellNarrative([beat("a", "edit")], stampsFor("run-1"), "en");
    // Another tab told the next beat in Czech and stored it.
    const stored = JSON.parse(window.localStorage.getItem("backlog-app.narrative.run-1")!) as Record<
      string,
      string
    >;
    window.localStorage.setItem("backlog-app.narrative.run-1", JSON.stringify({ ...stored, b: "cs" }));
    const told = tellNarrative([beat("a", "edit"), beat("b", "build", ["ok"])], stampsFor("run-1"), "en");
    expect(told.map((b) => b.language)).toEqual(["en", "cs"]);
  });

  it("ignores a damaged or unknown stored stamp", () => {
    window.localStorage.setItem("backlog-app.narrative.run-1", JSON.stringify({ a: "klingon", b: 3 }));
    window.localStorage.setItem("backlog-app.narrative.run-2", "{not json");
    expect(tellNarrative([beat("a", "edit")], stampsFor("run-1"), "cs")[0]!.language).toBe("cs");
    expect(tellNarrative([beat("a", "edit")], stampsFor("run-2"), "cs")[0]!.language).toBe("cs");
  });

  it("keeps the stamps in the page when the storage cannot be used", () => {
    vi.spyOn(Storage.prototype, "getItem").mockImplementation(() => {
      throw new Error("blocked");
    });
    vi.spyOn(Storage.prototype, "setItem").mockImplementation(() => {
      throw new Error("blocked");
    });
    tellNarrative([beat("a", "edit")], stampsFor("run-1"), "en");
    expect(tellNarrative([beat("a", "edit")], stampsFor("run-1"), "cs")[0]!.language).toBe("en");
  });

  it("stores the stamps of the runs used last, at most MAX_STORED_RUNS", () => {
    let now = 1_000;
    vi.spyOn(Date, "now").mockImplementation(() => now++);
    for (let i = 0; i <= MAX_STORED_RUNS; i++)
      tellNarrative([beat("a", "edit")], stampsFor(`run-${i}`), "en");
    expect(window.localStorage.getItem("backlog-app.narrative.run-0")).toBeNull();
    expect(window.localStorage.getItem("backlog-app.narrative.run-1")).not.toBeNull();
    expect(window.localStorage.getItem(`backlog-app.narrative.run-${MAX_STORED_RUNS}`)).not.toBeNull();
  });

  it("tells another run in the language in effect", () => {
    tellNarrative([beat("a", "edit")], stampsFor("run-1"), "en");
    const other = tellNarrative([beat("a", "edit")], stampsFor("run-2"), "cs");
    expect(other[0]).toMatchObject({ language: "cs", text: "Upravil kód." });
  });
});
