// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file How far a run is and when it will end (feature 415, research R5): fixed shares of the
 * implementation flow's phases, the task progress inside *implement*, the time spent in other
 * phases against their expected share, and the median duration of earlier closed runs blended with
 * the projection of the run's own pace. An estimate, always shown with its basis.
 *
 * A phase measured by time that outlasts its expected length (feature 439) is not projected any
 * further: the run's own pace froze at the phase's cap and kept saying "8 min remaining" through four
 * review rounds. The estimate then says the phase is over its usual time by how much (growing with
 * the time) and gives as remaining only the usual time of the phases after it - what usually
 * follows, never a projection of the run's own pace (a run faster than the median ends sooner).
 */

import type { Phase } from "../schemas/runs.ts";
import { PHASE_ORDER } from "./run-state.ts";

/** The expected share of each phase of an implementation run (sums to 1). */
export const PHASE_WEIGHTS: Readonly<Partial<Record<Phase, number>>> = {
  selection: 0.02,
  measure: 0.08,
  specify: 0.05,
  clarify: 0.03,
  plan: 0.07,
  tasks: 0.03,
  analyze: 0.04,
  implement: 0.38,
  verify: 0.12,
  review: 0.12,
  close: 0.04,
  merge: 0.02,
};

/** Expected duration when fewer than three earlier runs are known: three hours. */
export const DEFAULT_EXPECTED_SECONDS = 3 * 3600;

/** What the estimate rests on. */
export interface ProgressInput {
  /** The current phase. */
  phase: Phase;
  /** `item` or `triage`. */
  kind: "item" | "triage";
  /** When the current phase began (epoch ms), or null. */
  phaseStartedMs: number | null;
  /** Task progress of `tasks.md`, or null. */
  tasks: { done: number; total: number } | null;
  /** Seconds since the run started. */
  elapsedSeconds: number;
  /** Median duration of earlier closed runs and how many (null median: too few). */
  history: { medianSeconds: number | null; count: number };
  /** Now (epoch ms). */
  nowMs: number;
}

/** A phase measured by time that has outlasted its expected length (feature 439). */
export interface PhaseOverrun {
  /** The phase. */
  phase: Phase;
  /** Seconds the phase has run beyond its expected length (always positive). */
  overSeconds: number;
  /** The usual seconds of the phases after it (0 after the last one). */
  afterSeconds: number;
}

/** The estimate. */
export interface ProgressEstimate {
  /** Fraction done, 0 - 1. */
  fraction: number;
  /** Fraction of the current phase done, 0 - 1. */
  phaseFraction: number;
  /** Seconds since the start. */
  elapsedSeconds: number;
  /** Expected total seconds. */
  expectedTotalSeconds: number;
  /** Expected remaining seconds (0 when done). */
  remainingSeconds: number;
  /** Expected end (epoch ms). */
  expectedEndMs: number;
  /** True when the run finished (done) or stopped. */
  finished: boolean;
  /** What the estimate rests on, in words. */
  basis: string;
  /**
   * The current phase is over its usual time, or null. When set, `remainingSeconds` is its
   * `afterSeconds` and `expectedEndMs` is now plus it - the end only if the phase ended this
   * instant, so displays never show it as a clock time (439 review 4: it recedes with the clock).
   * `afterSeconds` is what usually follows the phase, not a bound (review 2: a run faster than the
   * median ends sooner).
   */
  overrun: PhaseOverrun | null;
}

/**
 * Whole minutes of a duration, rounded down, as the dashboard's `28 min 48 s` reads (439 reviews
 * 1 and 4: never more than the seconds shown beside it).
 *
 * @param seconds - The duration.
 * @returns `N min`, `H h MM min` from an hour (as the dashboard), or `less than 1 min`.
 */
function minutes(seconds: number): string {
  // Whole seconds first, as the dashboard rounds them (439 review 6: 59.6 s shows "1 min 00 s").
  const s = Math.round(seconds);
  if (s < 60) return "less than 1 min";
  const m = Math.floor(s / 60);
  return m < 60 ? `${m} min` : `${Math.floor(m / 60)} h ${String(m % 60).padStart(2, "0")} min`;
}

/**
 * Sum of the weights of the phases before the given one.
 *
 * @param phase - A phase.
 * @returns The share already behind.
 */
function shareBefore(phase: Phase): number {
  const index = PHASE_ORDER.indexOf(phase);
  let sum = 0;
  for (const p of PHASE_ORDER.slice(0, Math.max(0, index))) sum += PHASE_WEIGHTS[p] ?? 0;
  return sum;
}

/**
 * Sum of the weights of the phases after the given one.
 *
 * @param phase - A phase of the flow.
 * @returns The share still ahead after it.
 */
function shareAfter(phase: Phase): number {
  const index = PHASE_ORDER.indexOf(phase);
  let sum = 0;
  for (const p of PHASE_ORDER.slice(index + 1)) sum += PHASE_WEIGHTS[p] ?? 0;
  return sum;
}

