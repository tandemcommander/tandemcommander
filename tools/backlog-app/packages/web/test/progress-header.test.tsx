// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Component test of the run dashboard's head and its one-line summary when a phase is over its
 * usual time (feature 439): a review lasting three times its share showed "≈ 11 min" remaining for
 * half an hour; now the head says "over by", the usual time after the phase and "usually ≈", and the
 * summary line names the excess. Within its time a phase keeps the "≈" estimate.
 */

import { cleanup, render, screen } from "@testing-library/react";
import { afterEach, describe, expect, it } from "vitest";
import type { Phase, Run, RunInsight } from "@backlog-app/shared";
import { ProgressHeader, progressOf, RunSummaryLine } from "@/features/live/progress-header.tsx";

afterEach(cleanup);

/** The review's expected length with a median of two hours. */
const REVIEW_SECONDS = 7200 * 0.12;
/** When the review began. */
const REVIEW_AT = Date.parse("2026-11-07T12:00:00Z");

/**
 * A live run in review (no item link, so no router is needed).
 *
 * @returns The run.
 */
function liveRun(): Run {
  return {
    id: "20261107-100000-claude-x",
    kind: "item",
    slug: null,
    title: null,
    started: "2026-11-07T10:00:00Z",
    ended: null,
    durationSeconds: null,
    phase: "review",
    phaseTimeline: [],
    attempts: [],
    outcome: "running",
    feature: "439",
    branch: "439-x",
    commits: [],
    tasks: { done: 9, total: 9 },
  } as unknown as Run;
}

/**
 * Renders the head and the summary line of the run at a time.
 *
 * @param inReviewSeconds - Seconds since the phase began.
 * @param phase - The phase (review unless given).
 * @returns The estimate shown.
 */
function show(inReviewSeconds: number, phase: Phase = "review") {
  const run = liveRun();
  const timeline = [
    { phase: "implement" as Phase, at: "2026-11-07T11:00:00Z" },
    { phase, at: new Date(REVIEW_AT).toISOString() },
  ];
  const nowMs = REVIEW_AT + inReviewSeconds * 1000;
  const insight = { estimate: { medianSeconds: 7200, count: 40 } } as unknown as RunInsight;
  const progress = progressOf(run, phase, timeline, insight, nowMs);
  render(
    <>
      <RunSummaryLine run={run} title={null} progress={progress} phase={phase} />
      <ProgressHeader
        run={run}
        title={null}
        progress={progress}
        phase={phase}
        timeline={timeline}
        nowMs={nowMs}
        live
      />
    </>,
  );
  return progress;
}

/**
 * The text of a cell of the head's figures.
 *
 * @param term - The cell's label.
 * @returns Its value.
 */
function cell(term: string): string {
  const dt = screen.getByText(term, { selector: "dt" });
  return dt.nextElementSibling?.textContent ?? "";
}

describe("the run head when a phase is over its usual time", () => {
  it("says over by how much instead of a stalled remaining time", () => {
    const progress = show(3 * REVIEW_SECONDS);
    expect(progress.overrun).not.toBeNull();
    const remaining = cell("Remaining");
    expect(remaining).toContain("over by 28 min 48 s");
    expect(remaining).toContain("usually 7 min 12 s after Review");
    expect(remaining).not.toContain("at least");
    expect(remaining).not.toContain("≈");
    expect(cell("Expected end")).toMatch(/^usually ≈ \d/);
    expect(cell("Expected end")).not.toMatch(/or later|not before/);
    expect(screen.getByRole("progressbar").getAttribute("aria-valuetext")).toContain(
      "Review over its usual time by 28 min 48 s",
    );
    expect(screen.getByLabelText("Run in short").textContent).toContain("Review over by 28 min 48 s");
    expect(screen.getByText(/^Estimate:/).textContent).toContain("estimate exceeded");
  });

  it("keeps the estimate while the phase is within its time", () => {
    const progress = show(0.5 * REVIEW_SECONDS);
    expect(progress.overrun).toBeNull();
    expect(cell("Remaining")).toMatch(/^≈ /);
    expect(cell("Expected end")).toMatch(/^≈ /);
    expect(screen.getByLabelText("Run in short").textContent).toMatch(/≈ .* left/);
    expect(screen.getByText(/^Estimate:/).textContent).not.toContain("exceeded");
  });

  it("names the end of the last step instead of a time when it is over", () => {
    const progress = show(3 * 7200 * 0.02, "merge");
    expect(progress.overrun?.afterSeconds).toBe(0);
    expect(cell("Remaining")).toBe("over by 4 min 48 s");
    expect(cell("Expected end")).toBe("when Merge ends");
  });
});
