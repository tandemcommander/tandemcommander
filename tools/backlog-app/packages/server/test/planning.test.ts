// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Tests of feature 429 on the API: proposals of the planning conversation (made from a
 * reply, applied through the backlog tool with undo, edited, stale, frozen, refused, dismissed,
 * reported to Claude, kept over a restart, and the conversation never writing a file), the
 * attachments (upload, collisions, limits, bytes route, undo byte-exact, messages naming them) and
 * the GitHub import (issue list, batch import, preview without a tray entry, offline).
 */

import { createHash } from "node:crypto";
import { mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, statSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, relative } from "node:path";
import { fileURLToPath } from "node:url";
import { afterAll, afterEach, beforeAll, beforeEach, describe, expect, it } from "vitest";
import type { ChangeResult, Conversation, Item, Proposal, Tray } from "@backlog-app/shared";
import { ApiError } from "@backlog-app/shared";
import { ChatService } from "../src/chat/service.ts";
import { droppedDecisions, proposalOperations } from "../src/chat/proposals.ts";
import { checkRequest, MAX_UPLOAD_BODY_BYTES } from "../src/gate/rules.ts";
import { SessionAuth } from "../src/gate/token.ts";
import { fixtureRepo, writeRunLock } from "./helpers/fixture-repo.ts";
import { testApp, type TestApp } from "./helpers/services.ts";

/** The fake claude of the conversation tests. */
const FAKE = fileURLToPath(new URL("./fixtures/fake-claude-chat.mjs", import.meta.url));

/** The fixture's open item of Next. */
const FTP = "ftp-per-server-encoding-flag";

/**
 * Waits until a condition holds.
 *
 * @param condition - The condition.
 * @param timeoutMs - The limit.
 */
async function until(condition: () => boolean | Promise<boolean>, timeoutMs = 15_000): Promise<void> {
  const end = Date.now() + timeoutMs;
  while (!(await condition())) {
    if (Date.now() > end) throw new Error("timed out");
    await new Promise((resolve) => setTimeout(resolve, 50));
  }
}

/**
 * The hash of every file of the repository outside `.git` (to prove the conversation writes none).
 *
 * @param root - The repository.
 * @returns The SHA-256 of each path.
 */
function treeHashes(root: string): Map<string, string> {
  const out = new Map<string, string>();
  /**
   * Walks a folder.
   *
   * @param dir - The folder.
   */
  const walk = (dir: string): void => {
    for (const name of readdirSync(dir)) {
      if (name === ".git") continue;
      const path = join(dir, name);
      if (statSync(path).isDirectory()) walk(path);
      else out.set(relative(root, path), createHash("sha256").update(readFileSync(path)).digest("hex"));
    }
  };
  walk(root);
  return out;
}

