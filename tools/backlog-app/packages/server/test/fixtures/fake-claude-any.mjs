// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file A fake `claude` for tests that need both the conversation and the one-shot AI jobs
 * (feature 429: the planning conversation and *Assess the issue*): a job is started with
 * `--json-schema`, a conversation with `--input-format stream-json`; this script runs the matching
 * fake (`fake-claude-job.mjs` or `fake-claude-chat.mjs`) with the same arguments and environment.
 */

if (process.argv.includes("--json-schema")) {
  await import("./fake-claude-job.mjs");
} else {
  await import("./fake-claude-chat.mjs");
}
