// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file The open GitHub issues as the import page shows them (feature 429, user story 5): the
 * backlog tool's `github-issues --json`, with the decision `import-github` would make for each.
 */

import { z } from "zod";

/** One open issue. */
export const GithubIssueSchema = z.object({
  /** Issue number. */
  number: z.number().int().positive(),
  /** Title. */
  title: z.string(),
  /** Label names. */
  labels: z.array(z.string()),
  /** Login of the author. */
  author: z.string(),
  /** When it was opened (ISO). */
  created: z.string(),
  /** Its page. */
  url: z.string(),
  /** True for a pull request (GitHub lists them as issues). */
  pullRequest: z.boolean(),
  /** The item that holds it now, or null. */
  imported: z.string().nullable(),
  /** Why the import skips it, or null when it would import it. */
  skip: z.string().nullable(),
  /** The type the import gives it (from the labels). */
  type: z.string(),
  /** The area the label import gives it. */
  area: z.string(),
});

/** An open issue. */
export type GithubIssue = z.infer<typeof GithubIssueSchema>;

/** The answer of `GET /api/github/issues`. */
export const GithubIssuesSchema = z.object({
  /** The issues by number. */
  issues: z.array(GithubIssueSchema),
  /** When the list was read from GitHub (ISO). */
  fetchedAt: z.string(),
});

/** The issue list. */
export type GithubIssues = z.infer<typeof GithubIssuesSchema>;

/** The answer of `POST /api/import-github/batch`. */
export const GithubBatchResultSchema = z.object({
  /** One row per requested issue. */
  results: z.array(
    z.object({
      /** Issue number. */
      number: z.number().int(),
      /** True when imported. */
      ok: z.boolean(),
      /** The new item. */
      slug: z.string().nullable(),
      /** The tool's refusal. */
      refused: z.string().nullable(),
    }),
  ),
});

/** A batch result. */
export type GithubBatchResult = z.infer<typeof GithubBatchResultSchema>;
