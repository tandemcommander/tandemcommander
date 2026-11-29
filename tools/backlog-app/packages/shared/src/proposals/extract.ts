// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Extraction of proposal blocks from a reply of the planning conversation (feature 429,
 * `contracts/proposals.md`, *Extraction*). Pure: the server calls it at the end of a turn, the page
 * uses {@link splitReply} to render the reply with a card at each block's place.
 */

import { ProposalPayloadSchema, type ProposalPayload } from "./schemas.ts";

/** The info string of a proposal block. */
export const PROPOSAL_FENCE = "tc-proposal";

/** One block found in a reply. */
export interface ProposalBlock {
  /** 1-based index among the reply's proposal blocks. */
  index: number;
  /** The text between the fences. */
  raw: string;
  /** The validated payload, or null. */
  payload: ProposalPayload | null;
  /** Why the block is invalid, or null. */
  error: string | null;
}

/** A part of a reply: Markdown text or a proposal block. */
export type ReplyPart = { kind: "text"; text: string } | { kind: "proposal"; index: number; raw: string };

/**
 * Splits a reply into text and closed proposal blocks. A fence opens with a line of three or more
 * backticks (or tildes) followed by `tc-proposal` and closes with a line of the same character, at
 * least as long, and nothing else; an unclosed block stays text (a reply cut by a stop or the
 * budget never yields a half proposal). Other fenced blocks are kept as text, so a `tc-proposal`
 * written inside a code example is not taken.
 *
 * @param reply - The reply text.
 * @returns The parts in order.
 */
export function splitReply(reply: string): ReplyPart[] {
  const lines = reply.replace(/\r\n/g, "\n").split("\n");
  const parts: ReplyPart[] = [];
  let text: string[] = [];
  let index = 0;
  let i = 0;
  /** Flushes the collected text lines into a text part. */
  const flush = (): void => {
    if (text.length > 0) parts.push({ kind: "text", text: text.join("\n") });
    text = [];
  };
  while (i < lines.length) {
    const line = lines[i]!;
    const open = /^ {0,3}(`{3,}|~{3,})\s*([^\s`]*)\s*$/.exec(line);
    if (!open) {
      text.push(line);
      i++;
      continue;
    }
    const fence = open[1]!;
    const info = open[2] ?? "";
    const close = new RegExp(`^ {0,3}${fence[0] === "`" ? "`" : "~"}{${fence.length},}\\s*$`);
    let j = i + 1;
    while (j < lines.length && !close.test(lines[j]!)) j++;
    if (j >= lines.length) {
      // Unclosed: the rest is text (also a half proposal block).
      text.push(...lines.slice(i));
      break;
    }
    if (info === PROPOSAL_FENCE) {
      flush();
      index++;
      parts.push({ kind: "proposal", index, raw: lines.slice(i + 1, j).join("\n") });
    } else {
      text.push(...lines.slice(i, j + 1));
    }
    i = j + 1;
  }
  flush();
  return parts;
}

/**
 * Validates one block's text.
 *
 * @param raw - The JSON text of the block.
 * @returns The payload, or the reason it is invalid.
 */
export function parseProposal(raw: string): { payload: ProposalPayload } | { error: string } {
  let value: unknown;
  try {
    value = JSON.parse(raw);
  } catch (error) {
    return { error: `not JSON: ${error instanceof Error ? error.message : String(error)}` };
  }
  const parsed = ProposalPayloadSchema.safeParse(value);
  if (!parsed.success) {
    const issues = parsed.error.issues
      .slice(0, 5)
      .map((issue) => `${issue.path.join(".") || "(block)"}: ${issue.message}`)
      .join("; ");
    return { error: `does not match the proposal format: ${issues}` };
  }
  return { payload: parsed.data };
}

/**
 * Every closed proposal block of a reply, validated.
 *
 * @param reply - The reply text.
 * @returns The blocks in order.
 */
export function extractProposals(reply: string): ProposalBlock[] {
  return splitReply(reply)
    .filter((p): p is Extract<ReplyPart, { kind: "proposal" }> => p.kind === "proposal")
    .map((p) => {
      const result = parseProposal(p.raw);
      return "payload" in result
        ? { index: p.index, raw: p.raw, payload: result.payload, error: null }
        : { index: p.index, raw: p.raw, payload: null, error: result.error };
    });
}

/**
 * Compares two section texts as the backlog tool stores them: line ends and surrounding blank
 * lines do not count.
 *
 * @param a - One text, or null for a missing section.
 * @param b - The other.
 * @returns True when they are the same text.
 */
export function sameSectionText(a: string | null | undefined, b: string | null | undefined): boolean {
  /**
   * The normalised text.
   *
   * @param t - A text.
   * @returns It without CR and surrounding blank lines.
   */
  const norm = (t: string | null | undefined): string =>
    (t ?? "")
      .replace(/\r\n/g, "\n")
      .replace(/^\s*\n|\n\s*$/g, "")
      .trim();
  return norm(a) === norm(b);
}