/**
 * Estimates the progress of a run.
 *
 * @param input - Phase, tasks, times and history.
 * @returns The estimate.
 */
export function estimateProgress(input: ProgressInput): ProgressEstimate {
  const elapsed = Math.max(0, input.elapsedSeconds);
  const median = input.history.medianSeconds;
  const expectedBase = median && input.history.count >= 3 ? median : DEFAULT_EXPECTED_SECONDS;
  const basisHistory =
    median && input.history.count >= 3
      ? `median of ${input.history.count} closed runs`
      : "default of 3 h (fewer than 3 closed runs known)";
  if (input.phase === "done" || input.phase === "stopped") {
    return {
      fraction: input.phase === "done" ? 1 : shareBefore("close"),
      phaseFraction: 1,
      elapsedSeconds: elapsed,
      expectedTotalSeconds: elapsed,
      remainingSeconds: 0,
      expectedEndMs: input.nowMs,
      finished: true,
      basis: input.phase === "done" ? "finished" : "stopped",
      overrun: null,
    };
  }
  if (input.kind === "triage") {
    // A triage has no phases to weigh: time against a fixed 15 minutes.
    const total = Math.max(900, elapsed * 1.05);
    const fraction = Math.min(0.95, elapsed / total);
    return {
      fraction,
      phaseFraction: fraction,
      elapsedSeconds: elapsed,
      expectedTotalSeconds: total,
      remainingSeconds: Math.max(0, total - elapsed),
      expectedEndMs: input.nowMs + Math.max(0, total - elapsed) * 1000,
      finished: false,
      basis: "a triage takes about 15 min",
      overrun: null,
    };
  }
  const weight = PHASE_WEIGHTS[input.phase] ?? 0;
  const before = shareBefore(input.phase);
  let phaseFraction = 0;
  let basis = basisHistory;
  let overrun: PhaseOverrun | null = null;
  // The usual time left of a phase measured by time: the rest of its usual length and the usual
  // time of the phases after it (439 review 1: an own-pace figure below it jumped up at the overrun).
  let usualLeft: number | null = null;
  if (input.phase === "implement" && input.tasks && input.tasks.total > 0) {
    phaseFraction = Math.min(1, input.tasks.done / input.tasks.total);
    basis = `${basisHistory}; tasks ${input.tasks.done}/${input.tasks.total}`;
  } else if (weight > 0 && input.phaseStartedMs !== null) {
    const inPhase = Math.max(0, (input.nowMs - input.phaseStartedMs) / 1000);
    const phaseExpected = Math.max(60, expectedBase * weight);
    // The share moves on until the phase's expected length and reaches its cap exactly there, so
    // the figure never stands still before the phase counts as over its time (feature 439).
    phaseFraction = 0.9 * Math.min(1, inPhase / phaseExpected);
    const afterSeconds = expectedBase * shareAfter(input.phase);
    if (inPhase > phaseExpected) {
      overrun = { phase: input.phase, overSeconds: inPhase - phaseExpected, afterSeconds };
    } else {
      usualLeft = phaseExpected - inPhase + afterSeconds;
    }
  }
  const fraction = Math.min(0.99, before + weight * phaseFraction);
  if (overrun) {
    const after = overrun.afterSeconds > 0 ? `; usually ${minutes(overrun.afterSeconds)} after it` : "";
    return {
      fraction,
      phaseFraction,
      elapsedSeconds: elapsed,
      expectedTotalSeconds: elapsed + overrun.afterSeconds,
      remainingSeconds: overrun.afterSeconds,
      expectedEndMs: input.nowMs + overrun.afterSeconds * 1000,
      finished: false,
      basis: `${input.phase} over its usual time by ${minutes(overrun.overSeconds)} - estimate exceeded${after} (${basisHistory})`,
      overrun,
    };
  }
  // The run's own pace counts more the further it is.
  let expectedTotal = expectedBase;
  if (fraction >= 0.05 && elapsed > 0) {
    const projected = elapsed / fraction;
    const w = Math.min(1, fraction * 1.5);
    expectedTotal = (1 - w) * expectedBase + w * projected;
    basis = `${basis}; own pace`;
  }
  expectedTotal = Math.max(expectedTotal, elapsed * 1.02 + 60);
  if (usualLeft !== null && elapsed + usualLeft > expectedTotal) {
    expectedTotal = elapsed + usualLeft;
    basis = `${basis}; not below the usual time of the steps left`;
  }
  const remaining = Math.max(0, expectedTotal - elapsed);
  return {
    fraction,
    phaseFraction,
    elapsedSeconds: elapsed,
    expectedTotalSeconds: expectedTotal,
    remainingSeconds: remaining,
    expectedEndMs: input.nowMs + remaining * 1000,
    finished: false,
    basis,
    overrun: null,
  };
}
