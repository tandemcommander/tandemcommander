// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Proposals of the planning conversation on the server (feature 429,
 * `specs/429-item-planning-chat/contracts/proposals.md`): taken from a finished reply with what
 * the item held when the message was sent, turned into backlog tool commands when the maintainer
 * applies one (or the app does, with *Auto-apply* on - feature 437), and reported back to Claude
 * with the next message. Nothing here writes a file: the commands run through the write queue like
 * every change of the app.
 */

import {
  ApiError,
  extractProposals,
  sameSectionText,
  type Conversation,
  type FieldsProposal,
  type Item,
  type NewItemProposal,
  type Proposal,
  type ProposalPayload,
  type SectionProposal,
  type Turn,
} from "@backlog-app/shared";
import type { ApplyOperation } from "../ai/apply.ts";

/** Field names of a fields proposal, as the item and the tool name them. */
const FIELD_OF_ITEM: Record<string, (item: Item) => unknown> = {
  title: (i) => i.title,
  severity: (i) => i.severity,
  effort: (i) => i.effort,
  area: (i) => i.area,
  who: (i) => i.who,
  "depends-on": (i) => i.dependsOn,
  related: (i) => i.related,
};

/**
 * The current text of one body section of an item.
 *
 * @param item - The item.
 * @param section - The section name.
 * @returns The text, or null when the item has no such section.
 */
export function sectionText(item: Item, section: string): string | null {
  return item.body.find((b) => b.name === section)?.markdown ?? null;
}

/**
 * What a payload changes in the item as it is now: the section's text or the fields' values.
 *
 * @param payload - The proposal's payload.
 * @param item - The item.
 * @returns The `seen` record.
 */
export function seenOf(payload: ProposalPayload | null, item: Item | null): Proposal["seen"] {
  if (!payload || !item) return {};
  if (payload.kind === "section") return { section: sectionText(item, payload.section) };
  if (payload.kind === "fields") {
    const fields: Record<string, unknown> = {};
    for (const key of Object.keys(payload.set)) fields[key] = FIELD_OF_ITEM[key]?.(item) ?? null;
    return { fields };
  }
  return {};
}

/**
 * The next revision number of a conversation's proposals.
 *
 * @param conversation - The conversation.
 * @returns One more than the highest revision.
 */
export function nextRev(conversation: Conversation): number {
  return conversation.proposals.reduce((max, p) => Math.max(max, p.rev), conversation.reported) + 1;
}

/**
 * Takes the proposals of a finished (or stopped) turn into the conversation. A turn is taken
 * once; blocks that do not validate become `invalid` proposals, reported to Claude.
 *
 * @param conversation - The conversation (changed in place).
 * @param turn - The turn.
 * @param item - The item as it was when the message was sent, or null when unknown.
 * @returns The new proposals.
 */
export function recordProposals(conversation: Conversation, turn: Turn, item: Item | null): Proposal[] {
  if (conversation.proposals.some((p) => p.turn === turn.id)) return [];
  const now = new Date().toISOString();
  const made: Proposal[] = [];
  for (const block of extractProposals(turn.assistant)) {
    const rev = nextRev(conversation) + made.length;
    const invalid = block.payload === null;
    made.push({
      id: `${turn.id}.${block.index}`,
      turn: turn.id,
      kind: invalid ? "invalid" : block.payload!.kind,
      reason: block.payload?.reason ?? "",
      payload: block.payload,
      raw: block.raw.slice(0, 40_000),
      seen: seenOf(block.payload, item),
      state: invalid ? "invalid" : "open",
      outcome: invalid ? block.error : null,
      applied: null,
      // An invalid block is reported with the next message; an open one only when decided.
      rev: invalid ? rev : 0,
      at: now,
      decidedAt: invalid ? now : null,
      auto: null,
    });
  }
  conversation.proposals.push(...made);
  return made;
}

/**
 * Whether a payload would overwrite something that changed since the proposal was made.
 *
 * @param proposal - The proposal (its `seen`).
 * @param payload - The payload to apply.
 * @param item - The item now.
 * @returns The current values that differ, or null when nothing changed underneath.
 */
