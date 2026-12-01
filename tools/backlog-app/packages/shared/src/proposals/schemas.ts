// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Proposals of the planning conversation (feature 429, `contracts/proposals.md`): what Claude
 * may suggest as a change of the item it plans with the maintainer. Claude writes each proposal as
 * a fenced block with the info string `tc-proposal` holding one JSON object; the server extracts
 * and validates the blocks (`extractProposals`), the page shows each as a card, and only the
 * maintainer's action applies one - through the backlog tool, like every change of the app.
 */

import { z } from "zod";

/** The body sections a proposal may change. */
export const PROPOSAL_SECTIONS = [
  "Problem",
  "Evidence",
  "Expected",
  "Decisions",
  "Approach",
  "Notes",
] as const;

/** A section a proposal may change. */
export type ProposalSection = (typeof PROPOSAL_SECTIONS)[number];

/** Item types a new-item proposal may create (work items only). */
export const PROPOSAL_ITEM_TYPES = ["bug", "feature", "improvement", "tech-debt"] as const;

/** The effort values of the legend. */
export const PROPOSAL_EFFORTS = ["S", "M", "L", "XL"] as const;

/** The who values of the legend. */
export const PROPOSAL_WHO = ["agent", "person", "both"] as const;

/** A slug as the backlog tool writes it. */
const Slug = z
  .string()
  .regex(/^[a-z0-9]+(-[a-z0-9]+)*$/, "must be a slug")
  .max(60);

/**
 * The first `#` or `##` heading line of a section text outside fenced code blocks (the backlog
 * tool's `section_text_heading`: inside a fence such a line is code, e.g. a shell comment).
 *
 * @param text - The section text.
 * @returns The line, or null.
 */
export function sectionTextHeading(text: string): string | null {
  let fence: string | null = null;
  let prev = "";
  for (const line of text.replace(/\r\n?/g, "\n").split("\n")) {
    // a bidi control makes the text read differently on screen than in a run's input
    if (/[‪-‮⁦-⁩]/.test(line)) return `a bidi control character in ${line}`;
    const s = line.trimStart();
    if (fence) {
      if (s.startsWith(fence)) fence = null;
      prev = "";
      continue;
    }
    if (s.startsWith("```") || s.startsWith("~~~")) {
      fence = s.slice(0, 3);
      prev = "";
      continue;
    }
    if (/^ {0,3}#{1,2}(\s|$)/.test(line)) return line;
    // a setext heading: a paragraph line underlined with '=' or '-'
    if (
      /^ {0,3}(=+|-+)\s*$/.test(line) &&
      prev.trim() &&
      !/^\s*([-*+]|\d+[.)])\s/.test(prev) &&
      !/^\s*[|>]/.test(prev)
    ) {
      return `${prev} / ${line}`;
    }
    prev = line;
  }
  // an unclosed fence would turn every later section of the item into code
  if (fence) return `an unclosed ${fence} code fence`;
  return null;
}

/**
 * A section text: Markdown without a `#` or `##` heading line outside code blocks (it would start
 * another section; the backlog tool refuses it too).
 */
export const SectionText = z
  .string()
  .min(1)
  .max(20_000)
  .refine(
    (text) => sectionTextHeading(text) === null,
    "must not hold a '#' or '##' heading line or an unclosed code fence",
  )
  .refine((text) => text.trim().length > 0, "must not be empty");

/** The reason Claude gives for a proposal. */
const Reason = z.string().min(1).max(300);

/** One line of a header value (title). */
const OneLine = z
  .string()
  .min(1)
  .regex(/^[^\p{Cc}]*$/u, "must be one line without control characters");

/** A section proposal: the whole new text, or text appended at the end. */
export const SectionProposalSchema = z
  .strictObject({
    /** The kind. */
    kind: z.literal("section"),
    /** The section. */
    section: z.enum(PROPOSAL_SECTIONS),
    /** The complete new text of the section. */
    text: SectionText.optional(),
    /** Text added at the end of the section (created when missing). */
    append: SectionText.optional(),
    /** Why. */
    reason: Reason,
  })
  .refine((p) => (p.text === undefined) !== (p.append === undefined), {
    message: "give exactly one of 'text' and 'append'",
  });

/** The header fields a fields proposal may set. */
export const ProposalFieldsSchema = z
  .strictObject({
    /** The title (at most 80 characters). */
    title: OneLine.max(80).optional(),
    /** Severity 0-10. */
    severity: z.number().int().min(0).max(10).optional(),
    /** Effort. */
    effort: z.enum(PROPOSAL_EFFORTS).optional(),
    /** Area (a value of the legend; the tool validates it). */
    area: z
      .string()
      .regex(/^[a-z0-9-]+$/, "must be an area of the legend")
      .max(40)
      .optional(),
    /** Who. */
    who: z.enum(PROPOSAL_WHO).optional(),
    /** Items that must be done first. */
    "depends-on": z.array(Slug).max(20).optional(),
    /** Items a reader should also read. */
    related: z.array(Slug).max(20).optional(),
  })
  .refine((f) => Object.keys(f).length > 0, { message: "set at least one field" });

