// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Tests of the narrative language setting (feature 438, `contracts/settings-api.md`): the
 * one-setting `PATCH /api/settings` writes only the field it names, refuses anything else, and the
 * choice is in `settings.json` - still in effect for a new server on the same state folder (an app
 * restart); a stored value this version does not know reads as English and keeps every other
 * setting.
 */

import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { afterEach, beforeEach, describe, expect, it } from "vitest";
import type { Settings } from "@backlog-app/shared";
import { fixtureRepo } from "./helpers/fixture-repo.ts";
import { testApp, type TestApp } from "./helpers/services.ts";

describe("the narrative language setting", () => {
  let app: TestApp;
  let cleanup = (): void => undefined;
  let root = "";
  const started: TestApp[] = [];

  /**
   * Starts a server on the fixture (a second call is a restart on the same state folder).
   *
   * @returns The app.
   */
  async function start(): Promise<TestApp> {
    const next = await testApp(root);
    started.push(next);
    return next;
  }

  /**
   * Sends a request with a JSON body.
   *
   * @param target - The app.
   * @param method - The method.
   * @param body - The body.
   * @returns The status and the answer.
   */
  async function send(target: TestApp, method: string, body: unknown) {
    const response = await target.api.request("/api/settings", {
      method,
      body: JSON.stringify(body),
      headers: { "Content-Type": "application/json" },
    });
    return { status: response.status, json: (await response.json()) as Settings };
  }

  /**
   * The settings file of the state folder.
   *
   * @returns Its path.
   */
  const file = () => join(app.services.ctx.state.path, "settings.json");

  beforeEach(async () => {
    ({ root, cleanup } = await fixtureRepo());
    app = await start();
  });

  afterEach(async () => {
    for (const a of started.splice(0)) await a.services.stopAndDrain();
    cleanup();
  });

  it("is English by default", async () => {
    expect(((await app.get("/api/settings")).json as Settings).narrativeLanguage).toBe("en");
  });

  it("changes only the narrative language and keeps every other setting", async () => {
    // Settings changed elsewhere: the settings page (also 437's Auto-apply) and the server's own
    // `lastSeenEventId`.
    app.services.settings.saveSettings({
      ...app.services.settings.settings(),
      theme: "dark",
      aiBudgetUsd: 7,
      chatAutoApply: true,
      lastSeenEventId: 42,
    });
    const answer = await send(app, "PATCH", { narrativeLanguage: "cs" });
    expect(answer.status).toBe(200);
    expect(answer.json).toMatchObject({
      narrativeLanguage: "cs",
      theme: "dark",
      aiBudgetUsd: 7,
      chatAutoApply: true,
      lastSeenEventId: 42,
    });
    const stored = JSON.parse(readFileSync(file(), "utf8")) as Settings;
    expect(stored).toMatchObject({
      narrativeLanguage: "cs",
      theme: "dark",
      aiBudgetUsd: 7,
      chatAutoApply: true,
      lastSeenEventId: 42,
    });
    // An empty patch changes nothing.
    expect((await send(app, "PATCH", {})).json).toMatchObject({ narrativeLanguage: "cs", theme: "dark" });
  });

  it("refuses another field, an unknown language and a non-object", async () => {
    for (const body of [{ theme: "dark" }, { narrativeLanguage: "de" }, { narrativeLanguage: 1 }, ["cs"]]) {
      const answer = await send(app, "PATCH", body);
      expect(answer.status, JSON.stringify(body)).toBe(400);
    }
    expect((await app.get("/api/settings")).json as Settings).toMatchObject({
      narrativeLanguage: "en",
      theme: "system",
    });
  });

  it("is still in effect after the app restarts", async () => {
    await send(app, "PATCH", { narrativeLanguage: "cs" });
    await app.services.stopAndDrain();
    started.splice(started.indexOf(app), 1);
    const restarted = await start();
    expect(((await restarted.get("/api/settings")).json as Settings).narrativeLanguage).toBe("cs");
  });

  it("reads an unknown stored language as English without losing the other settings", async () => {
    app.services.settings.saveSettings({
      ...app.services.settings.settings(),
      theme: "dark",
      chatBudgetUsd: 9,
    });
    const raw = JSON.parse(readFileSync(file(), "utf8")) as Record<string, unknown>;
    writeFileSync(file(), JSON.stringify({ ...raw, narrativeLanguage: "klingon" }));
    expect((await app.get("/api/settings")).json as Settings).toMatchObject({
      narrativeLanguage: "en",
      theme: "dark",
      chatBudgetUsd: 9,
    });
  });

  it("keeps the narrative language when a settings page loaded before the switch saves (review 1)", async () => {
    // Tab A loads the settings page (English), tab B switches the narrative to Czech, tab A saves.
    const loadedBefore = (await app.get("/api/settings")).json as Settings;
    await send(app, "PATCH", { narrativeLanguage: "cs" });
    const saved = await send(app, "PUT", { ...loadedBefore, density: "comfortable" });
    expect(saved.json).toMatchObject({ narrativeLanguage: "cs", density: "comfortable" });
  });

  it("keeps the narrative language when the settings page saves its form", async () => {
    await send(app, "PATCH", { narrativeLanguage: "cs" });
    // The page sends the whole settings it loaded (which carry the language).
    const loaded = (await app.get("/api/settings")).json as Settings;
    const saved = await send(app, "PUT", { ...loaded, density: "comfortable" });
    expect(saved.json).toMatchObject({ narrativeLanguage: "cs", density: "comfortable" });
  });

  it("keeps the narrative language when the settings page turns Auto-apply on (437)", async () => {
    await send(app, "PATCH", { narrativeLanguage: "cs" });
    const loaded = (await app.get("/api/settings")).json as Settings;
    const saved = await send(app, "PUT", { ...loaded, chatAutoApply: true });
    expect(saved.json).toMatchObject({ narrativeLanguage: "cs", chatAutoApply: true });
  });
});