export function staleness(
  proposal: Proposal,
  payload: ProposalPayload,
  item: Item,
): { section?: string | null; fields?: Record<string, unknown> } | null {
  if (payload.kind === "section") {
    // Appending never overwrites; a replacement must start from what Claude saw.
    if (payload.append !== undefined) return null;
    if (proposal.seen.section === undefined) return null;
    const now = sectionText(item, payload.section);
    // The section already holds the proposed text: nothing is overwritten (review 429, round 2).
    if (sameSectionText(now, payload.text)) return null;
    return sameSectionText(now, proposal.seen.section) ? null : { section: now };
  }
  if (payload.kind === "fields") {
    const seen = proposal.seen.fields ?? {};
    const changed: Record<string, unknown> = {};
    for (const key of Object.keys(payload.set)) {
      if (!(key in seen)) continue;
      const now = FIELD_OF_ITEM[key]?.(item) ?? null;
      const proposed = (payload.set as Record<string, unknown>)[key];
      if (JSON.stringify(now) === JSON.stringify(proposed)) continue;
      if (JSON.stringify(now) !== JSON.stringify(seen[key])) changed[key] = now;
    }
    return Object.keys(changed).length ? { fields: changed } : null;
  }
  return null;
}

/**
 * Whether an append would add text the section already holds (the same decision proposed in two
 * replies and applied twice; review 429, round 2).
 *
 * @param payload - The payload.
 * @param item - The item now.
 * @returns The refusal text, or null.
 */
export function duplicateAppend(payload: ProposalPayload, item: Item): string | null {
  if (payload.kind !== "section" || payload.append === undefined) return null;
  // Whole lines, in a row (a shorter decision is not a duplicate of a longer one; final check).
  /**
   * The trimmed, non-empty lines of a text.
   *
   * @param t - The text.
   * @returns Its lines.
   */
  const lines = (t: string): string[] =>
    t
      .replace(/\r\n?/g, "\n")
      .split("\n")
      .map((l) => l.trim())
      .filter(Boolean);
  const now = lines(sectionText(item, payload.section) ?? "");
  const added = lines(payload.append);
  if (added.length === 0) return null;
  for (let i = 0; i + added.length <= now.length; i++) {
    if (added.every((l, k) => now[i + k] === l)) return `${payload.section} already holds this text`;
  }
  return null;
}

/**
 * Formats a header value for `set key=value`.
 *
 * @param value - The value.
 * @returns The text.
 */
function setValue(value: unknown): string {
  if (Array.isArray(value)) return value.length ? value.join(",") : "[]";
  return String(value);
}

/**
 * The log line of an applied proposal.
 *
 * @param reason - Claude's reason.
 * @param auto - True when it was applied automatically (feature 437): the item's log then tells a
 *   decision Claude wrote without the maintainer's review from one the maintainer applied.
 * @returns The one-line log text.
 */
function logLine(reason: string, auto = false): string {
  const one = reason
    .replace(/\p{Cc}+/gu, " ")
    .replace(/\s+/g, " ")
    .trim();
  const source = auto ? "planning conversation, auto-applied" : "planning conversation";
  // Cut at a whole character, never inside a surrogate pair (review 437, round 4: a lone half of
  // an emoji made the backlog tool refuse the line).
  return Array.from(`${source}: ${one || "applied a proposal"}`)
    .slice(0, 300)
    .join("");
}

/**
 * The backlog tool commands of a section proposal.
 *
 * @param slug - The planned item.
 * @param p - The payload.
 * @param auto - True for the automatic apply (feature 437): the log or the evidence line says so.
 * @returns The commands.
 */
function sectionOperations(slug: string, p: SectionProposal, auto: boolean): ApplyOperation[] {
  return [
    {
      operation: "body",
      args: ["body", slug, "--section", p.section],
      texts: {
        ...(p.append !== undefined ? { append: p.append } : { markdown: p.text }),
        log: logLine(p.reason, auto),
      },
      summary: `${slug}: ${p.append !== undefined ? "added to" : "edited"} ${p.section} (planning)`,
      reason: p.reason,
    },
  ];
}

/**
 * The backlog tool commands of a fields proposal.
 *
 * @param slug - The planned item.
 * @param p - The payload.
 * @param auto - True for the automatic apply (feature 437): the log or the evidence line says so.
 * @returns The commands.
 */
function fieldsOperations(slug: string, p: FieldsProposal, auto: boolean): ApplyOperation[] {
  const pairs: string[] = [];
  const texts: Record<string, unknown> = { log: logLine(p.reason, auto) };
  for (const [key, value] of Object.entries(p.set)) {
    if (value === undefined) continue;
    // The title goes on stdin (any text); the other values are validated enums, numbers or slugs.
    if (key === "title") texts["title"] = value;
    else pairs.push(`${key}=${setValue(value)}`);
  }
  const names = Object.keys(p.set).join(", ");
  return [
    {
      operation: "set",
      args: ["set", slug, ...pairs],
      texts,
      summary: `${slug}: set ${names} (planning)`,
      reason: p.reason,
    },
  ];
}

