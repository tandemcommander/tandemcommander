// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file A fake `claude -p --input-format stream-json --output-format stream-json` for the
 * conversation tests (feature 371; run with Node through `BACKLOG_APP_CLAUDE`).
 *
 * It reads user messages as JSON lines from stdin and answers each one with the lines a real
 * claude 2.1.316 prints in bidirectional mode: `system/init` once (with the session id from
 * `--session-id` or `--resume`), three `stream_event` text deltas, one assistant `tool_use`
 * (Grep), its `user` tool result, the assembled `assistant` text and a `result` (success, cost
 * 0.01). The process stays alive between messages and exits when stdin ends.
 *
 * Every received message is appended to the file named by `FAKE_CHAT_STDIN_FILE`, and the
 * arguments are written to `FAKE_CHAT_ARGV_FILE`. `FAKE_CHAT_MODE` chooses the behaviour:
 * - `ok` (default): a reply "You asked: <text>" with the echo of the message's first line;
 * - `slow`: the deltas arrive 300 ms apart and the result after 2 s (for stop tests);
 * - `budget`: the first result is `error_max_budget_usd` and the process exits 1;
 * - `crash`: exits 3 after the first delta without a result;
 * - `hang`: never answers (for the turn time limit).
 *
 * Feature 429: a message holding one of these words gets proposal blocks after the echo:
 * `PROPOSE-DECISION` (append to Decisions), `PROPOSE-EXPECTED` (replace Expected), `PROPOSE-FIELDS`
 * (severity 4, effort S), `PROPOSE-NEWITEM` (a new Inbox item), `PROPOSE-BAD` (a block that is not
 * JSON), `PROPOSE-HEADING` (a section text with a `##` line - invalid), `PROPOSE-TWO` (two blocks),
 * `PROPOSE-REPLACE-DECISIONS` (the whole Decisions section replaced; feature 437).
 */

import { appendFileSync, writeFileSync } from "node:fs";
import { createInterface } from "node:readline";

/** The mode chosen by the test. */
const mode = process.env.FAKE_CHAT_MODE ?? "ok";

/** The arguments after the script's own path. */
const argv = process.argv.slice(2);

/**
 * The value after a flag.
 *
 * @param flag - The flag.
 * @returns The value or null.
 */
function argOf(flag) {
  const at = argv.indexOf(flag);
  return at >= 0 && at + 1 < argv.length ? argv[at + 1] : null;
}

/** The session id the app chose (or resumed). */
const session = argOf("--session-id") ?? argOf("--resume") ?? "fake-session";

/**
 * Prints one stream-json line.
 *
 * @param value - The event object.
 */
function emit(value) {
  process.stdout.write(`${JSON.stringify(value)}\n`);
}

/**
 * Waits.
 *
 * @param ms - Milliseconds.
 * @returns Resolves after the wait.
 */
function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

/**
 * The text delta event of claude's `--include-partial-messages`.
 *
 * @param text - The text piece.
 * @returns The event.
 */
function delta(text) {
  return {
    type: "stream_event",
    event: { type: "content_block_delta", index: 0, delta: { type: "text_delta", text } },
    session_id: session,
  };
}

if (process.env.FAKE_CHAT_ARGV_FILE)
  writeFileSync(process.env.FAKE_CHAT_ARGV_FILE, JSON.stringify(argv), "utf8");

emit({
  type: "system",
  subtype: "init",
  session_id: session,
  model: "fake-model",
  tools: ["Read", "Grep", "Glob"],
});

/**
 * A proposal block.
 *
 * @param value - The proposal object.
 * @returns The fenced block with a leading blank line.
 */
function block(value) {
  const fence = "`".repeat(3);
  return `\n\n${fence}tc-proposal\n${JSON.stringify(value)}\n${fence}\n`;
}

/**
 * A reply for the reading-width test (feature 435): a long paragraph of prose, a code block with
 * one very long line and a table wider than any reading column.
 *
 * @returns The text to append to the reply.
 */
function wideReply() {
  const fence = "`".repeat(3);
  const sentence =
    "The conversation keeps every line of prose to a comfortable reading width on a wide screen.";
  const paragraph = `Long paragraph: ${Array.from({ length: 8 }, () => sentence).join(" ")}`;
  const code = `const wide = "${"x".repeat(300)}";`;
  const cells = Array.from({ length: 14 }, (_, i) => `column-number-${i + 1}`);
  const table = `| ${cells.join(" | ")} |\n|${cells.map(() => "---").join("|")}|\n| ${cells.join(" | ")} |`;
  return `\n\n${paragraph}\n\n${fence}js\n${code}\n${fence}\n\n${table}\n`;
}

