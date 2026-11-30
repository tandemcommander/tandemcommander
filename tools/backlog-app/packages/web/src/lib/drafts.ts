// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Local drafts (FR-031; analysis A4 §4.10): unsaved text of any editor is kept in the
 * browser's storage per item and field, so a reload, a closed dialog or an item that changed
 * underneath never loses typed text. A draft is never sent to the server until it is saved, and it
 * is dropped once the change was written.
 */

import { useCallback, useEffect, useState } from "react";

/** Prefix of the storage keys. */
const PREFIX = "backlog-app.draft.";

/** The window event that tells a mounted editor its draft was restored from outside (feature 435). */
const RESTORED = "backlog-app-draft-restored";

/**
 * Reads a draft; storage can be unavailable.
 *
 * @param key - The draft's key.
 * @returns The text, or null.
 */
function readDraft(key: string): string | null {
  try {
    return window.localStorage.getItem(PREFIX + key);
  } catch {
    return null;
  }
}

/**
 * Stores or removes a draft.
 *
 * @param key - The draft's key.
 * @param value - The text; empty or equal to the initial value removes the draft.
 */
function writeDraft(key: string, value: string | null): void {
  try {
    if (value === null) window.localStorage.removeItem(PREFIX + key);
    else window.localStorage.setItem(PREFIX + key, value);
  } catch {
    // Without storage the text lives only in the page.
  }
}

/**
 * A text state backed by a draft.
 *
 * @param key - The draft's key (item and field).
 * @param initial - The value when there is no draft.
 * @returns The value, its setter, and a function that drops the draft (after a save).
 */
export function useDraft(key: string, initial: string): [string, (value: string) => void, () => void] {
  const [value, setValue] = useState(() => readDraft(key) ?? initial);
  // Another key (the section editor's section select, another item) is another draft: load it in
  // the same render. Without this the previous field's text stayed in the editor and was saved
  // into the newly chosen field (review).
  const [keyOf, setKeyOf] = useState(key);
  if (keyOf !== key) {
    setKeyOf(key);
    setValue(readDraft(key) ?? initial);
  }
  useEffect(() => {
    writeDraft(key, value === initial || value === "" ? null : value);
  }, [key, value, initial]);
  // A draft restored from outside (`restoreDraft`) is shown at once, not only at the next mount.
  useEffect(() => {
    /**
     * Takes the stored draft when it was restored for this key.
     *
     * @param event - The restore event; its detail is the key.
     */
    const listener = (event: Event): void => {
      if ((event as CustomEvent<string>).detail === key) setValue(readDraft(key) ?? initial);
    };
    window.addEventListener(RESTORED, listener);
    return () => window.removeEventListener(RESTORED, listener);
  }, [key, initial]);
  const drop = useCallback(() => writeDraft(key, null), [key]);
  return [value, setValue, drop];
}

/**
 * Puts a text back into a draft, before what the draft holds (nothing is dropped), and tells a
 * mounted editor of the key. Works when the editor that lost the text is gone: the item
 * conversation gives a message whose sending failed back to its composer this way, also after the
 * maintainer left the page or came back to it meanwhile (feature 435, reviews 3 and 4).
 *
 * @param key - The draft's key.
 * @param value - The text.
 */
export function restoreDraft(key: string, value: string): void {
  if (value.trim() === "") return;
  const stored = readDraft(key);
  writeDraft(key, stored && stored.trim() !== "" ? `${value}\n\n${stored}` : value);
  window.dispatchEvent(new CustomEvent(RESTORED, { detail: key }));
}

/**
 * Whether a draft exists (to show "restored your unsaved draft").
 *
 * @param key - The draft's key.
 * @returns True when one is stored.
 */
export function hasDraft(key: string): boolean {
  return readDraft(key) !== null;
}