/** Fields a proposal may set. */
export type ProposalFields = z.infer<typeof ProposalFieldsSchema>;

/** A fields proposal. */
export const FieldsProposalSchema = z.strictObject({
  /** The kind. */
  kind: z.literal("fields"),
  /** The new values. */
  set: ProposalFieldsSchema,
  /** Why. */
  reason: Reason,
});

/** A new item for the Inbox. */
export const NewItemProposalSchema = z.strictObject({
  /** The kind. */
  kind: z.literal("new-item"),
  /** The title. */
  title: OneLine.max(80),
  /** The type. */
  type: z.enum(PROPOSAL_ITEM_TYPES),
  /** Severity 0-10. */
  severity: z.number().int().min(0).max(10),
  /** Area of the legend. */
  area: z
    .string()
    .regex(/^[a-z0-9-]+$/, "must be an area of the legend")
    .max(40),
  /** Who. */
  who: z.enum(PROPOSAL_WHO).default("agent"),
  /** Effort, if estimated. */
  effort: z.enum(PROPOSAL_EFFORTS).optional(),
  /** Problem. */
  problem: SectionText,
  /** Evidence. */
  evidence: SectionText,
  /** Expected. */
  expected: SectionText,
  /** Why. */
  reason: Reason,
});

/** What a proposal changes, by kind (also the shape of an edited payload). */
export const ProposalPayloadSchema = z.union([
  SectionProposalSchema,
  FieldsProposalSchema,
  NewItemProposalSchema,
]);

/** A proposal payload. */
export type ProposalPayload = z.infer<typeof ProposalPayloadSchema>;

/** A section proposal payload. */
export type SectionProposal = z.infer<typeof SectionProposalSchema>;

/** A fields proposal payload. */
export type FieldsProposal = z.infer<typeof FieldsProposalSchema>;

/** A new-item proposal payload. */
export type NewItemProposal = z.infer<typeof NewItemProposalSchema>;

/** States of a proposal. */
export const PROPOSAL_STATES = ["open", "applied", "dismissed", "refused", "invalid"] as const;

/** States of a proposal's automatic apply (feature 437). */
export const PROPOSAL_AUTO_STATES = ["pending", "applied", "skipped"] as const;

/**
 * The automatic apply of a proposal (feature 437, `specs/437-chat-auto-apply/data-model.md`):
 * waiting for its turn, applied automatically, or not applied automatically with the reason (the
 * proposal then waits for the maintainer as a card).
 */
export const ProposalAutoSchema = z.object({
  /** The state. */
  state: z.enum(PROPOSAL_AUTO_STATES),
  /** Why it was not applied automatically (null otherwise). */
  reason: z.string().nullable(),
  /** When the state was set (ISO). */
  at: z.string(),
});

/** The automatic apply of a proposal. */
export type ProposalAuto = z.infer<typeof ProposalAutoSchema>;

/** A proposal as the conversation keeps it. */
export const ProposalSchema = z.object({
  /** `<turn>.<n>`: the n-th block of the turn's reply. */
  id: z.string().regex(/^\d+\.\d+$/),
  /** The turn whose reply carried it. */
  turn: z.number().int().positive(),
  /** The kind (`invalid` for a block that did not validate). */
  kind: z.enum(["section", "fields", "new-item", "invalid"]),
  /** Claude's reason (empty for an invalid block). */
  reason: z.string(),
  /** The validated payload, or null for an invalid block. */
  payload: ProposalPayloadSchema.nullable(),
  /** The block's raw text (shown for an invalid block). */
  raw: z.string(),
  /**
   * What the item held when the proposal was made, taken by the server: the section's text (null
   * when it was missing) or the current value of each field being set.
   */
  seen: z
    .object({
      /** The section text, for a section proposal. */
      section: z.string().nullable().optional(),
      /** Field values, for a fields proposal. */
      fields: z.record(z.string(), z.unknown()).optional(),
    })
    .default({}),
  /** The state. */
  state: z.enum(PROPOSAL_STATES),
  /** Refusal or invalid reason, or the new item's slug. */
  outcome: z.string().nullable(),
  /** The payload actually applied (after an edit), or null. */
  applied: ProposalPayloadSchema.nullable(),
  /** Increases on every state change; drives what Claude is told next. */
  rev: z.number().int().nonnegative(),
  /** When it was made (ISO). */
  at: z.string(),
  /** When it was applied, dismissed or refused (ISO). */
  decidedAt: z.string().nullable(),
  /** Its automatic apply (feature 437), or null when none was attempted. */
  auto: ProposalAutoSchema.nullable().default(null),
});

/** A proposal. */
export type Proposal = z.infer<typeof ProposalSchema>;
