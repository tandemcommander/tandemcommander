// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file End-to-end tests of feature 438 on Edge: how the Narrative view of a finished run keeps the
 * languages its bubbles were first shown in (the maintainer's decision 2 - a switch applies from the
 * next message on; a message shown keeps its language where the view can tell). While the stored
 * languages cannot be read, the view tells nothing and sends nothing, and *Try again* recovers; a
 * failed send of new stamps is sent again by itself; after a switch and a reload the bubbles shown
 * before keep English; a settings page loaded before the switch saves and the chosen language stays. (Review of 438: the fixes
 * 436 made after its review 3 had no test in the suite.)
 */

import { cpSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { expect, test, type Page } from "@playwright/test";
import { APP_DIR, fixtureRepo, openApp, startApp, type App, type Fixture } from "./harness.ts";

/** A finished run placed in the fixture: the recorded trace of the e2e replay. */
const RUN = "20261201-000000-claude-narrative-stamps";

let fixture: Fixture;
let app: App;

test.beforeEach(async () => {
  fixture = fixtureRepo();
  const folder = join(fixture.root, ".agent-traces", RUN);
  mkdirSync(folder, { recursive: true });
  cpSync(join(APP_DIR, "e2e", "fixtures", "live-run-trace.jsonl"), join(folder, "trace.jsonl"));
  app = await startApp(fixture.root, {});
});

test.afterEach(() => {
  app.stop();
  fixture.cleanup();
});

/**
 * The run's stored stamps.
 *
 * @returns The language of each beat key.
 */
async function storedStamps(): Promise<Record<string, string>> {
  const answer = await fetch(`${app.base}/api/runs/${RUN}/narrative-stamps`, {
    headers: { Authorization: `Bearer ${app.token}` },
  });
  return ((await answer.json()) as { stamps: Record<string, string> }).stamps;
}

/**
 * The key and language of each bubble the list shows.
 *
 * @param page - The page.
 * @returns [key, lang] pairs.
 */
async function shownBubbles(page: Page): Promise<[string, string][]> {
  return page
    .getByRole("log", { name: "The narrative of the run" })
    .locator("article")
    .evaluateAll((nodes) =>
      nodes.map((a) => [a.getAttribute("data-key") ?? "", a.getAttribute("lang") ?? ""]),
    );
}

test("438: while the stored languages cannot be read the view tells nothing; Try again recovers", async ({
  page,
}) => {
  await openApp(page, app, "/");
  let posts = 0;
  page.on("request", (r) => {
    if (r.method() === "POST" && r.url().includes("narrative-stamps")) posts++;
  });
  await page.route("**/narrative-stamps", (route) =>
    route.request().method() === "GET" ? route.fulfill({ status: 500, body: "{}" }) : route.continue(),
  );
  await page.goto(`${app.base}/runs/${RUN}?view=narrative`);
  const log = page.getByRole("log", { name: "The narrative of the run" });
  await expect(log.getByRole("alert")).toContainText("could not be read", { timeout: 30_000 });
  // Nothing is told in a guessed language, and nothing is stamped.
  await page.waitForTimeout(2000);
  await expect(log.locator("article")).toHaveCount(0);
  expect(posts).toBe(0);
  expect(await storedStamps()).toEqual({});

  await page.unroute("**/narrative-stamps");
  await log.getByRole("button", { name: "Try again" }).click();
  await expect(log.locator("article").first()).toContainText("The run is starting up.", { timeout: 15_000 });
  await expect(log.getByRole("alert")).toHaveCount(0);
  await expect
    .poll(async () => Object.keys(await storedStamps()).length, { timeout: 15_000 })
    .toBeGreaterThan(0);
});

test("438: a failed send of the stamps is sent again by itself", async ({ page }) => {
  let failed = 0;
  await page.route("**/narrative-stamps", (route) => {
    if (route.request().method() === "POST" && failed < 1) {
      failed++;
      return route.fulfill({ status: 500, body: "{}" });
    }
    return route.continue();
  });
  await openApp(page, app, `/runs/${RUN}?view=narrative`);
  const log = page.getByRole("log", { name: "The narrative of the run" });
  await expect(log.locator("article").first()).toContainText("The run is starting up.", { timeout: 20_000 });
  await expect.poll(() => failed, { timeout: 10_000 }).toBe(1);
  // The finished run gets no new bubble, so only the view's own retry can store them.
  await expect
    .poll(async () => Object.keys(await storedStamps()).length, { timeout: 15_000 })
    .toBeGreaterThan(0);
});

test("438: a send the server refused is not repeated on a timer", async ({ page }) => {
  let posts = 0;
  await page.route("**/narrative-stamps", (route) => {
    if (route.request().method() !== "POST") return route.continue();
    posts++;
    return route.fulfill({
      status: 400,
      contentType: "application/json",
      body: JSON.stringify({ error: { code: "refused", message: "too many narrative stamps for one run" } }),
    });
  });
  await openApp(page, app, `/runs/${RUN}?view=narrative`);
  const log = page.getByRole("log", { name: "The narrative of the run" });
  await expect(log.locator("article").first()).toContainText("The run is starting up.", { timeout: 20_000 });
  await expect.poll(() => posts, { timeout: 10_000 }).toBe(1);
  // A failed send is repeated after 5 s; a refused one is not.
  await page.waitForTimeout(7000);
  expect(posts).toBe(1);
});

test("438: after a switch and a reload the bubbles shown before keep their language", async ({ page }) => {
  await openApp(page, app, `/runs/${RUN}?view=narrative`);
  const log = page.getByRole("log", { name: "The narrative of the run" });
  await expect(log.locator("article").first()).toHaveAttribute("lang", "en", { timeout: 20_000 });
  const shown = (await shownBubbles(page)).map(([key]) => key);
  expect(shown.length).toBeGreaterThan(0);
  await expect
    .poll(async () => Object.keys(await storedStamps()).length)
    .toBeGreaterThanOrEqual(shown.length);

  // A settings page loaded in another tab before the switch: its form still carries English.
  const settingsPage = await page.context().newPage();
  await settingsPage.goto(`${app.base}/settings`);
  const save = settingsPage.getByRole("button", { name: /save/i }).first();
  await expect(save).toBeVisible({ timeout: 20_000 });
  await page.bringToFront();

  const language = page.getByLabel("Language of the narrative");
  await language.selectOption("cs");
  await expect(language).toHaveValue("cs");
  for (const [key, lang] of await shownBubbles(page)) expect(lang, key).toBe("en");

  await page.reload();
  await expect(log.locator("article").first()).toHaveAttribute("lang", "en", { timeout: 20_000 });
  await expect(page.getByLabel("Language of the narrative")).toHaveValue("cs");
  for (const [key, lang] of await shownBubbles(page)) if (shown.includes(key)) expect(lang, key).toBe("en");

  // That settings page saves its whole form (loaded before the switch): the narrative's language stays.
  const saved = settingsPage.waitForResponse(
    (r) => r.request().method() === "PUT" && r.url().endsWith("/api/settings"),
  );
  await save.click();
  expect((await saved).ok()).toBe(true);
  await expect
    .poll(async () => {
      const answer = await fetch(`${app.base}/api/settings`, {
        headers: { Authorization: `Bearer ${app.token}` },
      });
      return ((await answer.json()) as { narrativeLanguage: string }).narrativeLanguage;
    })
    .toBe("cs");
});