/**
 * The proposal blocks a message asks for (feature 429).
 *
 * @param body - The maintainer's text.
 * @returns The text to append to the reply.
 */
function proposalsFor(body) {
  let out = "";
  if (body.includes("PROPOSE-DECISION") || body.includes("PROPOSE-TWO"))
    out += block({
      kind: "section",
      section: "Decisions",
      append: "- Keep the dialog modal - the maintainer decided (2026-11-29)",
      reason: "agreed in the conversation",
    });
  if (body.includes("PROPOSE-EXPECTED") || body.includes("PROPOSE-TWO"))
    out += block({
      kind: "section",
      section: "Expected",
      text: "The probe row X passes; nothing else changes.",
      reason: "testable expected state",
    });
  if (body.includes("PROPOSE-REPLACE-DECISIONS"))
    out += block({
      kind: "section",
      section: "Decisions",
      text: "- Claude rewrote this (2026-12-01)",
      reason: "a whole new Decisions section",
    });
  if (body.includes("PROPOSE-FIELDS"))
    out += block({ kind: "fields", set: { severity: 4, effort: "S" }, reason: "smaller than thought" });
  if (body.includes("PROPOSE-NEWITEM"))
    out += block({
      kind: "new-item",
      title: "Export of the planned list can wait",
      type: "feature",
      severity: 3,
      area: "viewer",
      who: "agent",
      effort: "M",
      problem: "The export was split off.",
      evidence: "Discussed in the planning conversation.",
      expected: "An export exists.",
      reason: "split off",
    });
  if (body.includes("WIDE-REPLY")) out += wideReply();
  if (body.includes("PROPOSE-BAD")) out += "\n\n```tc-proposal\n{not json\n```\n";
  if (body.includes("PROPOSE-HEADING"))
    out += block({ kind: "section", section: "Notes", text: "ok\n## Sneaky", reason: "x" });
  return out;
}

/** Messages answered so far. */
let turns = 0;
/** Messages are answered one after the other; a later one waits for the earlier answer. */
let chain = Promise.resolve();

/**
 * Answers one message.
 *
 * @param text - The message's text.
 */
async function answer(text) {
  turns++;
  if (process.env.FAKE_CHAT_STDIN_FILE)
    appendFileSync(process.env.FAKE_CHAT_STDIN_FILE, `${text}\n=====\n`, "utf8");
  if (mode === "hang") return;
  const pause = mode === "slow" ? 300 : 0;
  // The first message carries the context block; the maintainer's text follows its marker.
  const marker = "# The maintainer's message";
  const body = text.includes(marker) ? (text.split(marker).pop() ?? "") : text;
  const firstLine = body.split("\n").find((line) => line.trim() !== "") ?? "";
  const extra = proposalsFor(body);
  const reply = `You asked: ${firstLine.slice(0, 120)}${extra}`;
  emit(delta("You "));
  if (mode === "crash") {
    process.exit(3);
  }
  await sleep(pause);
  emit(delta("asked: "));
  await sleep(pause);
  emit({
    type: "assistant",
    message: {
      content: [{ type: "tool_use", id: `toolu_${turns}`, name: "Grep", input: { pattern: "LoadStr" } }],
    },
    session_id: session,
  });
  emit({
    type: "user",
    message: {
      content: [{ type: "tool_result", tool_use_id: `toolu_${turns}`, content: "src/a.cpp:1: LoadStr" }],
    },
    session_id: session,
  });
  await sleep(pause);
  emit(delta(firstLine.slice(0, 120)));
  if (extra) emit(delta(extra));
  emit({ type: "assistant", message: { content: [{ type: "text", text: reply }] }, session_id: session });
  if (mode === "slow") await sleep(2000);
  if (mode === "budget") {
    emit({
      type: "result",
      subtype: "error_max_budget_usd",
      is_error: true,
      errors: ["Reached maximum budget ($5)"],
      total_cost_usd: 5.01,
      session_id: session,
    });
    process.exit(1);
  }
  emit({
    type: "result",
    subtype: "success",
    is_error: false,
    num_turns: turns,
    total_cost_usd: 0.01 * turns,
    result: reply,
    session_id: session,
  });
}

/** Reads the maintainer's messages line by line. */
const lines = createInterface({ input: process.stdin });
lines.on("line", (line) => {
  if (!line.trim()) return;
  let message;
  try {
    message = JSON.parse(line);
  } catch {
    return;
  }
  const content = message?.message?.content;
  const text =
    typeof content === "string"
      ? content
      : Array.isArray(content)
        ? content.map((c) => c.text ?? "").join("")
        : "";
  chain = chain.then(() => answer(text));
});
lines.on("close", () => {
  void chain.then(() => process.exit(0));
});
