// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file What the Narrative view shows (feature 436): the beats of a run told each in the language it
 * was first told in. The maintainer's decision - a message already shown is never re-translated -
 * holds beyond one page: each run's language stamps are kept in the page for as long as it lives
 * (never dropped, review 1) and in the browser's storage (`backlog-app.narrative.<run id>`), so a
 * reload, another view, another run in between, another tab or an app restart (the app keeps its
 * port, feature 344, so its storage) tells a bubble in the language it was first shown in. A beat
 * told for the first time takes the current language; a stamp another tab stored first wins. Pure
 * rules over the storage, no React, unit-tested in `packages/web/test/narrative-stamps.test.ts`.
 *
 * Limits: the storage keeps the stamps of the {@link MAX_STORED_RUNS} runs used last (a few KB
 * each); without storage (blocked, private mode) the stamps live only in the page.
 */

import {
  LanguageStamps,
  NARRATIVE_LANGUAGES,
  tellBeat,
  type NarrativeBeat,
  type NarrativeLanguage,
  type ToldBeat,
} from "@backlog-app/shared";

/** Prefix of a run's storage key. */
const PREFIX = "backlog-app.narrative.";

/** The storage key of the index: run id to the time its stamps were last used (ms). */
const INDEX = "backlog-app.narrative-index";

/** Most runs whose stamps the storage keeps (the ones used last). */
export const MAX_STORED_RUNS = 500;

/**
 * The browser's storage, or null when it cannot be used.
 *
 * @returns The storage.
 */
function storage(): Storage | null {
  try {
    return typeof window === "undefined" ? null : window.localStorage;
  } catch {
    return null;
  }
}

/**
 * Reads a JSON object from the storage.
 *
 * @param key - The key.
 * @returns The object, or an empty one.
 */
function readObject(key: string): Record<string, unknown> {
  try {
    const text = storage()?.getItem(key);
    const value: unknown = text ? JSON.parse(text) : null;
    return value && typeof value === "object" && !Array.isArray(value)
      ? (value as Record<string, unknown>)
      : {};
  } catch {
    return {};
  }
}

/**
 * The stamps a run has in the storage (unknown languages are skipped).
 *
 * @param runId - The run.
 * @returns Key and language pairs.
 */
function storedStamps(runId: string): [string, NarrativeLanguage][] {
  const known = NARRATIVE_LANGUAGES as readonly string[];
  return Object.entries(readObject(PREFIX + runId)).filter(
    (e): e is [string, NarrativeLanguage] => typeof e[1] === "string" && known.includes(e[1]),
  );
}

/**
 * Stores a run's stamps and marks the run used; drops the stamps of the runs used longest ago when
 * more than {@link MAX_STORED_RUNS} are stored.
 *
 * @param runId - The run.
 * @param stamps - Its stamps.
 */
function storeStamps(runId: string, stamps: LanguageStamps): void {
  const store = storage();
  if (!store) return;
  try {
    store.setItem(PREFIX + runId, JSON.stringify(Object.fromEntries(stamps.entries())));
    const index = readObject(INDEX);
    index[runId] = Date.now();
    const runs = Object.keys(index).sort((a, b) => Number(index[a]) - Number(index[b]));
    while (runs.length > MAX_STORED_RUNS) {
      const old = runs.shift()!;
      delete index[old];
      store.removeItem(PREFIX + old);
    }
    store.setItem(INDEX, JSON.stringify(index));
  } catch {
    // Storage full or blocked: the stamps live in the page.
  }
}

/** The stamps of one run: kept in the page and in the storage. */
export class RunStamps {
  /** The run. */
  private readonly runId: string;
  /** The stamps the page knows. */
  private readonly stamps = new LanguageStamps();

  /**
   * Loads the run's stored stamps.
   *
   * @param runId - The run.
   */
  constructor(runId: string) {
    this.runId = runId;
    for (const [key, language] of storedStamps(runId)) this.stamps.adopt(key, language);
  }

  /**
   * The languages of beats; beats not stamped yet take a stamp another tab stored meanwhile, else
   * the current language, and are stored.
   *
   * @param keys - The beats' keys.
   * @param current - The language in effect now.
   * @returns The language of each beat, in order.
   */
  languagesOf(keys: readonly string[], current: NarrativeLanguage): NarrativeLanguage[] {
    if (keys.some((k) => !this.stamps.has(k))) {
      for (const [key, language] of storedStamps(this.runId)) this.stamps.adopt(key, language);
      const fresh = keys.filter((k) => !this.stamps.has(k));
      for (const key of fresh) this.stamps.languageOf(key, current);
      if (fresh.length > 0) storeStamps(this.runId, this.stamps);
    }
    return keys.map((k) => this.stamps.languageOf(k, current));
  }
}

/** The stamps of the runs this page told, by run id (never dropped: a few strings per bubble). */
const stampsByRun = new Map<string, RunStamps>();

/**
 * The language stamps of a run, loaded on first use.
 *
 * @param runId - The run.
 * @returns Its stamps.
 */
export function stampsFor(runId: string): RunStamps {
  let stamps = stampsByRun.get(runId);
  if (!stamps) {
    stamps = new RunStamps(runId);
    stampsByRun.set(runId, stamps);
  }
  return stamps;
}

/**
 * Forgets the stamps the page holds, as a reload does (tests); the storage keeps its own.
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
