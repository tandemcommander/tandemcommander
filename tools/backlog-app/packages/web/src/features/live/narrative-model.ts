// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file What the Narrative view shows (feature 438): the beats of a run told each in the language it
 * was first shown in. The maintainer's decision - a message already shown keeps its language where
 * the view can tell (re-telling across tabs or in a narrow race is accepted, 2026-12-01): the server
 * keeps each run's stamps (`/api/runs/<id>/narrative-stamps`, read and added to; the state folder; a
 * stamp stored first wins), so a reload, the Runs page, a restart and usually another tab, browser
 * or address of the app tell a bubble in the language it was first shown in (436 reviews 1 and 2). The page keeps the stamps it knows for as long as it lives (never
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

/** How long a failed send of stamps waits before it is sent again (436 review 3). */
export const SEND_RETRY_MS = 5000;

/** The stamps of one run in this page. */
export class RunStamps {
  /** The stamps the page knows. */
  private readonly stamps = new LanguageStamps();
  /** Stamps made here that the server has not taken yet. */
  private unsaved = false;
  /**
   * After a failed send: the time (ms since the epoch) before which it is not sent again unless a new
   * beat is stamped - `Infinity` after a refusal, 0 when nothing is held. A time, not a flag, so a
   * re-render, a hidden view or a send cut off by a re-render never loses the retry (438 reviews 3
   * and 4).
   */
  private holdUntil = 0;

  /**
   * Takes the stamps the server keeps; a stamp the page made itself stays (what it showed).
   *
   * @param stored - The stored stamps.
   */
  adoptStored(stored: NarrativeStamps): void {
    for (const [key, language] of Object.entries(stored)) this.stamps.adopt(key, language);
  }

  /**
   * Whether the page knows the language of a beat.
   *
   * @param key - The beat's key.
   * @returns True when stamped.
   */
  has(key: string): boolean {
    return this.stamps.has(key);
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
      if (!this.stamps.has(k)) {
        this.unsaved = true;
        this.holdUntil = 0;
      }
      return this.stamps.languageOf(k, current);
    });
  }

  /**
   * The stamps to send, when some are new since the last send and no failed send holds them.
   *
   * @param now - The time now (ms since the epoch).
   * @returns All stamps the page knows (the server keeps the first of each), or null.
   */
  takeUnsaved(now: number = Date.now()): NarrativeStamps | null {
    if (!this.unsaved || now < this.holdUntil) return null;
    this.unsaved = false;
    this.holdUntil = 0;
    return Object.fromEntries(this.stamps.entries());
  }

  /**
   * A send failed: the stamps are sent again with the next new bubble, or once the delay passed -
   * not whenever the view renders (a live run re-renders on nearly every trace event; 438 review
   * 3). A refused send waits for a new bubble only.
   *
   * @param refused - The server refused the send (a 4xx answer).
   * @param now - The time now (ms since the epoch).
   */
  markUnsaved(refused = false, now: number = Date.now()): void {
    this.unsaved = true;
    this.holdUntil = refused ? Number.POSITIVE_INFINITY : now + SEND_RETRY_MS;
  }

  /**
   * How long until held stamps may be sent again, for the view's timer.
   *
   * @param now - The time now (ms since the epoch).
   * @returns The delay in ms, or null when nothing waits for a time (nothing held, or a refusal).
   */
  retryIn(now: number = Date.now()): number | null {
    if (!this.unsaved || this.holdUntil === 0 || this.holdUntil === Number.POSITIVE_INFINITY) return null;
    return Math.max(0, this.holdUntil - now);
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
 * stamped with the current language - but only once the stored stamps were read afresh for this
 * showing of the view (another tab or browser may have shown it since, review 3); until then only
 * the beats the page already knows are told.
 *
 * @param beats - The beats, oldest first.
 * @param stamps - The run's stamps.
 * @param current - The language in effect now (known: no bubble is told before the settings load).
 * @param settled - The stored stamps were read since the view was shown.
 * @returns The bubbles.
 */
export function tellNarrative(
  beats: readonly NarrativeBeat[],
  stamps: RunStamps,
  current: NarrativeLanguage,
  settled = true,
): Bubble[] {
  const told = settled ? beats : beats.filter((b) => stamps.has(b.key));
  const languages = stamps.languagesOf(
    told.map((b) => b.key),
    current,
  );
  return told.map((beat, i) => {
    const language = languages[i]!;
    return { beat, language, ...tellBeat(beat, language) };
  });
}
