// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file What the Narrative view shows (feature 436): the beats of a run told each in the language it
 * was first told in. The page keeps one set of language stamps per run (at most a few runs, like the
 * folds of `use-run-insight.ts`), so a switch to another view and back keeps every bubble's language;
 * a switch of the language affects only beats told after it (the maintainer's decision). Pure rules,
 * no React, unit-tested in `packages/web/test/narrative-stamps.test.ts`.
 */

import {
  LanguageStamps,
  tellBeat,
  type NarrativeBeat,
  type NarrativeLanguage,
  type ToldBeat,
} from "@backlog-app/shared";

/** Language stamps by run id. */
const stampsByRun = new Map<string, LanguageStamps>();

/** Most runs whose stamps are kept. */
const MAX_RUNS = 4;

/**
 * The language stamps of a run, made on first use.
 *
 * @param runId - The run.
 * @returns Its stamps.
 */
export function stampsFor(runId: string): LanguageStamps {
  let stamps = stampsByRun.get(runId);
  if (!stamps) {
    stamps = new LanguageStamps();
    stampsByRun.set(runId, stamps);
    while (stampsByRun.size > MAX_RUNS) stampsByRun.delete(stampsByRun.keys().next().value!);
  }
  return stamps;
}

/**
 * Forgets every run's stamps (tests).
 */
export function forgetStamps(): void {
  stampsByRun.clear();
}

/** One bubble. */
export interface Bubble extends ToldBeat {
  /** The beat. */
  beat: NarrativeBeat;
  /** The language it is told in. */
  language: NarrativeLanguage;
}

/**
 * The bubbles of a run: each beat told in its stamped language; a beat told for the first time is
 * stamped with the current language.
 *
 * @param beats - The beats, oldest first.
 * @param stamps - The run's stamps.
 * @param current - The language in effect now (known: no bubble is told before the settings load).
 * @returns The bubbles.
 */
export function tellNarrative(
  beats: readonly NarrativeBeat[],
  stamps: LanguageStamps,
  current: NarrativeLanguage,
): Bubble[] {
  return beats.map((beat) => {
    const language = stamps.languageOf(beat.key, current);
    return { beat, language, ...tellBeat(beat, language) };
  });
}
