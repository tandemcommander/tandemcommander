// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Tests of the narrative's language stamps on the server (feature 438, review 2): the languages
 * a run's bubbles were first shown in are kept in the state folder, a stamp stored first wins (a
 * bubble shown once is never re-translated, whichever page showed it first), they survive a restart,
 * and the routes refuse a bad run id, an unknown language and a malformed body.
 */

import { afterEach, beforeEach, describe, expect, it } from "vitest";
import { fixtureRepo } from "./helpers/fixture-repo.ts";
import { testApp, type TestApp } from "./helpers/services.ts";

/** A run id of the right form. */
const RUN = "20261201-005517-claude-ftp-per-server-encoding-flag";

describe("narrative stamps", () => {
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
   * Posts stamps.
   *
   * @param target - The app.
   * @param run - The run id.
   * @param body - The body.
   * @returns Status and answer.
   */
  async function post(target: TestApp, run: string, body: unknown) {
    const response = await target.api.request(`/api/runs/${run}/narrative-stamps`, {
      method: "POST",
      body: JSON.stringify(body),
      headers: { "Content-Type": "application/json" },
    });
    return { status: response.status, json: (await response.json()) as { stamps: Record<string, string> } };
  }

  /**
   * The stored stamps.
   *
   * @param target - The app.
   * @param run - The run id.
   * @returns Status and stamps.
   */
  async function get(target: TestApp, run = RUN) {
    const answer = await target.get(`/api/runs/${run}/narrative-stamps`);
    return { status: answer.status, stamps: (answer.json as { stamps: Record<string, string> }).stamps };
  }

  beforeEach(async () => {
    ({ root, cleanup } = await fixtureRepo());
    app = await start();
  });

  afterEach(async () => {
    for (const a of started.splice(0)) await a.services.stopAndDrain();
    cleanup();
  });

  it("has none for a run never shown", async () => {
    expect(await get(app)).toEqual({ status: 200, stamps: {} });
  });

  it("keeps the first stamp of a bubble, whichever page sends it later", async () => {
    expect((await post(app, RUN, { stamps: { "0:0:phase": "en", "5:0": "en" } })).json.stamps).toEqual({
      "0:0:phase": "en",
      "5:0": "en",
    });
    // Another page (another browser, a stale tab) tells the same bubbles in Czech, and a new one.
    const merged = await post(app, RUN, { stamps: { "0:0:phase": "cs", "5:0": "cs", "9:0": "cs" } });
    expect(merged.json.stamps).toEqual({ "0:0:phase": "en", "5:0": "en", "9:0": "cs" });
    expect((await get(app)).stamps).toEqual({ "0:0:phase": "en", "5:0": "en", "9:0": "cs" });
  });

  it("keeps the stamps across a restart of the app", async () => {
    await post(app, RUN, { stamps: { a: "en" } });
    await app.services.stopAndDrain();
    started.splice(started.indexOf(app), 1);
    const restarted = await start();
    expect((await get(restarted)).stamps).toEqual({ a: "en" });
  });

  it("keeps each run's stamps apart", async () => {
    await post(app, RUN, { stamps: { a: "en" } });
    const other = "20261201-010000-claude-another-item";
    await post(app, other, { stamps: { a: "cs" } });
    expect((await get(app)).stamps).toEqual({ a: "en" });
    expect((await get(app, other)).stamps).toEqual({ a: "cs" });
  });

  it("refuses stamps beyond what the file may hold and keeps what it has (review 3)", async () => {
    const many = (prefix: string) =>
      Object.fromEntries(Array.from({ length: 15_000 }, (_, i) => [`${prefix}${i}`, "en"]));
    expect((await post(app, RUN, { stamps: many("a") })).status).toBe(200);
    expect((await post(app, RUN, { stamps: many("b") })).status).not.toBe(200);
    expect(Object.keys((await get(app)).stamps)).toHaveLength(15_000);
  });

  it("refuses a bad run id, an unknown language and a malformed body", async () => {
    for (const run of ["..%2F..%2Fsettings", "not-a-run", "20261201-005517-claude-X"])
      expect((await post(app, run, { stamps: { a: "en" } })).status, run).not.toBe(200);
    expect((await get(app, "not-a-run")).status).not.toBe(200);
    for (const body of [
      { stamps: { a: "de" } },
      { stamps: ["en"] },
      { a: "en" },
      { stamps: { a: "en" }, more: 1 },
    ])
      expect((await post(app, RUN, body)).status, JSON.stringify(body)).toBe(400);
    expect((await get(app)).stamps).toEqual({});
  });
});
