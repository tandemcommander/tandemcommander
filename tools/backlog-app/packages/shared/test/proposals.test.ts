// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Tests of the pure rules of feature 429: proposal blocks taken from a reply (closed blocks
 * only, other fences ignored, invalid ones reported), the line diff and the append join of the
 * proposal cards, and the attachment name rule the page checks before an upload.
 */

import { describe, expect, it } from "vitest";
import {
  appendedText,
  attachmentKind,
  attachmentNameProblem,
  extractProposals,
  lineDiff,
  pastedImageName,
  sameSectionText,
  sectionTextHeading,
  splitReply,
} from "../src/index.ts";

const FENCE = "`".repeat(3);

/**
 * A proposal block.
 *
 * @param body - The JSON text.
 * @returns The block.
 */
const block = (body: string): string => `${FENCE}tc-proposal\n${body}\n${FENCE}`;

describe("proposal blocks", () => {
  it("takes every closed block in order, validated", () => {
    const reply = [
      "Here is what we agreed:",
      block('{"kind":"section","section":"Decisions","append":"- a","reason":"r"}'),
      "and the effort:",
      block('{"kind":"fields","set":{"effort":"S"},"reason":"r"}'),
    ].join("\n");
    const blocks = extractProposals(reply);
    expect(blocks.map((b) => [b.index, b.payload?.kind, b.error])).toEqual([
      [1, "section", null],
      [2, "fields", null],
    ]);
    const parts = splitReply(reply);
    expect(parts.map((p) => p.kind)).toEqual(["text", "proposal", "text", "proposal"]);
  });

  it("reports a block that is not JSON or does not match, never drops it", () => {
    const blocks = extractProposals(
      [
        block("{nope"),
        block('{"kind":"section","section":"Log","append":"x","reason":"r"}'),
        block('{"kind":"section","section":"Notes","text":"a","append":"b","reason":"r"}'),
        block('{"kind":"section","section":"Notes","text":"a\\n## B","reason":"r"}'),
        block('{"kind":"fields","set":{},"reason":"r"}'),
        block('{"kind":"fields","set":{"severity":4},"reason":"r","extra":1}'),
        block('{"kind":"fields","set":{"status":"open"},"reason":"r"}'),
        block(
          '{"kind":"new-item","title":"t","type":"decision","severity":1,"area":"x","problem":"p","evidence":"e","expected":"x","reason":"r"}',
        ),
      ].join("\n"),
    );
    expect(blocks).toHaveLength(8);
    expect(blocks.every((b) => b.payload === null && b.error)).toBe(true);
    expect(blocks[0]!.error).toContain("not JSON");
  });

  it("ignores an unclosed block and other fences, also one that mentions tc-proposal", () => {
    const reply = [
      `${FENCE}json`,
      '{"kind":"fields","set":{"effort":"S"},"reason":"r"}',
      FENCE,
      `${FENCE}markdown`,
      block('{"kind":"fields","set":{"effort":"S"},"reason":"r"}').replace(/`/g, "~"),
      FENCE,
      `${FENCE}tc-proposal`,
      '{"kind":"fields","set":{"effort":"S"},"reason":"r"}',
    ].join("\n");
    expect(extractProposals(reply)).toEqual([]);
  });

  it("a longer closing fence closes; a shorter one does not", () => {
    const longer = `${FENCE}\`tc-proposal\n{"kind":"fields","set":{"effort":"S"},"reason":"r"}\n${FENCE}\`\``;
    expect(extractProposals(longer)).toHaveLength(1);
    const shorter = `${FENCE}\`tc-proposal\n{"kind":"fields","set":{"effort":"S"},"reason":"r"}\n${FENCE}`;
    expect(extractProposals(shorter)).toEqual([]);
  });

  it("a heading line inside a fenced block of a section text is code, not a heading", () => {
    const text = "Run:\n\n" + FENCE + "sh\n# a comment\n## code\n" + FENCE + "\n\n~~~\n# x\n~~~";
    const [ok] = extractProposals(
      block(JSON.stringify({ kind: "section", section: "Approach", text, reason: "r" })),
    );
    expect(ok!.error).toBeNull();
    expect(sectionTextHeading("a\n## B")).toBe("## B");
    expect(sectionTextHeading("a\n### B\n#tag")).toBeNull();
  });

  it("handles CRLF replies", () => {
    expect(
      extractProposals(block('{"kind":"fields","set":{"effort":"M"},"reason":"r"}').replace(/\n/g, "\r\n")),
    ).toHaveLength(1);
  });

  it("compares section texts as the tool stores them", () => {
    expect(sameSectionText("a\r\nb\n\n", "\na\nb")).toBe(true);
    expect(sameSectionText(null, "")).toBe(true);
    expect(sameSectionText("a", "b")).toBe(false);
  });
});

describe("diff and append", () => {
  it("marks kept, removed and added lines", () => {
    expect(lineDiff("a\nb\nc", "a\nx\nc")).toEqual([
      { kind: "same", text: "a" },
      { kind: "removed", text: "b" },
      { kind: "added", text: "x" },
      { kind: "same", text: "c" },
    ]);
    expect(lineDiff("", "new")).toEqual([{ kind: "added", text: "new" }]);
  });

  it("joins an append like the backlog tool", () => {
    expect(appendedText("", "- a")).toBe("- a");
    expect(appendedText("- a", "- b")).toBe("- a\n- b");
    expect(appendedText("- a\n  more", "- b")).toBe("- a\n  more\n- b");
    expect(appendedText("Para.", "- b")).toBe("Para.\n\n- b");
    expect(appendedText("- a", "Para.")).toBe("- a\n\nPara.");
  });
});

describe("attachment names", () => {
  it("mirrors the tool's rule", () => {
    for (const bad of [
      "",
      "a/b",
      "a\\b",
      "x.",
      "x ",
      ".x",
      "CON",
      "con.txt",
      "COM1.log",
      "a:b",
      "a\tb",
      "x".repeat(121),
      " a",
    ]) {
      expect(attachmentNameProblem(bad), bad).not.toBeNull();
    }
    for (const good of ["shot.png", "snímek – voilà.png", "README", "a (2).txt", "CONSOLE.txt"]) {
      expect(attachmentNameProblem(good), good).toBeNull();
    }
    expect(attachmentNameProblem("é.txt")).toContain("normal form");
  });

  it("names a pasted image and tells images from other files", () => {
    expect(pastedImageName("image/png", new Date(2026, 10, 29, 9, 5, 7))).toBe(
      "pasted-20261129-090507000.png",
    );
    expect(pastedImageName("image/jpeg", new Date(2026, 0, 2, 3, 4, 5, 42))).toBe(
      "pasted-20260102-030405042.jpg",
    );
    expect(attachmentKind("A.PNG")).toBe("image");
    expect(attachmentKind("x.svg")).toBe("file");
    expect(attachmentKind("noext")).toBe("file");
  });
});
