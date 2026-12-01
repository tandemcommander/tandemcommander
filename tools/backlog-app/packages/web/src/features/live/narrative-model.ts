// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file What the Narrative view shows (feature 436): the beats of a run told each in the language it
 * was first shown in. The maintainer's decision - a message already shown is never re-translated -
 * holds wherever the run is opened: the server keeps each run's stamps
 * (`/api/runs/<id>/narrative-stamps`, read and added to; the state folder; a stamp stored first wins), so another tab,
 * another browser or address of the app, a reload and a restart tell a bubble in the language it was
 * first shown in (reviews 1 and 2). The page keeps the stamps it knows for as long as it lives (never
 * dropped), tells nothing of a run before its stored stamps are loaded, and sends the stamps of new
 * bubbles (again after a failed send). Pure rules, no React, unit-tested in
 * `packages/web/test/narrative-stamps.test.ts`.
 */

import {
  LanguageStamps,
  tellBeat,
  type NarrativeBeat,
  type NarrativeLanguage,
  type NarrativeStamps,
  type ToldBeat,
} from "@backlog-app/shared";

/** The stamps of one run in this page. */
export class RunStamps {
  /** The stamps the page knows. */
  private readonly stamps = new LanguageStamps();
  /** The stored stamps were loaded (or could not be: the page goes on with its own). */
  private loaded = false;
  /** Stamps made here that the server has not taken yet. */
  private unsaved = false;

  /**
   * Takes the stamps the server keeps; a stamp the page made itself stays (what it showed).
   *
   * @param stored - The stored stamps.
   */
  adoptStored(stored: NarrativeStamps): void {
    for (const [key, language] of Object.entries(stored)) this.stamps.adopt(key, language);
    this.loaded = true;
  }

  /** The stored stamps could not be loaded: tell with what the page knows. */
  goOnWithout(): void {
    this.loaded = true;
  }

  /**
   * Whether bubbles can be told: the stored stamps are known.
   *
   * @returns True when ready.
   */
  get ready(): boolean {
    return this.loaded;
  }

  /**
   * The languages of beats; a beat not stamped yet takes the current language.
   *
   * @param keys - The beats' keys.
   * @param current - The language in effect now.
   * @returns The language of each beat, in order.
   */
  languagesOf(keys: readonly string[], current: NarrativeLanguage): NarrativeLanguage[] {
    return keys.map((k) => {
      if (!this.stamps.has(k)) this.unsaved = true;
      return this.stamps.languageOf(k, current);
    });
  }

  /**
   * The stamps to send, when some are new since the last send.
   *
   * @returns All stamps the page knows (the server keeps the first of each), or null.
   */
  takeUnsaved(): NarrativeStamps | null {
    if (!this.unsaved) return null;
    this.unsaved = false;
    return Object.fromEntries(this.stamps.entries());
  }

  /** A send failed: send again with the next new bubble. */
  markUnsaved(): void {
    this.unsaved = true;
  }
}

/** The stamps of the runs this page told, by run id (never dropped: a few strings per bubble). */
const stampsByRun = new Map<string, RunStamps>();

/**
 * The language stamps of a run in this page.
 *
 * @param runId - The run.
 * @returns Its stamps.
 */
export function stampsFor(runId: string): RunStamps {
  let stamps = stampsByRun.get(runId);
  if (!stamps) {
    stamps = new RunStamps();
    stampsByRun.set(runId, stamps);
  }
  return stamps;
}

/**
 * Forgets the stamps the page holds, as a reload does (tests); the server keeps its own.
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
 * @param stamps - The run's stamps (ready: the stored ones are loaded).
 * @param current - The language in effect now (known: no bubble is told before the settings load).
 * @returns The bubbles.
 */
export function tellNarrative(
  beats: readonly NarrativeBeat[],
  stamps: RunStamps,
  current: NarrativeLanguage,
): Bubble[] {
  const languages = stamps.languagesOf(
    beats.map((b) => b.key),
    current,
  );
  return beats.map((beat, i) => {
    const language = languages[i]!;
    return { beat, language, ...tellBeat(beat, language) };
  });
}