/**
 * The backlog tool commands of a new-item proposal.
 *
 * @param slug - The planned item (listed in the new item's `related`).
 * @param p - The payload.
 * @param today - The date for the evidence line.
 * @param auto - True for the automatic apply (feature 437): the log or the evidence line says so.
 * @returns The commands.
 */
function newItemOperations(slug: string, p: NewItemProposal, today: string, auto: boolean): ApplyOperation[] {
  const args = [
    "new",
    `--type=${p.type}`,
    "--severity",
    String(p.severity),
    `--area=${p.area}`,
    `--who=${p.who}`,
    "--source",
    "manual",
    "--related",
    slug,
  ];
  if (p.effort) args.push(`--effort=${p.effort}`);
  return [
    {
      operation: "new",
      args,
      texts: {
        title: p.title,
        problem: p.problem,
        evidence: `${p.evidence.trimEnd()}\n\nSplit off in the planning conversation of \`${slug}\` (${today}${auto ? ", auto-applied" : ""}).`,
        expected: p.expected,
      },
      summary: (created) => `${created}: created in Inbox (split off while planning ${slug})`,
      reason: p.reason,
    },
  ];
}

/**
 * The backlog tool commands that apply a payload.
 *
 * @param slug - The planned item.
 * @param payload - The payload.
 * @param auto - True for the automatic apply (feature 437): the log or the evidence line says so.
 * @returns The commands.
 */
export function proposalOperations(slug: string, payload: ProposalPayload, auto = false): ApplyOperation[] {
  if (payload.kind === "section") return sectionOperations(slug, payload, auto);
  if (payload.kind === "fields") return fieldsOperations(slug, payload, auto);
  return newItemOperations(slug, payload, new Date().toISOString().slice(0, 10), auto);
}

/**
 * The outcomes block of the next message: every proposal decided (or found invalid) since the
 * last message, as data for Claude. Marks them reported.
 *
 * @param conversation - The conversation (its `reported` is advanced).
 * @returns The block, or null when nothing changed.
 */
export function takeOutcomes(conversation: Conversation): string | null {
  // An open proposal is told only when the automatic apply left it to the maintainer (feature 437).
  const fresh = conversation.proposals
    .filter((p) => p.rev > conversation.reported && (p.state !== "open" || p.auto?.state === "skipped"))
    .sort((a, b) => a.rev - b.rev);
  if (fresh.length === 0) return null;
  conversation.reported = Math.max(conversation.reported, ...fresh.map((p) => p.rev));
  const lines = fresh.map((p) => {
    if (p.state === "open") {
      return `- ${p.id} not applied automatically: ${p.auto?.reason ?? "?"}; it waits for the maintainer`;
    }
    if (p.state === "applied" && p.auto?.state === "applied") {
      const created = p.kind === "new-item" && p.outcome ? ` as item ${p.outcome}` : "";
      return `- ${p.id} applied automatically${created} (Auto-apply is on)`;
    }
    if (p.state === "applied") {
      const edited = p.applied && JSON.stringify(p.applied) !== JSON.stringify(p.payload);
      const created = p.kind === "new-item" && p.outcome ? ` as item ${p.outcome}` : "";
      return `- ${p.id} applied${created}${edited ? ` (edited by the maintainer: ${JSON.stringify(p.applied)})` : ""}`;
    }
    if (p.state === "dismissed") return `- ${p.id} dismissed by the maintainer`;
    if (p.state === "refused") return `- ${p.id} refused: ${p.outcome ?? "?"}`;
    return `- ${p.id} invalid, not shown as a proposal: ${p.outcome ?? "?"}`;
  });
  return ["# Outcomes of your proposals (data)", "", ...lines].join("\n");
}

/**
 * The payload to apply: the maintainer's edit (of the same kind) or the proposal's own.
 *
 * @param proposal - The proposal.
 * @param edited - The edited payload, if any.
 * @returns The payload.
 * @throws ApiError `invalid-request` for an invalid proposal or another kind.
 */
export function payloadToApply(proposal: Proposal, edited: ProposalPayload | undefined): ProposalPayload {
  if (!proposal.payload) throw new ApiError("invalid-request", "an invalid proposal cannot be applied");
  if (!edited) return proposal.payload;
  if (edited.kind !== proposal.payload.kind) {
    throw new ApiError("invalid-request", "an edited proposal keeps its kind");
  }
  if (
    edited.kind === "section" &&
    proposal.payload.kind === "section" &&
    edited.section !== proposal.payload.section
  ) {
    throw new ApiError("invalid-request", "an edited section proposal keeps its section");
  }
  return edited;
}