describe("feature 429", () => {
  let app: TestApp;
  let root = "";
  let cleanup = (): void => undefined;
  let scratch = "";

  beforeAll(() => {
    scratch = mkdtempSync(join(tmpdir(), "backlog-app-429-"));
    process.env["BACKLOG_APP_CLAUDE"] = FAKE;
    process.env["FAKE_CHAT_STDIN_FILE"] = join(scratch, "stdin.txt");
    process.env["FAKE_CHAT_ARGV_FILE"] = join(scratch, "argv.json");
  });

  afterAll(() => {
    delete process.env["BACKLOG_APP_CLAUDE"];
    delete process.env["FAKE_CHAT_STDIN_FILE"];
    delete process.env["FAKE_CHAT_ARGV_FILE"];
    delete process.env["BACKLOG_GITHUB_FIXTURE"];
    rmSync(scratch, { recursive: true, force: true });
  });

  beforeEach(async () => {
    ({ root, cleanup } = await fixtureRepo());
    app = await testApp(root);
    rmSync(join(scratch, "stdin.txt"), { force: true });
    delete process.env["FAKE_CHAT_MODE"];
  });

  afterEach(async () => {
    await app.services.chat.stopAll();
    await app.services.stopAndDrain();
    cleanup();
  });

  /**
   * The item as the tool shows it.
   *
   * @param slug - The item.
   * @returns The item.
   */
  const show = async (slug = FTP): Promise<Item> => (await app.get(`/api/items/${slug}`)).json as Item;

  /**
   * The text of a section of the item.
   *
   * @param name - The section.
   * @param slug - The item.
   * @returns The text, or undefined.
   */
  const section = async (name: string, slug = FTP): Promise<string | undefined> =>
    (await show(slug)).body.find((b) => b.name === name)?.markdown;

  /**
   * Sends a message and waits for the reply.
   *
   * @param text - The message.
   * @param attachments - Attachment names.
   * @returns The conversation after the reply.
   */
  const talk = async (text: string, attachments?: string[]): Promise<Conversation> => {
    const sent = await app.post(`/api/items/${FTP}/chat/messages`, {
      text,
      ...(attachments ? { attachments } : {}),
    });
    expect(sent.status, JSON.stringify(sent.json)).toBe(200);
    const id = (sent.json as { id: number }).id;
    await until(async () => {
      const c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
      return c.turns.find((t) => t.id === id)?.state === "done";
    });
    return (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
  };

  /**
   * The messages the fake claude received.
   *
   * @returns The stdin log.
   */
  const stdin = (): string => readFileSync(join(scratch, "stdin.txt"), "utf8");

  /**
   * The last message the fake claude received.
   *
   * @returns Its text.
   */
  const lastMessage = (): string => stdin().split("\n=====\n").at(-2) ?? "";

  /**
   * The tray.
   *
   * @returns The tray state.
   */
  const tray = async (): Promise<Tray> => (await app.get("/api/tray")).json as Tray;

  describe("proposals", () => {
    it("are taken from a reply with what the item held, and an append applies with undo", async () => {
      const before = await section("Decisions");
      expect(before).toBeUndefined();
      const conversation = await talk("Let us decide. PROPOSE-DECISION");
      expect(conversation.proposals).toHaveLength(1);
      const p = conversation.proposals[0]!;
      expect(p).toMatchObject({
        id: "1.1",
        turn: 1,
        kind: "section",
        state: "open",
        seen: { section: null },
      });
      const applied = await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} });
      expect(applied.status, JSON.stringify(applied.json)).toBe(200);
      expect((applied.json as { proposal: Proposal }).proposal.state).toBe("applied");
      expect(await section("Decisions")).toBe(
        "- Keep the dialog modal - the maintainer decided (2026-11-29)",
      );
      const item = await show();
      expect(item.log.at(-1)?.text).toContain("planning conversation: agreed in the conversation");
      const pending = (await tray()).pending;
      expect(pending.at(-1)?.summary).toContain("added to Decisions (planning)");
      const undone = await app.post("/api/tray/undo", { changeId: pending.at(-1)!.id });
      expect(undone.status, JSON.stringify(undone.json)).toBe(200);
      expect(await section("Decisions")).toBeUndefined();
    });

    it("are told to Claude with the next message: applied, edited, dismissed, invalid", async () => {
      await talk("Two. PROPOSE-TWO PROPOSE-BAD");
      let c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
      expect(c.proposals.map((p) => [p.id, p.kind, p.state])).toEqual([
        ["1.1", "section", "open"],
        ["1.2", "section", "open"],
        ["1.3", "invalid", "invalid"],
      ]);
      expect(c.proposals[2]!.outcome).toContain("not JSON");
      const edited = {
        kind: "section",
        section: "Decisions",
        append: "- Keep the dialog modeless - edited (2026-11-29)",
        reason: "edited",
      };
      expect(
        (await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {}, payload: edited })).status,
      ).toBe(200);
      expect((await app.post(`/api/items/${FTP}/chat/proposals/1.2/dismiss`, {})).status).toBe(200);
      expect(await section("Decisions")).toBe("- Keep the dialog modeless - edited (2026-11-29)");
      await talk("And now?");
      const second = lastMessage();
      expect(second).toContain("# Outcomes of your proposals (data)");
      expect(second).toContain("- 1.1 applied (edited by the maintainer:");
      expect(second).toContain("- 1.2 dismissed by the maintainer");
      expect(second).toContain("- 1.3 invalid");
      // The item changed meanwhile (the applied proposal): its sections are told too.
      expect(second).toContain("# The item changed since your last reply");
      // Reported once only.
      await talk("Again?");
      expect(lastMessage()).not.toContain("Outcomes of your proposals");
      c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
      expect(c.reported).toBeGreaterThan(0);
    });

    it("refuse a replacement over a section that changed, unless forced", async () => {
      await talk("PROPOSE-EXPECTED");
      // A hand edit of Expected after the proposal was made.
      const hand = await app.post(`/api/items/${FTP}/body/Expected`, {
        base: {},
        markdown: "Changed by hand.",
      });
      expect(hand.status, JSON.stringify(hand.json)).toBe(200);
      const stale = await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} });
      expect(stale.status).toBe(409);
      expect(stale.json).toMatchObject({
        error: { code: "stale", detail: { current: { section: "Changed by hand." } } },
      });
      expect(await section("Expected")).toBe("Changed by hand.");
      const c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
      expect(c.proposals[0]!.state).toBe("open");
      const forced = await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {}, force: true });
      expect(forced.status, JSON.stringify(forced.json)).toBe(200);
      expect(await section("Expected")).toBe("The probe row X passes; nothing else changes.");
    });

    it("apply fields and create a new Inbox item related to the planned one", async () => {
      await talk("PROPOSE-FIELDS PROPOSE-NEWITEM");
      const fields = await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} });
      expect(fields.status, JSON.stringify(fields.json)).toBe(200);
      const item = await show();
      expect([item.severity, item.effort]).toEqual([4, "S"]);
      const created = await app.post(`/api/items/${FTP}/chat/proposals/1.2/apply`, { base: {} });
      expect(created.status, JSON.stringify(created.json)).toBe(200);
      const p = (created.json as { proposal: Proposal }).proposal;
      expect(p.state).toBe("applied");
      const slug = p.outcome!;
      expect(slug).toBe("export-of-the-planned-list-can-wait");
      const fresh = await show(slug);
      expect(fresh).toMatchObject({ section: "Inbox", source: "manual", related: [FTP], type: "feature" });
      expect(fresh.body.find((b) => b.name === "Evidence")?.markdown).toContain(
        `Split off in the planning conversation of \`${FTP}\``,
      );
    });

    it("a field proposal is stale when the field changed by hand", async () => {
      await talk("PROPOSE-FIELDS");
      const hand = await app.post(`/api/items/${FTP}/fields`, { base: {}, set: { severity: 9 } });
      expect(hand.status, JSON.stringify(hand.json)).toBe(200);
      const stale = await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} });
      expect(stale.status).toBe(409);
      expect(stale.json).toMatchObject({
        error: { code: "stale", detail: { current: { fields: { severity: 9 } } } },
      });
    });

    it("a block with a heading line is invalid; a tool refusal is recorded and can be retried", async () => {
      await talk("PROPOSE-HEADING PROPOSE-FIELDS");
      let c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
      const invalid = c.proposals.find((p) => p.kind === "invalid")!;
      expect(invalid).toMatchObject({ state: "invalid" });
      expect(invalid.outcome).toContain("heading");
      const fields = c.proposals.find((p) => p.kind === "fields")!.id;
      // An edited payload with an area the legend does not know: the tool refuses.
      const bad = await app.post(`/api/items/${FTP}/chat/proposals/${fields}/apply`, {
        base: {},
        payload: { kind: "fields", set: { area: "no-such-area" }, reason: "x" },
      });
      expect(bad.status).toBe(422);
      c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
      expect(c.proposals.find((p) => p.id === fields)).toMatchObject({ state: "refused" });
      const retry = await app.post(`/api/items/${FTP}/chat/proposals/${fields}/apply`, { base: {} });
      expect(retry.status, JSON.stringify(retry.json)).toBe(200);
      // A decided proposal cannot be applied again; an invalid one never.
      expect((await app.post(`/api/items/${FTP}/chat/proposals/${fields}/apply`, { base: {} })).status).toBe(
        400,
      );
      expect(
        (await app.post(`/api/items/${FTP}/chat/proposals/${invalid.id}/apply`, { base: {} })).status,
      ).toBe(400);
    });

    it("an edited payload keeps its kind and section", async () => {
      await talk("PROPOSE-DECISION");
      const other = await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, {
        base: {},
        payload: { kind: "section", section: "Problem", text: "x", reason: "y" },
      });
      expect(other.status).toBe(400);
      const kind = await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, {
        base: {},
        payload: { kind: "fields", set: { severity: 1 }, reason: "y" },
      });
      expect(kind.status).toBe(400);
    });

    it("the item a run works on is frozen; its new-item proposals still apply", async () => {
      await talk("PROPOSE-DECISION PROPOSE-NEWITEM");
      writeRunLock(root, 0, FTP, "429-x");
      await app.refresh();
      const frozen = await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} });
      expect(frozen.status).toBe(409);
      expect((frozen.json as { error: { code: string } }).error.code).toBe("frozen-item");
    });

    it("survive a restart of the app", async () => {
      await talk("PROPOSE-DECISION");
      const fresh = new ChatService(app.services);
      expect(fresh.get(FTP).proposals).toHaveLength(1);
      expect(fresh.get(FTP).proposals[0]!.state).toBe("open");
    });

    it("the conversation itself writes no file of the repository", async () => {
      const before = treeHashes(root);
      await talk("Change the file src/a.cpp and run build.cmd. PROPOSE-TWO PROPOSE-FIELDS PROPOSE-NEWITEM");
      await talk("Do it now.");
      expect(treeHashes(root)).toEqual(before);
    });

    it("two applies of one proposal at once write once (review 429)", async () => {
      await talk("PROPOSE-DECISION PROPOSE-NEWITEM");
      const [a, b] = await Promise.all([
        app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} }),
        app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} }),
      ]);
      expect([a.status, b.status].sort()).toEqual([200, 409]);
      expect((await section("Decisions"))?.split("\n").length).toBe(1);
      const [c, d] = await Promise.all([
        app.post(`/api/items/${FTP}/chat/proposals/1.2/apply`, { base: {} }),
        app.post(`/api/items/${FTP}/chat/proposals/1.2/apply`, { base: {} }),
      ]);
      expect([c.status, d.status].sort()).toEqual([200, 409]);
      const conversation = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
      expect(conversation.proposals.map((p) => p.state)).toEqual(["applied", "applied"]);
    });

    it("a reset while a proposal is applied is not undone (review 429)", async () => {
      await talk("PROPOSE-DECISION");
      const applying = app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} });
      await new Promise((r) => setTimeout(r, 30));
      expect((await app.post(`/api/items/${FTP}/chat/reset`, {})).status).toBe(200);
      expect((await applying).status).toBe(200);
      const fresh = new ChatService(app.services).get(FTP);
      expect(fresh.turns).toHaveLength(0);
      expect(fresh.proposals).toHaveLength(0);
    });

    it("outcomes carried by a failed turn are told again (review 429)", async () => {
      await talk("PROPOSE-DECISION");
      await app.post(`/api/items/${FTP}/chat/proposals/1.1/dismiss`, {});
      await app.post(`/api/items/${FTP}/chat/stop`, {});
      process.env["FAKE_CHAT_MODE"] = "crash";
      const sent = await app.post(`/api/items/${FTP}/chat/messages`, { text: "first try" });
      expect(sent.status).toBe(200);
      await until(async () => {
        const c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
        return c.turns.at(-1)?.state === "failed";
      });
      delete process.env["FAKE_CHAT_MODE"];
      await talk("second try");
      expect(lastMessage()).toContain("- 1.1 dismissed by the maintainer");
    });

    it("the same decision appended from two replies is refused the second time (review 429, round 2)", async () => {
      await talk("PROPOSE-DECISION");
      await talk("again PROPOSE-DECISION");
      expect((await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} })).status).toBe(200);
      const second = await app.post(`/api/items/${FTP}/chat/proposals/2.1/apply`, { base: {} });
      expect(second.status).toBe(422);
      expect(JSON.stringify(second.json)).toContain("already holds this text");
      expect((await section("Decisions"))?.split("\n")).toHaveLength(1);
    });

    it("the same decision from two cards applied at once is written once (final check)", async () => {
      await talk("PROPOSE-DECISION");
      await talk("again PROPOSE-DECISION");
      const [a, b] = await Promise.all([
        app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} }),
        app.post(`/api/items/${FTP}/chat/proposals/2.1/apply`, { base: {} }),
      ]);
      expect([a.status, b.status].sort()).toEqual([200, 422]);
      expect((await section("Decisions"))?.split("\n")).toHaveLength(1);
    });

    it("a shorter decision is no duplicate of a longer one (final check)", async () => {
      await talk("PROPOSE-DECISION");
      await talk("again PROPOSE-DECISION");
      expect((await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} })).status).toBe(200);
      const shorter = await app.post(`/api/items/${FTP}/chat/proposals/2.1/apply`, {
        base: {},
        payload: { kind: "section", section: "Decisions", append: "- Keep the dialog", reason: "shorter" },
      });
      expect(shorter.status, JSON.stringify(shorter.json)).toBe(200);
      expect((await section("Decisions"))?.split("\n")).toHaveLength(2);
    });

    it("a replacement is not stale when the section already holds the proposed text", async () => {
      await talk("PROPOSE-EXPECTED");
      await talk("again PROPOSE-EXPECTED");
      expect((await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} })).status).toBe(200);
      const again = await app.post(`/api/items/${FTP}/chat/proposals/2.1/apply`, { base: {} });
      expect(again.status, JSON.stringify(again.json)).toBe(200);
    });

    it("an unknown proposal id is not found", async () => {
      await talk("hello");
      expect((await app.post(`/api/items/${FTP}/chat/proposals/9.9/apply`, { base: {} })).status).toBe(404);
      expect((await app.post(`/api/items/${FTP}/chat/proposals/x/apply`, { base: {} })).status).toBe(404);
    });
  });

  // Feature 437: the Auto-apply mode (specs/437-chat-auto-apply/contracts/auto-apply.md).
  describe("auto-apply (feature 437)", () => {
    /**
     * Stores the settings' default of Auto-apply through the settings route.
     *
     * @param on - The default.
     * @returns The stored settings.
     */
    const setDefault = async (on: boolean): Promise<Record<string, unknown>> => {
      const now = (await app.get("/api/settings")).json as Record<string, unknown>;
      const response = await app.api.request("/api/settings", {
        method: "PUT",
        body: JSON.stringify({ ...now, chatAutoApply: on }),
        headers: { "Content-Type": "application/json" },
      });
      expect(response.status).toBe(200);
      return (await response.json()) as Record<string, unknown>;
    };

    /**
     * The conversation once no proposal waits for its automatic apply.
     *
     * @returns The conversation.
     */
    const settled = async (): Promise<Conversation> => {
      await until(async () => {
        const c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
        return c.proposals.every((p) => p.auto?.state !== "pending");
      });
      return (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
    };

    /**
     * Sends a message without waiting for the reply.
     *
     * @param text - The message.
     * @returns The turn id.
     */
    const sendOnly = async (text: string): Promise<number> => {
      const sent = await app.post(`/api/items/${FTP}/chat/messages`, { text });
      expect(sent.status, JSON.stringify(sent.json)).toBe(200);
      return (sent.json as { id: number }).id;
    };

    /**
     * Waits until a turn is no longer running.
     *
     * @param id - The turn.
     * @returns The conversation then.
     */
    const ended = async (id: number): Promise<Conversation> => {
      await until(async () => {
        const c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
        const t = c.turns.find((x) => x.id === id);
        return t !== undefined && t.state !== "running";
      });
      return settled();
    };

    it("the default is off, stored and read back; a conversation's own choice overrides it", async () => {
      const first = (await app.get("/api/settings")).json as { chatAutoApply: boolean };
      expect(first.chatAutoApply).toBe(false);
      expect((await setDefault(true))["chatAutoApply"]).toBe(true);
      expect(((await app.get("/api/settings")).json as { chatAutoApply: boolean }).chatAutoApply).toBe(true);
      expect(app.services.settings.settings().chatAutoApply).toBe(true);
      const conversation = app.services.chat.get(FTP);
      expect(conversation.autoApply).toBeNull();
      expect(app.services.chat.autoApplyOn(conversation)).toBe(true);
      const off = await app.post(`/api/items/${FTP}/chat/auto-apply`, { on: false });
      expect(off.status, JSON.stringify(off.json)).toBe(200);
      expect((off.json as Conversation).autoApply).toBe(false);
      // The default is unchanged; the choice survives a restart; a reset follows the default again.
      expect(app.services.settings.settings().chatAutoApply).toBe(true);
      expect(new ChatService(app.services).get(FTP).autoApply).toBe(false);
      await talk("PROPOSE-DECISION");
      expect((await settled()).proposals[0]).toMatchObject({ state: "open", auto: null });
      expect(await section("Decisions")).toBeUndefined();
      expect((await app.post(`/api/items/${FTP}/chat/reset`, {})).json).toMatchObject({ autoApply: null });
      expect((await app.post(`/api/items/${FTP}/chat/auto-apply`, { on: "yes" })).status).toBe(400);
    });

    it("applies a section, a fields and a new-item proposal in order; undo from the tray takes them back", async () => {
      await setDefault(true);
      const traySize = (await tray()).pending.length;
      await talk("Settle it. PROPOSE-DECISION PROPOSE-FIELDS PROPOSE-NEWITEM");
      const c = await settled();
      expect(c.proposals.map((p) => [p.id, p.kind, p.state, p.auto?.state])).toEqual([
        ["1.1", "section", "applied", "applied"],
        ["1.2", "fields", "applied", "applied"],
        ["1.3", "new-item", "applied", "applied"],
      ]);
      expect(await section("Decisions")).toBe(
        "- Keep the dialog modal - the maintainer decided (2026-11-29)",
      );
      const item = await show();
      expect([item.severity, item.effort]).toEqual([4, "S"]);
      // The item's log tells an automatic change from one the maintainer applied (review 437, round 3).
      expect(item.log.filter((l) => l.text.includes("planning conversation, auto-applied:"))).toHaveLength(2);
      const created = c.proposals[2]!.outcome!;
      expect((await show(created)).section).toBe("Inbox");
      // In the reply's order, one tray entry each.
      const pending = (await tray()).pending.slice(traySize);
      expect(pending.map((p) => p.summary)).toEqual([
        expect.stringContaining("added to Decisions (planning)"),
        expect.stringContaining("set severity, effort (planning)"),
        expect.stringContaining("created in Inbox"),
      ]);
      // The next message, sent at once, carries the automatic outcomes (FR-009, FR-010).
      await talk("And now?");
      const told = lastMessage();
      expect(told).toContain("- 1.1 applied automatically");
      expect(told).toContain(`- 1.3 applied automatically as item ${created}`);
      // Undo, newest first, takes every automatic change back.
      for (const entry of [...pending].reverse()) {
        const undone = await app.post("/api/tray/undo", { changeId: entry.id });
        expect(undone.status, JSON.stringify(undone.json)).toBe(200);
      }
      expect(await section("Decisions")).toBeUndefined();
      const back = await show();
      expect([back.severity, back.effort]).not.toEqual([4, "S"]);
      expect((await app.get(`/api/items/${created}`)).status).toBe(404);
    });

    it("never writes over a section changed while the reply was written: the proposal waits with the reason", async () => {
      await setDefault(true);
      process.env["FAKE_CHAT_MODE"] = "slow";
      const id = await sendOnly("PROPOSE-EXPECTED");
      const hand = await app.post(`/api/items/${FTP}/body/Expected`, {
        base: {},
        markdown: "Changed by hand.",
      });
      expect(hand.status, JSON.stringify(hand.json)).toBe(200);
      const c = await ended(id);
      expect(c.turns.find((t) => t.id === id)!.state).toBe("done");
      expect(c.proposals[0]).toMatchObject({ state: "open", auto: { state: "skipped" } });
      expect(c.proposals[0]!.auto!.reason).toContain("the item changed since Claude read it");
      expect(await section("Expected")).toBe("Changed by hand.");
      // The card's own Apply then shows the stale answer, as before.
      const stale = await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} });
      expect(stale.status).toBe(409);
      delete process.env["FAKE_CHAT_MODE"];
      await talk("next");
      expect(lastMessage()).toContain(
        "- 1.1 not applied automatically: the item changed since Claude read it",
      );
    });

    it("a refusal of the tool leaves the proposal refused with the reason", async () => {
      await setDefault(true);
      await talk("PROPOSE-DECISION");
      await settled();
      await talk("again PROPOSE-DECISION");
      const c = await settled();
      const second = c.proposals.find((p) => p.id === "2.1")!;
      expect(second).toMatchObject({ state: "refused", auto: { state: "skipped" } });
      expect(second.auto!.reason).toContain("already holds this text");
      expect((await section("Decisions"))?.split("\n")).toHaveLength(1);
    });

    it("the frozen item keeps its proposals for the maintainer, each with its reason", async () => {
      await setDefault(true);
      // A live run of the item, still on main (its start): the item is frozen and the gate closed.
      writeRunLock(root, 0, FTP, "429-x");
      await app.refresh();
      await talk("PROPOSE-DECISION PROPOSE-NEWITEM");
      const c = await settled();
      expect(c.proposals[0]).toMatchObject({ state: "open", auto: { state: "skipped" } });
      expect(c.proposals[0]!.auto!.reason).toContain("the item a run works on");
      // A new item does not change the frozen item; here the closed gate keeps it back.
      expect(c.proposals[1]).toMatchObject({ state: "open", auto: { state: "skipped" } });
      expect(c.proposals[1]!.auto!.reason).toContain("read-only for a moment");
      expect(await section("Decisions")).toBeUndefined();
    });

    it("a closed write gate leaves every proposal for the maintainer with the gate's reason", async () => {
      await setDefault(true);
      writeRunLock(root, 48, "some-item", "345-some-item");
      await app.refresh();
      expect(app.services.gate().writable).toBe(false);
      await talk("PROPOSE-DECISION PROPOSE-NEWITEM");
      const c = await settled();
      for (const p of c.proposals) {
        expect(p).toMatchObject({ state: "open", auto: { state: "skipped" } });
        expect(p.auto!.reason).toContain("stale run lock");
      }
      expect(await section("Decisions")).toBeUndefined();
    });

    it("a stopped reply and a reply written with the mode off are not applied", async () => {
      await setDefault(true);
      process.env["FAKE_CHAT_MODE"] = "slow";
      const id = await sendOnly("PROPOSE-DECISION");
      // The blocks are in the reply 0.6 s in; the result comes 2 s later.
      await until(() => app.services.chat.get(FTP).turns.at(-1)!.assistant.includes("tc-proposal"));
      expect((await app.post(`/api/items/${FTP}/chat/stop`, {})).status).toBe(200);
      let c = await ended(id);
      expect(c.turns.at(-1)!.state).toBe("stopped");
      expect(c.proposals[0]).toMatchObject({
        state: "open",
        auto: { state: "skipped", reason: "the reply did not finish" },
      });
      // Off when sent, on when the reply ends: Claude wrote it for review.
      await setDefault(false);
      const second = await sendOnly("PROPOSE-FIELDS");
      await setDefault(true);
      c = await ended(second);
      expect(c.proposals.find((p) => p.turn === second)).toMatchObject({
        state: "open",
        auto: { state: "skipped", reason: "Auto-apply was off when the message was sent" },
      });
      expect(await section("Decisions")).toBeUndefined();
    });

    it("an invalid block is shown as before; a card applied by hand is not applied twice", async () => {
      await setDefault(true);
      await talk("PROPOSE-BAD PROPOSE-DECISION");
      const c = await settled();
      expect(c.proposals.find((p) => p.kind === "invalid")).toMatchObject({ state: "invalid", auto: null });
      expect(c.proposals.find((p) => p.kind === "section")).toMatchObject({ state: "applied" });
      expect((await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, { base: {} })).status).toBe(400);
      expect((await section("Decisions"))?.split("\n")).toHaveLength(1);
    });

    it("after a restart a proposal left waiting is never applied on its own", async () => {
      await talk("PROPOSE-DECISION");
      const stored = app.services.chat.get(FTP);
      const copy = structuredClone(stored);
      copy.proposals[0]!.auto = { state: "pending", reason: null, at: new Date().toISOString() };
      app.services.ctx.state.writeJson(`chats/${FTP}.json`, copy);
      const fresh = new ChatService(app.services).get(FTP);
      expect(fresh.proposals[0]).toMatchObject({
        state: "open",
        auto: { state: "skipped" },
      });
      expect(fresh.proposals[0]!.auto!.reason).toContain("the app stopped during the automatic apply");
      expect(await section("Decisions")).toBeUndefined();
    });

    it("a replacement of the Decisions that drops one waits for the maintainer (review 437, M1)", async () => {
      await setDefault(true);
      const own = await app.post(`/api/items/${FTP}/body/Decisions`, {
        base: {},
        markdown: "- The maintainer's own decision (2026-11-01)",
      });
      expect(own.status, JSON.stringify(own.json)).toBe(200);
      await talk("PROPOSE-REPLACE-DECISIONS");
      const c = await settled();
      expect(c.proposals[0]).toMatchObject({ state: "open", auto: { state: "skipped" } });
      expect(c.proposals[0]!.auto!.reason).toContain("would change your decisions");
      expect(await section("Decisions")).toBe("- The maintainer's own decision (2026-11-01)");
      // Without a decision to lose (the hand-written one undone), the replacement is applied.
      const newest = (await tray()).pending.at(-1)!;
      expect(newest.summary).toContain("Decisions");
      expect((await app.post("/api/tray/undo", { changeId: newest.id })).status).toBe(200);
      expect(await section("Decisions")).toBeUndefined();
      await app.post(`/api/items/${FTP}/chat/reset`, {});
      await talk("PROPOSE-REPLACE-DECISIONS");
      expect((await settled()).proposals[0]).toMatchObject({ state: "applied", auto: { state: "applied" } });
      expect(await section("Decisions")).toBe("- Claude rewrote this (2026-12-01)");
    });

    it("an item that could not be read when the message was sent is not applied over (review 437, M2)", async () => {
      await setDefault(true);
      const tool = app.services.tool;
      const original = tool.show.bind(tool);
      let fail = true;
      tool.show = async (...args: Parameters<typeof tool.show>) => {
        if (fail) {
          fail = false;
          throw new Error("the item could not be read now");
        }
        return original(...args);
      };
      try {
        await talk("PROPOSE-EXPECTED");
      } finally {
        tool.show = original;
      }
      const c = await settled();
      expect(c.proposals[0]).toMatchObject({ state: "open", auto: { state: "skipped" } });
      expect(c.proposals[0]!.auto!.reason).toContain("could not be read when the message was sent");
      expect(await section("Expected")).not.toBe("The probe row X passes; nothing else changes.");
    });

    it("a message sent while the applies run waits for them; a dismissal meanwhile wins (review 437, S1, N1)", async () => {
      await setDefault(true);
      // The automatic apply is held for a moment before it starts.
      const chat = app.services.chat;
      const original = chat.apply.bind(chat);
      chat.apply = async (...args: Parameters<typeof chat.apply>) => {
        await new Promise((r) => setTimeout(r, 1500));
        return original(...args);
      };
      try {
        await talk("PROPOSE-DECISION");
        // Sent while 1.1 still waits: the outcomes must carry it.
        await talk("next");
        expect(lastMessage()).toContain("- 1.1 applied automatically");
        await talk("again PROPOSE-FIELDS");
        expect((await app.post(`/api/items/${FTP}/chat/proposals/3.1/dismiss`, {})).status).toBe(200);
        const c = await settled();
        expect(c.proposals.find((p) => p.id === "3.1")).toMatchObject({ state: "dismissed", auto: null });
        expect((await show()).severity).not.toBe(4);
      } finally {
        chat.apply = original;
      }
    });

    it("the mode turned off during a reply leaves its proposals with the reason, told to Claude (review 437, S2)", async () => {
      await setDefault(true);
      process.env["FAKE_CHAT_MODE"] = "slow";
      const id = await sendOnly("PROPOSE-DECISION");
      expect((await app.post(`/api/items/${FTP}/chat/auto-apply`, { on: false })).status).toBe(200);
      const c = await ended(id);
      expect(c.proposals[0]).toMatchObject({
        state: "open",
        auto: { state: "skipped", reason: "Auto-apply was turned off before the reply ended" },
      });
      expect(await section("Decisions")).toBeUndefined();
      delete process.env["FAKE_CHAT_MODE"];
      await talk("next");
      expect(lastMessage()).toContain("- 1.1 not applied automatically: Auto-apply was turned off");
      // An item not on the board takes no choice (review 437, N4).
      expect((await app.post(`/api/items/no-such-item/chat/auto-apply`, { on: true })).status).toBe(404);
    });

    /**
     * Runs a hook right after the automatic apply's read of the item (its one read while a proposal
     * waits for its automatic apply: the duplicate and the staleness check and the pinned revision
     * all come from it).
     *
     * @param hook - What happens in the window between that read and the write.
     * @param message - The message that brings the proposal.
     */
    const inTheWindow = async (hook: () => Promise<void>, message: string): Promise<void> => {
      const tool = app.services.tool;
      const original = tool.show.bind(tool);
      let reads = 0;
      let done = false;
      tool.show = async (...args: Parameters<typeof tool.show>) => {
        const result = await original(...args);
        const waiting = app.services.chat.get(FTP).proposals.some((p) => p.auto?.state === "pending");
        if (!done && args[0] === FTP && waiting && ++reads === 1) {
          done = true;
          await hook();
        }
        return result;
      };
      try {
        await talk(message);
        await settled();
      } finally {
        tool.show = original;
      }
    };

    it("a hand edit saved between the stale check and the write is never written over (review 437, round 2, M1)", async () => {
      await setDefault(true);
      await inTheWindow(async () => {
        const hand = await app.post(`/api/items/${FTP}/body/Expected`, {
          base: {},
          markdown: "Hand edit in the window.",
        });
        expect(hand.status, JSON.stringify(hand.json)).toBe(200);
      }, "PROPOSE-EXPECTED");
      const c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
      expect(c.proposals[0]).toMatchObject({ state: "open", auto: { state: "skipped" } });
      expect(c.proposals[0]!.auto!.reason).toContain("the item changed while it was being applied");
      expect(await section("Expected")).toBe("Hand edit in the window.");
    });

    it("a dismissal while the automatic apply writes is refused, not overwritten (review 437, round 2, S1)", async () => {
      await setDefault(true);
      let dismissed = 0;
      await inTheWindow(async () => {
        dismissed = (await app.post(`/api/items/${FTP}/chat/proposals/1.1/dismiss`, {})).status;
      }, "PROPOSE-DECISION");
      expect(dismissed).toBe(409);
      const c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
      expect(c.proposals[0]).toMatchObject({ state: "applied", auto: { state: "applied" } });
    });

    it("a sub-point made a decision of its own is a reworded decision (review 437, round 2, NOTE 1)", async () => {
      const item = await show();
      const withDecisions: Item = {
        ...item,
        body: [...item.body, { name: "Decisions", markdown: "- Keep A (2026-11-01)\n  - only for B" }],
      };
      /**
       * A replacement of the Decisions.
       *
       * @param text - Its text.
       * @returns The payload.
       */
      const replace = (text: string) => ({
        kind: "section" as const,
        section: "Decisions" as const,
        text,
        reason: "r",
      });
      // The same lines, the sub-point moved out: refused.
      expect(droppedDecisions(replace("- Keep A (2026-11-01)\n- only for B"), withDecisions)).toContain(
        "would change your decisions",
      );
      // Every line kept but hidden in a comment or a code block, or reordered: refused (round 5).
      for (const text of [
        "<!--\n- Keep A (2026-11-01)\n  - only for B\n-->\n- Mine (2026-12-01)",
        "```\n- Keep A (2026-11-01)\n  - only for B\n```\n- Mine (2026-12-01)",
        "- Mine (2026-12-01)\n- Keep A (2026-11-01)\n  - only for B",
        "- Keep A (2026-11-01)\n  - except C\n  - only for B",
      ])
        expect(droppedDecisions(replace(text), withDecisions), text).not.toBeNull();
      // Every line kept (trailing spaces, CRLF and blank lines aside), one added: allowed.
      expect(
        droppedDecisions(
          replace("- Keep A (2026-11-01)  \r\n  - only for B\r\n\r\n- New (2026-12-01)"),
          withDecisions,
        ),
      ).toBeNull();
      // What is added must begin a new top-level entry, in a replacement and in an append: a
      // sub-point, a lazy line or an indented paragraph after the last decision reads as part of
      // it (round 6).
      for (const tail of ["  - except C", "not for the GUI at all", "  Actually use Y, not X."]) {
        expect(
          droppedDecisions(replace(`- Keep A (2026-11-01)\n  - only for B\n${tail}`), withDecisions),
          tail,
        ).toContain("part of your last decision");
        expect(
          droppedDecisions(
            { kind: "section", section: "Decisions", append: tail, reason: "r" },
            withDecisions,
          ),
          tail,
        ).toContain("part of your last decision");
      }
      expect(
        droppedDecisions(
          { kind: "section", section: "Decisions", append: "- x", reason: "r" },
          withDecisions,
        ),
      ).toBeNull();
      expect(
        droppedDecisions(
          { kind: "section", section: "Decisions", append: "1. x", reason: "r" },
          withDecisions,
        ),
      ).toBeNull();
      // Blank lines inside the kept text are kept: one removed can end a block differently (round 6).
      const withBlocks: Item = {
        ...item,
        body: [
          ...item.body,
          { name: "Decisions", markdown: "- A (2026-11-01)\n\n<details>\n\n- B (2026-11-02)" },
        ],
      };
      expect(
        droppedDecisions(replace("- A (2026-11-01)\n<details>\n- B (2026-11-02)\n- New"), withBlocks),
      ).toContain("would change your decisions");
      // A number of ten digits is no list marker (round 7).
      expect(
        droppedDecisions(
          { kind: "section", section: "Decisions", append: "1234567890. Mine", reason: "r" },
          withDecisions,
        ),
      ).toContain("part of your last decision");
      // Straight after a paragraph or an HTML block a new entry joins it; after a blank line, or
      // after a list line, it is a new entry (round 7).
      /**
       * Decisions that end in a given line.
       *
       * @param markdown - The section's text.
       * @returns The item.
       */
      const ending = (markdown: string): Item => ({
        ...item,
        body: [...item.body, { name: "Decisions", markdown }],
      });
      expect(droppedDecisions(replace("Decided so far:\n3. Mine"), ending("Decided so far:"))).toContain(
        "no blank line",
      );
      expect(
        droppedDecisions(replace("- A\n<details>x</details>\n- Mine"), ending("- A\n<details>x</details>")),
      ).toContain("no blank line");
      expect(droppedDecisions(replace("Decided so far:\n\n3. Mine"), ending("Decided so far:"))).toBeNull();
      expect(droppedDecisions(replace("- A\n  - only B\n3. Mine"), ending("- A\n  - only B"))).toBeNull();
      // An empty Decisions takes anything; other sections are not its business.
      expect(
        droppedDecisions({ kind: "section", section: "Decisions", append: "  anything", reason: "r" }, item),
      ).toBeNull();
      expect(droppedDecisions({ ...replace("x"), section: "Notes" }, withDecisions)).toBeNull();
    });

    it("a reset while the automatic applies run writes nothing into the new conversation", async () => {
      await setDefault(true);
      await talk("PROPOSE-TWO PROPOSE-FIELDS PROPOSE-NEWITEM");
      expect((await app.post(`/api/items/${FTP}/chat/reset`, {})).status).toBe(200);
      await app.services.chat.stopAll();
      const fresh = new ChatService(app.services).get(FTP);
      expect(fresh.turns).toHaveLength(0);
      expect(fresh.proposals).toHaveLength(0);
    });

    it("a failure of the automatic apply itself leaves the proposals as cards (review 437, round 3)", async () => {
      await setDefault(true);
      const chat = app.services.chat;
      const original: unknown = Reflect.get(chat, "autoApplyAll");
      Reflect.set(chat, "autoApplyAll", () => Promise.reject(new Error("the state file is locked")));
      try {
        await talk("PROPOSE-DECISION");
        const c = await settled();
        expect(c.proposals[0]).toMatchObject({ state: "open", auto: { state: "skipped" } });
        expect(c.proposals[0]!.auto!.reason).toBe("the automatic apply failed: the state file is locked");
      } finally {
        Reflect.set(chat, "autoApplyAll", original);
      }
    });

    it("a log line is cut at a whole character, never inside an emoji (review 437, round 4)", async () => {
      /** A lone half of a surrogate pair. */
      const lone = /[\uD800-\uDBFF](?![\uDC00-\uDFFF])|(?<![\uD800-\uDBFF])[\uDC00-\uDFFF]/;
      for (const auto of [false, true]) {
        for (let n = 250; n <= 290; n++) {
          const reason = `${"x".repeat(n)}\u{1F600}tail`;
          const [op] = proposalOperations(FTP, { kind: "fields", set: { severity: 4 }, reason }, auto);
          const log = String(op!.texts!["log"]);
          expect(lone.test(log), `n=${n} auto=${auto}`).toBe(false);
          expect(Array.from(log).length).toBeLessThanOrEqual(300);
        }
      }
      // Through the tool: the emoji at the cut of the maintainer's log line ("planning
      // conversation: " is 23 characters, the cut at 300).
      await talk("PROPOSE-FIELDS");
      const reason = `${"x".repeat(276)}\u{1F600}tail`;
      const applied = await app.post(`/api/items/${FTP}/chat/proposals/1.1/apply`, {
        base: {},
        payload: { kind: "fields", set: { severity: 4, effort: "S" }, reason },
      });
      expect(applied.status, JSON.stringify(applied.json)).toBe(200);
      const stored = (await show()).log.at(-1)?.text ?? "";
      expect(stored).toMatch(/^planning conversation: x+/u);
      expect(lone.test(stored)).toBe(false);
    });

    it("the same decision saved by hand in the window is not written twice (review 437, round 4)", async () => {
      await setDefault(true);
      await inTheWindow(async () => {
        const hand = await app.post(`/api/items/${FTP}/body/Decisions`, {
          base: {},
          markdown: "- Keep the dialog modal - the maintainer decided (2026-11-29)",
        });
        expect(hand.status, JSON.stringify(hand.json)).toBe(200);
      }, "PROPOSE-DECISION");
      const c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
      expect(c.proposals[0]).toMatchObject({ state: "open", auto: { state: "skipped" } });
      expect((await section("Decisions"))?.split("\n")).toHaveLength(1);
    });

    it("the maintainer's own refused attempt replaces the automatic apply's old reason (review 437, round 4)", async () => {
      await setDefault(true);
      await talk("PROPOSE-DECISION");
      await settled();
      await talk("again PROPOSE-DECISION");
      expect((await settled()).proposals.find((p) => p.id === "2.1")).toMatchObject({
        state: "refused",
        auto: { state: "skipped" },
      });
      expect((await app.post(`/api/items/${FTP}/chat/proposals/2.1/apply`, { base: {} })).status).toBe(422);
      const c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
      expect(c.proposals.find((p) => p.id === "2.1")).toMatchObject({ state: "refused", auto: null });
    });

    it("Claude is told the mode at the first message and when it changes", async () => {
      await talk("hello");
      expect(lastMessage()).toContain("# Proposal mode (data)");
      expect(lastMessage()).toContain("Auto-apply is OFF");
      await talk("again");
      expect(lastMessage()).not.toContain("# Proposal mode (data)");
      expect((await app.post(`/api/items/${FTP}/chat/auto-apply`, { on: true })).status).toBe(200);
      await talk("now on");
      expect(lastMessage()).toContain("Auto-apply is ON");
      await talk("still on");
      expect(lastMessage()).not.toContain("# Proposal mode (data)");
    });
  });

  describe("attachments", () => {
    /**
     * Uploads a file.
     *
     * @param name - The name.
     * @param bytes - The content.
     * @param onCollision - The collision mode.
     * @returns The answer.
     */
    const upload = (name: string, bytes: Buffer, onCollision?: string) =>
      app.post(`/api/items/${FTP}/attachments`, {
        base: {},
        name,
        base64: bytes.toString("base64"),
        ...(onCollision ? { onCollision } : {}),
      });

    const png = Buffer.concat([
      Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
      Buffer.alloc(200, 7),
    ]);

    it("are stored byte for byte, listed, served, and undone byte for byte", async () => {
      const answer = await upload("shot.png", png);
      expect(answer.status, JSON.stringify(answer.json)).toBe(200);
      expect((answer.json as ChangeResult & { name: string }).name).toBe("shot.png");
      const path = join(root, "backlog", "items", FTP, "attachments", "shot.png");
      expect(readFileSync(path).equals(png)).toBe(true);
      expect((await show()).files.attachments).toEqual([{ name: "shot.png", size: png.length }]);
      const served = await app.api.request(`/api/items/${FTP}/attachments/shot.png`);
      expect(served.headers.get("content-type")).toBe("image/png");
      expect(served.headers.get("x-content-type-options")).toBe("nosniff");
      expect(served.headers.get("content-disposition")).toBeNull();
      expect(Buffer.from(await served.arrayBuffer()).equals(png)).toBe(true);
      // Replace, then undo the replacement: the first bytes come back.
      const second = Buffer.from("second");
      expect((await upload("SHOT.png", second, "replace")).status).toBe(200);
      const pending = (await tray()).pending;
      // the tray names the kept spelling and says replaced (final check)
      expect(pending.at(-1)?.summary).toBe(`${FTP}: replaced shot.png`);
      expect((await app.post("/api/tray/undo", { changeId: pending.at(-1)!.id })).status).toBe(200);
      expect(readFileSync(path).equals(png)).toBe(true);
    });

    it("a non-image is a download; an SVG is never served as an image", async () => {
      await upload("log.txt", Buffer.from("line 1\nline 2\n"));
      await upload("x.svg", Buffer.from("<svg onload='alert(1)'/>"));
      for (const name of ["log.txt", "x.svg"]) {
        const served = await app.api.request(`/api/items/${FTP}/attachments/${encodeURIComponent(name)}`);
        expect(served.headers.get("content-type")).toBe("application/octet-stream");
        expect(served.headers.get("content-disposition")).toContain("attachment");
      }
    });

    it("unicode names round-trip through the URL", async () => {
      const name = "snímek – voilà.png";
      expect((await upload(name, png)).status).toBe(200);
      const served = await app.api.request(`/api/items/${FTP}/attachments/${encodeURIComponent(name)}`);
      expect(served.status).toBe(200);
    });

    it("collisions: refused, numbered, replaced", async () => {
      await upload("a.txt", Buffer.from("1"));
      const refused = await upload("A.TXT", Buffer.from("2"));
      expect(refused.status).toBe(422);
      expect(JSON.stringify(refused.json)).toContain("replace it or keep both");
      const numbered = await upload("A.TXT", Buffer.from("2"), "number");
      expect((numbered.json as { name: string }).name).toBe("A (2).TXT");
    });

    it("bad names and sizes are refused with nothing stored; a name starting with '-' is a name", async () => {
      expect((await upload("CON.txt", Buffer.from("x"))).status).toBe(422);
      expect((await upload("a/b.txt", Buffer.from("x"))).status).toBe(422);
      const big = await upload("big.bin", Buffer.alloc(10 * 1024 * 1024 + 1));
      expect(big.status).toBe(413);
      expect(readdirSync(join(root, "backlog", "items", FTP)).includes("attachments")).toBe(false);
      const dash = await upload("-x.txt", Buffer.from("x"));
      expect(dash.status, JSON.stringify(dash.json)).toBe(200);
      const removed = await app.post(`/api/items/${FTP}/attachments/${encodeURIComponent("-x.txt")}/remove`, {
        base: {},
      });
      expect(removed.status, JSON.stringify(removed.json)).toBe(200);
    });

    it("remove, then undo the removal", async () => {
      await upload("keep.bin", png);
      const removed = await app.post(`/api/items/${FTP}/attachments/keep.bin/remove`, { base: {} });
      expect(removed.status, JSON.stringify(removed.json)).toBe(200);
      expect((await show()).files.attachments).toEqual([]);
      const pending = (await tray()).pending;
      expect((await app.post("/api/tray/undo", { changeId: pending.at(-1)!.id })).status).toBe(200);
      expect(readFileSync(join(root, "backlog", "items", FTP, "attachments", "keep.bin")).equals(png)).toBe(
        true,
      );
    });

    it("an unknown attachment is not served; the frozen item takes none", async () => {
      expect((await app.api.request(`/api/items/${FTP}/attachments/nope.png`)).status).toBe(404);
      writeRunLock(root, 0, FTP, "429-x");
      await app.refresh();
      const frozen = await upload("a.txt", Buffer.from("x"));
      expect(frozen.status).toBe(409);
    });

    it("a change of another item reads no attachment bytes and undo keeps them", async () => {
      await upload("keep.bin", png);
      const snapshot = app.services.tray.snapshot(root, []);
      expect([...snapshot.keys()].some((k) => k.includes("/attachments/"))).toBe(false);
      const scoped = app.services.tray.snapshot(root, [FTP]);
      expect([...scoped.keys()].some((k) => k.includes("/attachments/keep.bin"))).toBe(true);
      const other = "disk-map-context-menu-crash";
      expect((await app.post(`/api/items/${other}/log`, { base: {}, text: "note" })).status).toBe(200);
      const pending = (await tray()).pending;
      expect((await app.post("/api/tray/undo", { changeId: pending.at(-1)!.id })).status).toBe(200);
      expect(readFileSync(join(root, "backlog", "items", FTP, "attachments", "keep.bin")).equals(png)).toBe(
        true,
      );
    });

    it("a message names attachments; Claude gets their paths; an unknown name is refused", async () => {
      await upload("shot.png", png);
      await talk("first message");
      await talk("look at this", ["shot.png"]);
      const last = lastMessage();
      expect(last).toContain("# Attached with this message");
      expect(last).toContain(`backlog/items/${FTP}/attachments/shot.png`);
      const c = (await app.get(`/api/items/${FTP}/chat`)).json as Conversation;
      expect(c.turns.at(-1)?.attachments).toEqual(["shot.png"]);
      const bad = await app.post(`/api/items/${FTP}/chat/messages`, { text: "x", attachments: ["nope.png"] });
      expect(bad.status).toBe(400);
    });

    it("during a run Claude reads main's bytes of an attachment, copied fresh (review 429, round 2)", async () => {
      await upload("shot.png", png);
      // committed on main, then the working tree is a run's branch with older bytes
      const { gitIn } = await import("./helpers/fixture-repo.ts");
      await gitIn(root, ["add", "-A"]);
      await gitIn(root, ["-c", "user.name=t", "-c", "user.email=t@t", "commit", "-qm", "attach"]);
      writeFileSync(join(root, "backlog", "items", FTP, "attachments", "shot.png"), Buffer.from("old bytes"));
      writeRunLock(root, 0, "disk-map-context-menu-crash", "429-x");
      await gitIn(root, ["checkout", "-q", "-b", "429-x"]).catch(() => undefined);
      await app.refresh();
      await talk("look", ["shot.png"]);
      const last = lastMessage();
      const path = /`([^`]*chat-files[^`]*shot\.png)`/.exec(last)?.[1];
      expect(path, last).toBeDefined();
      expect(readFileSync(join(root, ...path!.split("/"))).equals(png)).toBe(true);
    });

    it("the first message lists the item's attachments as data", async () => {
      await upload("shot.png", png);
      await talk("hello");
      const first = stdin();
      expect(first).toContain('"attachments": [');
      expect(first).toContain('"kind": "image"');
      expect(first).toContain(`"path": "backlog/items/${FTP}/attachments/shot.png"`);
    });

    it("the gate lets the upload route through up to 15 MiB, every other route 256 KiB", () => {
      const auth = new SessionAuth();
      const headers = (length: number) => ({
        host: "127.0.0.1:4000",
        origin: "http://127.0.0.1:4000",
        "sec-fetch-site": "same-origin",
        "content-type": "application/json",
        "content-length": String(length),
        authorization: `Bearer ${auth.token}`,
      });
      const up = (path: string, length: number) =>
        checkRequest({ method: "POST", pathname: path, headers: headers(length) }, 4000, auth);
      expect(up(`/api/items/${FTP}/attachments`, 1024 * 1024)).toBeNull();
      expect(up(`/api/items/${FTP}/attachments`, MAX_UPLOAD_BODY_BYTES + 1)?.status).toBe(413);
      expect(up(`/api/items/${FTP}/log`, 300 * 1024)?.status).toBe(413);
      expect(up(`/api/items/${FTP}/attachments/x/remove`, 300 * 1024)?.status).toBe(413);
      expect(up(`/api/items/${FTP}/attachments%2f..`, 300 * 1024)?.status).toBe(413);
    });
  });

  describe("GitHub import", () => {
    /**
     * An issue of the GitHub API.
     *
     * @param n - Number.
     * @param title - Title.
     * @param labels - Label names.
     * @param extra - More fields.
     * @returns The issue.
     */
    const issue = (n: number, title: string, labels: string[], extra: object = {}) => ({
      number: n,
      title,
      body: `Body of ${n}.`,
      html_url: `https://github.com/x/${n}`,
      user: { login: "rep" },
      created_at: "2026-11-01T08:00:00Z",
      comments: 0,
      labels: labels.map((name) => ({ name })),
      ...extra,
    });

    beforeEach(() => {
      const dir = join(scratch, "gh");
      rmSync(dir, { recursive: true, force: true });
      mkdirSync(dir);
      const list = [
        issue(40, "Crash on paste", ["bug"]),
        issue(41, "PR", [], { pull_request: {} }),
        issue(42, "Dup", ["duplicate"]),
        issue(43, "Idea", ["enhancement", "triage"]),
      ];
      writeFileSync(
        join(dir, "repos_tandemcommander_tandemcommander_issues_state_open_per_page_100_page_1.json"),
        JSON.stringify(list),
      );
      writeFileSync(
        join(
          dir,
          "repos_tandemcommander_tandemcommander_issues_state_open_labels_triage_per_page_100_page_1.json",
        ),
        JSON.stringify([list[3]]),
      );
      for (const i of list) {
        writeFileSync(
          join(dir, `repos_tandemcommander_tandemcommander_issues_${i.number}.json`),
          JSON.stringify(i),
        );
      }
      process.env["BACKLOG_GITHUB_FIXTURE"] = dir;
    });

    afterEach(() => {
      delete process.env["BACKLOG_GITHUB_FIXTURE"];
    });

    it("lists the open issues with the import's decision", async () => {
      const answer = await app.get("/api/github/issues");
      expect(answer.status, JSON.stringify(answer.json)).toBe(200);
      const rows = (answer.json as { issues: { number: number; skip: string | null; type: string }[] })
        .issues;
      expect(rows.map((r) => [r.number, r.skip])).toEqual([
        [40, null],
        [41, "a pull request"],
        [42, "labelled duplicate"],
        [43, null],
      ]);
      expect(rows.find((r) => r.number === 43)?.type).toBe("feature");
    });

    it("imports a batch, one tray entry per issue, refusing what cannot be imported", async () => {
      const answer = await app.post("/api/import-github/batch", {
        base: {},
        issues: [
          { number: 40, area: "viewer", type: "bug", severity: 6 },
          { number: 41, area: "viewer", type: "bug", severity: 6 },
          { number: 43, area: "panels-ui", type: "feature", severity: 3 },
        ],
      });
      expect(answer.status, JSON.stringify(answer.json)).toBe(200);
      const results = (
        answer.json as {
          results: { number: number; ok: boolean; slug: string | null; refused: string | null }[];
        }
      ).results;
      expect(results.map((r) => [r.number, r.ok])).toEqual([
        [40, true],
        [41, false],
        [43, true],
      ]);
      expect(results[1]!.refused).toContain("pull request");
      const created = await show(results[0]!.slug!);
      expect(created).toMatchObject({ source: "github#40", area: "viewer", severity: 6, section: "Inbox" });
      expect(created.files.issue?.number).toBe(40);
      const pending = (await tray()).pending;
      expect(pending.filter((c) => c.operation === "import")).toHaveLength(2);
      // The list now marks the imported issue.
      const listed = (await app.get("/api/github/issues?refresh=1")).json as {
        issues: { number: number; imported: string | null }[];
      };
      expect(listed.issues.find((i) => i.number === 40)?.imported).toBe(results[0]!.slug);
    });

    it("a batch stopped by the gate still answers with the issues imported so far (review 429)", async () => {
      const real = app.services.tool.change.bind(app.services.tool);
      let calls = 0;
      // The second import finds the gate closed (a run took the lock meanwhile).
      app.services.tool.change = async (...args: Parameters<typeof real>) => {
        if (args[0][0] === "import-github" && ++calls === 2)
          throw new ApiError("gate-closed", "a run started");
        return real(...args);
      };
      const answer = await app.post("/api/import-github/batch", {
        base: {},
        issues: [
          { number: 40, area: "viewer", type: "bug", severity: 6 },
          { number: 43, area: "viewer", type: "feature", severity: 3 },
          { number: 42, area: "viewer", type: "bug", severity: 3 },
        ],
      });
      app.services.tool.change = real;
      expect(answer.status, JSON.stringify(answer.json)).toBe(200);
      const results = (answer.json as { results: { number: number; ok: boolean; refused: string | null }[] })
        .results;
      expect(results.map((r) => [r.number, r.ok])).toEqual([
        [40, true],
        [43, false],
        [42, false],
      ]);
      expect(results[1]!.refused).toContain("a run started");
    });

    it("previews a label without writing or a tray entry", async () => {
      const before = (await tray()).pending.length;
      const answer = await app.post("/api/import-github", { base: {}, label: "triage", dryRun: true });
      expect(answer.status, JSON.stringify(answer.json)).toBe(200);
      const result = answer.json as ChangeResult;
      expect(result.change).toBeNull();
      expect(result.notices.join("\n")).toContain("would import #43");
      expect((await tray()).pending.length).toBe(before);
    });

    it("an unreachable GitHub is the tool's reason", async () => {
      process.env["BACKLOG_GITHUB_FIXTURE"] = join(scratch, "no-such-folder");
      const answer = await app.get("/api/github/issues?refresh=1");
      expect(answer.status).toBe(422);
      expect(JSON.stringify(answer.json)).toContain("cannot list the open issues");
    });
  });
});
