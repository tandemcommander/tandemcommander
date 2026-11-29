// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file A line diff for proposal cards (feature 429): the longest common subsequence of two
 * texts' lines, shown as kept, removed and added lines. Section texts are short (at most 20,000
 * characters), so the quadratic table is small; above {@link MAX_CELLS} the diff falls back to
 * "all removed, all added".
 */

/** One line of a diff. */
export interface DiffLine {
  /** Kept, removed (only in the old text) or added (only in the new text). */
  kind: "same" | "removed" | "added";
  /** The line. */
  text: string;
}

/** The largest LCS table computed (old lines x new lines). */
const MAX_CELLS = 4_000_000;

/**
 * The line diff of two texts.
 *
 * @param before - The old text (empty for a missing section).
 * @param after - The new text.
 * @returns The lines in order.
 */
export function lineDiff(before: string, after: string): DiffLine[] {
  const a = before === "" ? [] : before.replace(/\r\n/g, "\n").split("\n");
  const b = after === "" ? [] : after.replace(/\r\n/g, "\n").split("\n");
  if (a.length * b.length > MAX_CELLS) {
    return [
      ...a.map((text): DiffLine => ({ kind: "removed", text })),
      ...b.map((text): DiffLine => ({ kind: "added", text })),
    ];
  }
  // lcs[i][j] = LCS length of a[i..] and b[j..]
  const lcs: Uint32Array[] = Array.from({ length: a.length + 1 }, () => new Uint32Array(b.length + 1));
  for (let i = a.length - 1; i >= 0; i--) {
    for (let j = b.length - 1; j >= 0; j--) {
      lcs[i]![j] = a[i] === b[j] ? lcs[i + 1]![j + 1]! + 1 : Math.max(lcs[i + 1]![j]!, lcs[i]![j + 1]!);
    }
  }
  const out: DiffLine[] = [];
  let i = 0;
  let j = 0;
  while (i < a.length && j < b.length) {
    if (a[i] === b[j]) {
      out.push({ kind: "same", text: a[i]! });
      i++;
      j++;
    } else if (lcs[i + 1]![j]! >= lcs[i]![j + 1]!) {
      out.push({ kind: "removed", text: a[i]! });
      i++;
    } else {
      out.push({ kind: "added", text: b[j]! });
      j++;
    }
  }
  while (i < a.length) out.push({ kind: "removed", text: a[i++]! });
  while (j < b.length) out.push({ kind: "added", text: b[j++]! });
  return out;
}

/**
 * The text a section has after an append, as the backlog tool joins it (a list entry right after
 * the last entry, else one blank line between).
 *
 * @param before - The section's text, or empty when missing.
 * @param added - The appended text.
 * @returns The resulting text.
 */
export function appendedText(before: string, added: string): string {
  const old = before.replace(/\r\n/g, "\n").replace(/\s+$/, "");
  const add = added.replace(/\r\n/g, "\n").replace(/^\s*\n|\s+$/g, "");
  if (!old) return add;
  const lastLine = old.split("\n").at(-1) ?? "";
  const listLine = /^\s*([-*+]|\d+[.)])\s/;
  const lastInList = listLine.test(lastLine) || lastLine.startsWith("  ");
  const firstIsEntry = listLine.test(add.split("\n")[0] ?? "");
  return lastInList && firstIsEntry ? `${old}\n${add}` : `${old}\n\n${add}`;
}