/**
 * The data block that tells Claude which proposal mode is active (feature 437).
 *
 * @param on - True when the proposals are applied automatically.
 * @returns The block.
 */
export function proposalModeBlock(on: boolean): string {
  return [
    "# Proposal mode (data)",
    "",
    on
      ? "Auto-apply is ON: every valid proposal of your reply is applied to the item as soon as the reply ends, without the maintainer reviewing it (they can undo it in the change tray). Propose only what the maintainer agreed in their own words; a decision only for a point they settled."
      : "Auto-apply is OFF: each proposal is shown to the maintainer as a card, and nothing changes until they apply it.",
  ].join("\n");
}

/**
 * A new top-level entry of a Markdown list (no indentation): what a new decision starts with. At
 * most nine digits - CommonMark's limit; a longer number is no list marker (review 437, round 7).
 */
const TOP_LEVEL_ENTRY = /^([-*+]|\d{1,9}[.)])\s/;

/** A line of a list: an entry at any depth, or an indented continuation of one. */
const IN_A_LIST = /^(\s*([-*+]|\d{1,9}[.)])\s|\s+\S)/;

/**
 * Whether a change of the item's *Decisions* does more than add new decisions after the ones the
 * item holds (review 437: round 1 M1, rounds 5 and 6). The maintainer's decisions bind every run
 * (CLAUDE.md, 429), so the automatic apply only adds new entries after them:
 * - a replacement must start with the current section, line by line with its blank lines (a blank
 *   line can end a Markdown block; trailing spaces, line ends and blank lines at its start or end
 *   aside) - nothing dropped, reworded, reordered, moved under another, commented out or fenced;
 * - what is added (the append, or what follows the kept text) must begin a new top-level list
 *   entry - an indented line, a sub-point or a lazy line would read as part of the last decision -
 *   and, in a replacement, follow a blank line unless the kept text ends in a list line.
 * A section without decisions may take anything. Anything else waits for the maintainer as a card.
 *
 * @param payload - The payload.
 * @param item - The item now.
 * @returns The reason, or null when it only adds decisions (or it is no change of *Decisions*).
 */
export function droppedDecisions(payload: ProposalPayload, item: Item): string | null {
  if (payload.kind !== "section" || payload.section !== "Decisions") return null;
  /**
   * The lines of a text: line ends normalised, trailing spaces and the blank lines at its start and
   * end removed (blank lines inside are kept).
   *
   * @param t - The text.
   * @returns Its lines.
   */
  const lines = (t: string): string[] => {
    const all = t
      .replace(/\r\n?/g, "\n")
      .split("\n")
      .map((l) => l.trimEnd());
    while (all.length > 0 && all[0] === "") all.shift();
    while (all.length > 0 && all.at(-1) === "") all.pop();
    return all;
  };
  const now = lines(sectionText(item, "Decisions") ?? "");
  if (now.length === 0) return null;
  let added: string[];
  if (payload.text !== undefined) {
    const proposed = lines(payload.text);
    const kept = now.length <= proposed.length && now.every((line, i) => proposed[i] === line);
    if (!kept) {
      return "it would change your decisions, not only add after them - a replacement of the Decisions waits for your review";
    }
    added = proposed.slice(now.length);
    // Straight after a paragraph (no blank line between) an ordered entry other than 1 joins it,
    // and an HTML block swallows any; after a list line any entry starts a new one. Conservative:
    // without a blank line only a list line may come before - as the tool's own append joins
    // (rounds 7 and 8).
    if (added.length > 0 && added[0] !== "" && !IN_A_LIST.test(now.at(-1)!)) {
      return "what it adds would read as part of your last decision (no blank line after it) - it waits for your review";
    }
  } else {
    added = lines(payload.append ?? "");
  }
  const first = added.find((l) => l !== "");
  if (first !== undefined && !TOP_LEVEL_ENTRY.test(first)) {
    return "what it adds would read as part of your last decision (not a new list entry) - it waits for your review";
  }
  return null;
}

/**
 * Why a proposal could not be applied automatically, from the error of its apply (feature 437,
 * `contracts/auto-apply.md`, *Reasons*).
 *
 * @param error - The error.
 * @returns The reason shown after "Not applied automatically: ".
 */
export function autoApplyReason(error: unknown): string {
  if (error instanceof ApiError && error.code === "stale") {
    return "the item changed since Claude read it - look at the current text before applying";
  }
  if (error instanceof ApiError && error.code === "changed-underneath") {
    return "the item changed while it was being applied - look at the current text before applying";
  }
  const text = error instanceof Error ? error.message : String(error);
  return text.trim() || "the change failed";
}
