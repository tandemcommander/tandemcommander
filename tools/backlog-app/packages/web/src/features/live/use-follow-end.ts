// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file How a live list keeps to its end (feature 419), shared by the Story and the Narrative views
 * (feature 438; moved here from the Story view unchanged). While the run lives, the list keeps to
 * its end until the reader scrolls away from it, and sticks again when the reader reaches the end
 * (or presses "Latest"). Decided by the reader's own input (wheel, touch, keys, the scroll bar),
 * never by the list's "at bottom" state or by scrolls the list makes itself: a new line taller than
 * its estimate left that state false, and the list moves its own position while it measures lines -
 * either stopped the story following (feature 419, measured).
 */

import { useCallback, useRef, useState } from "react";

/** How close to its end (px) the list counts as being at the end. */
const FOLLOW_SLACK = 80;

/**
 * The reader's input that scrolls the list (a scroll without it is the list's own). A pointer press
 * counts only on the scroll area itself - its scroll bar - not on a line inside it: opening a line is
 * reading, and the list adjusting itself after it must not stick it to the end again.
 */
const READER_EVENTS = ["wheel", "touchmove", "keydown", "pointerdown"] as const;

/** How long after the reader's input a scroll counts as the reader's (ms). */
const READER_INPUT_MS = 1000;

/** How long after the reader's input the list does not catch up with its end itself (ms). */
const READER_QUIET_MS = 400;

/** What a list needs to follow its end. */
export interface FollowEnd {
  /** The list keeps to its end (state, for rendering). */
  stuck: boolean;
  /** Sticks to the end or leaves it. */
  stick: (value: boolean) => void;
  /** The current value of `stuck` (for handlers). */
  stuckRef: { readonly current: boolean };
  /** The list's `scrollerRef`. */
  scrollerRef: (el: HTMLElement | Window | null) => void;
  /** The list's `totalListHeightChanged`: a stuck list goes to its measured end. */
  onHeightChanged: () => void;
}

/**
 * The following state of a live list.
 *
 * @param follow - The run is live (the list follows its end).
 * @returns The state and the list's callbacks.
 */
export function useFollowEnd(follow: boolean): FollowEnd {
  const [stuck, setStuck] = useState(true);
  const stuckRef = useRef(true);
  const scroller = useRef<HTMLElement | null>(null);
  const inputAt = useRef(0);
  const lastTop = useRef(0);
  const stick = useCallback((value: boolean) => {
    stuckRef.current = value;
    setStuck(value);
  }, []);
  const onInput = useCallback((event: Event) => {
    if (event.type === "pointerdown" && event.target !== scroller.current) return;
    inputAt.current = Date.now();
  }, []);
  const onScroll = useCallback(() => {
    const el = scroller.current;
    if (!el) return;
    const byReader = Date.now() - inputAt.current < READER_INPUT_MS;
    // The reader moving up leaves the end, even by one notch within the slack.
    if (byReader && el.scrollTop < lastTop.current - 1) {
      if (stuckRef.current) stick(false);
    } else if (el.scrollHeight - el.scrollTop - el.clientHeight < FOLLOW_SLACK) {
      // Back at the end by the reader's own move down to it; a line that grew (opened) or the list
      // adjusting itself is not that.
      if (!stuckRef.current && byReader && el.scrollTop > lastTop.current + 1) stick(true);
    } else if (stuckRef.current && byReader) stick(false);
    lastTop.current = el.scrollTop;
  }, [stick]);
  const scrollerRef = useCallback(
    (el: HTMLElement | Window | null) => {
      const old = scroller.current;
      if (old) {
        old.removeEventListener("scroll", onScroll);
        for (const name of READER_EVENTS) old.removeEventListener(name, onInput);
      }
      scroller.current = el instanceof HTMLElement ? el : null;
      lastTop.current = 0;
      if (scroller.current) {
        scroller.current.addEventListener("scroll", onScroll, { passive: true });
        for (const name of READER_EVENTS) scroller.current.addEventListener(name, onInput, { passive: true });
        // A new list (a changed filter) starts at its end while the run lives.
        stick(true);
      }
    },
    [onInput, onScroll, stick],
  );
  // A line is often taller than estimated: once measured, a stuck list goes to its very end again
  // (the measured height, not an estimate of an index).
  const onHeightChanged = useCallback(() => {
    const el = scroller.current;
    // Not right after the reader's input: the reader's own scroll is not overtaken.
    if (follow && stuckRef.current && el && Date.now() - inputAt.current > READER_QUIET_MS)
      el.scrollTop = el.scrollHeight;
  }, [follow]);
  return { stuck, stick, stuckRef, scrollerRef, onHeightChanged };
}
