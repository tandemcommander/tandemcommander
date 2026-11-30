// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Unit test of what the Narrative view shows (feature 436): a language switch tells only the
 * beats that come after it - the bubbles shown keep their language, also when their count grows -
 * the stamps are kept per run (a switch to another view and back keeps them), and another run is
 * told in the language chosen once.
 */

import { beforeEach, describe, expect, it } from "vitest";
import type { NarrativeBeat } from "@backlog-app/shared";
import { forgetStamps, stampsFor, tellNarrative } from "@/features/live/narrative-model.ts";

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

beforeEach(() => forgetStamps());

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

  it("tells another run in the language in effect", () => {
    tellNarrative([beat("a", "edit")], stampsFor("run-1"), "en");
    const other = tellNarrative([beat("a", "edit")], stampsFor("run-2"), "cs");
    expect(other[0]).toMatchObject({ language: "cs", text: "Upravil kód." });
  });
});
