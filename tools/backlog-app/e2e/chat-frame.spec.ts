// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file End-to-end tests of feature 435: the item conversation opens inside the app's frame (in
 * the same window, with the header, the sidebar and the shortcuts; Back leads to the item; a new
 * tab only by the browser's own means), and its prose keeps to a reading width at 1920 px -
 * every line of a long paragraph holds at most {@link MAX_CHARS} characters, wide code blocks and
 * tables scroll inside the column, and the page never scrolls sideways.
 */

import { join } from "node:path";
import { expect, test, type Locator, type Page } from "@playwright/test";
import { APP_DIR, backlog, fixtureRepo, git, openApp, startApp, type App, type Fixture } from "./harness.ts";

let fixture: Fixture;
let app: App;

/** The fixture's open item of Next. */
const ITEM = "ftp-per-server-encoding-flag";

/** The most characters a line of prose may hold (the item: about 70-80). */
const MAX_CHARS = 80;

/** The fewest characters a full line must hold (the column is not made needlessly narrow). */
const MIN_CHARS = 60;

test.use({ viewport: { width: 1920, height: 1080 } });

test.beforeEach(async () => {
  fixture = fixtureRepo();
  app = await startApp(fixture.root, {
    BACKLOG_APP_CLAUDE: join(APP_DIR, "packages", "server", "test", "fixtures", "fake-claude-chat.mjs"),
  });
});

test.afterEach(() => {
  app.stop();
  fixture.cleanup();
});

/**
 * The number of characters on each rendered line of an element's text (the last line, which may
 * be short, included).
 *
 * @param element - The element.
 * @returns Characters per line, top to bottom.
 */
async function charsPerLine(element: Locator): Promise<number[]> {
  return element.evaluate((el) => {
    const walker = document.createTreeWalker(el, NodeFilter.SHOW_TEXT);
    const lines: number[] = [];
    let top: number | null = null;
    const range = document.createRange();
    for (let node = walker.nextNode(); node; node = walker.nextNode()) {
      const text = node.textContent ?? "";
      for (let i = 0; i < text.length; i++) {
        range.setStart(node, i);
        range.setEnd(node, i + 1);
        const rects = range.getClientRects();
        const rect = rects[rects.length - 1];
        if (!rect || rect.width === 0) continue;
        if (top === null || rect.top > top + rect.height / 2) {
          lines.push(0);
          top = rect.top;
        }
        lines[lines.length - 1]! += 1;
      }
    }
    return lines;
  });
}

/**
 * Sends a message and waits for the reply.
 *
 * @param page - The conversation page.
 * @param text - The message.
 */
async function talk(page: Page, text: string): Promise<void> {
  await page.getByLabel("Your message").fill(text);
  await page.getByLabel("Your message").press("Enter");
  await expect(page.getByLabel("Claude").first()).toContainText("Long paragraph:", { timeout: 20_000 });
  await expect(page.getByRole("button", { name: "Send" })).toBeVisible({ timeout: 20_000 });
}

test("the conversation opens in the app's frame, in the same window, and Back leads to the item", async ({
  page,
  context,
}) => {
  await openApp(page, app, `/items/${ITEM}`);
  await expect(page.getByRole("heading", { level: 1 })).toContainText("FTP per-server encoding flag", {
    timeout: 20_000,
  });
  const link = page.getByRole("link", { name: "Chat about this item" });
  // A real link without a new window: a middle click or Ctrl+click opens a tab by the browser.
  await expect(link).toHaveAttribute("href", `/items/${ITEM}/chat`);
  expect(await link.getAttribute("target")).toBeNull();
  const pagesBefore = context.pages().length;
  await link.click();
  await expect(page).toHaveURL(new RegExp(`/items/${ITEM}/chat$`));
  expect(context.pages().length).toBe(pagesBefore);
  // The frame: the sidebar, the header's search and the essentials of the item.
  await expect(page.getByRole("navigation", { name: "Main" })).toBeVisible();
  await expect(page.getByRole("button", { name: /Search or command/ })).toBeVisible();
  await expect(page.getByRole("region", { name: "The item" })).toContainText("Claude reads", {
    timeout: 20_000,
  });
  // Exactly one main landmark (the frame's), the conversation inside it.
  await expect(page.getByRole("main")).toHaveCount(1);
  await expect(page.getByRole("main").getByRole("log", { name: "The conversation" })).toBeVisible();
  // The command palette works on the conversation page.
  await page.keyboard.press("Control+k");
  await expect(page.getByRole("dialog")).toBeVisible();
  await page.keyboard.press("Escape");
  // Back leads to the item, Forward to the conversation, the sidebar to the backlog.
  await page.goBack();
  await expect(page).toHaveURL(new RegExp(`/items/${ITEM}$`));
  await expect(page.getByRole("link", { name: "Chat about this item" })).toBeVisible();
  await page.goForward();
  await expect(page.getByLabel("Your message")).toBeVisible({ timeout: 20_000 });
  await page.getByRole("navigation", { name: "Main" }).getByRole("link", { name: "Backlog" }).click();
  await expect(page).toHaveURL(/\/backlog\/all/);
  // Ctrl+click opens the conversation in a new tab by the browser's own means.
  await page.goBack();
  await page.goBack();
  await expect(page).toHaveURL(new RegExp(`/items/${ITEM}$`));
  const opened = context.waitForEvent("page");
  await page.getByRole("link", { name: "Chat about this item" }).click({ modifiers: ["Control"] });
  const tab = await opened;
  await tab.waitForLoadState();
  expect(tab.url()).toContain(`/items/${ITEM}/chat`);
  await expect(page).toHaveURL(new RegExp(`/items/${ITEM}$`));
});

test("the conversation keeps to a reading width at 1920 px; wide code and tables scroll inside it", async ({
  page,
}) => {
  await openApp(page, app, `/items/${ITEM}/chat`);
  await expect(page.getByRole("region", { name: "The item" })).toContainText("Claude reads", {
    timeout: 20_000,
  });
  // A 90-character word without a break point must wrap inside the maintainer's own bubble.
  await talk(page, `Show me something wide ${"w".repeat(90)} WIDE-REPLY`);
  const reply = page.getByLabel("Claude").first();
  const paragraph = reply.locator("p", { hasText: "Long paragraph:" });
  const lines = await charsPerLine(paragraph);
  // The paragraph is long enough to wrap several times; every line keeps to the limit.
  expect(lines.length).toBeGreaterThan(4);
  expect(Math.max(...lines)).toBeLessThanOrEqual(MAX_CHARS);
  expect(Math.max(...lines.slice(0, -1))).toBeGreaterThanOrEqual(MIN_CHARS);
  // The column is centred: the space left and right of the transcript differs by little.
  const log = page.getByRole("log", { name: "The conversation" });
  const logBox = (await log.boundingBox())!;
  const replyBox = (await reply.boundingBox())!;
  const left = replyBox.x - logBox.x;
  const right = logBox.x + logBox.width - (replyBox.x + replyBox.width);
  expect(left).toBeGreaterThan(200);
  expect(Math.abs(left - right)).toBeLessThan(40);
  // The essentials and the composer keep to the same column.
  const composer = (await page.getByLabel("Your message").boundingBox())!;
  expect(composer.x).toBeGreaterThanOrEqual(replyBox.x - 1);
  expect(composer.x + composer.width).toBeLessThanOrEqual(replyBox.x + replyBox.width + 1);
  // The bubble stays in the column and its text does not stick out of it (the box alone is capped
  // by its maximum width even when the word overflows - negative control of feature 435).
  const myBubble = page.getByLabel("You", { exact: true }).first();
  const mine = (await myBubble.boundingBox())!;
  expect(mine.x).toBeGreaterThanOrEqual(replyBox.x - 1);
  expect(mine.x + mine.width).toBeLessThanOrEqual(replyBox.x + replyBox.width + 1);
  expect(await myBubble.evaluate((el) => el.scrollWidth - el.clientWidth)).toBeLessThanOrEqual(0);
  const title = (await page.getByRole("heading", { level: 1 }).boundingBox())!;
  expect(title.x).toBeGreaterThanOrEqual(replyBox.x - 1);
  expect(title.x + title.width).toBeLessThanOrEqual(replyBox.x + replyBox.width + 1);
  // The wide code block and table scroll inside the reply; nothing scrolls the page sideways.
  for (const wide of [reply.locator("pre").first(), reply.locator("table").first()]) {
    const box = (await wide.boundingBox())!;
    expect(box.x + box.width).toBeLessThanOrEqual(replyBox.x + replyBox.width + 1);
    const overflow = await wide.evaluate((el) => el.scrollWidth - el.clientWidth);
    expect(overflow).toBeGreaterThan(100);
  }
  const sideways = await page.evaluate(() => {
    const parts = [document.documentElement, document.body, ...document.querySelectorAll("main")];
    return parts.map((el) => el.scrollWidth - el.clientWidth);
  });
  expect(Math.max(...sideways)).toBeLessThanOrEqual(0);
  expect(await log.evaluate((el) => el.scrollWidth - el.clientWidth)).toBeLessThanOrEqual(0);
});

/** Six decisions of about 180 characters each - the size a planned item reaches (review 1 of 435). */
const DECISIONS = Array.from(
  { length: 6 },
  (_, i) =>
    `- Decision ${i + 1}: keep the dialog modal and refuse a path that does not fit instead of cutting it; the probe measures it on the hidden desktop and the release checklist names it (2026-11-30)`,
).join("\n");

test("long essentials never squeeze the transcript or scroll the page; title and draft survive Back", async ({
  page,
}) => {
  backlog(
    fixture.root,
    ["--input-json", "-", "body", ITEM, "--section", "Decisions"],
    JSON.stringify({ markdown: DECISIONS }),
  );
  git(fixture.root, ["commit", "-qam", "decisions for the essentials test"]);
  for (const size of [
    { width: 1366, height: 768 },
    { width: 1920, height: 1080 },
  ]) {
    await page.setViewportSize(size);
    await openApp(page, app, `/items/${ITEM}/chat`);
    const essentials = page.getByRole("region", { name: "The item" });
    await expect(essentials.getByRole("region", { name: "Decisions" })).toContainText("Decision 6", {
      timeout: 20_000,
    });
    await essentials.getByRole("button", { name: "Show the description and attachments" }).click();
    await expect(
      essentials.getByRole("button", { name: "Hide the description and attachments" }),
    ).toBeVisible();
    const room = await page.evaluate(() => {
      const log = document.querySelector('[aria-label="The conversation"]')!;
      const main = document.querySelector("main")!;
      const doc = document.scrollingElement!;
      return {
        log: log.clientHeight,
        main: main.scrollHeight - main.clientHeight,
        document: doc.scrollHeight - doc.clientHeight,
      };
    });
    // The essentials take at most 40 % of the window; the transcript keeps its room below them.
    const box = (await essentials.boundingBox())!;
    expect(box.height, `essentials at ${size.width}x${size.height}`).toBeLessThanOrEqual(
      size.height * 0.4 + 1,
    );
    expect(room.log, `transcript height at ${size.width}x${size.height}`).toBeGreaterThanOrEqual(
      size.height * 0.25,
    );
    expect(room.main, `main scrolls at ${size.width}x${size.height}`).toBeLessThanOrEqual(0);
    expect(room.document, `the page scrolls at ${size.width}x${size.height}`).toBeLessThanOrEqual(0);
  }
  // A message being written survives Back and Forward; the window's title is the app's again on
  // the item page.
  await page.getByLabel("Your message").fill("A draft I have not sent");
  await page.getByRole("navigation", { name: "Main" }).getByRole("link", { name: "Backlog" }).click();
  await expect(page).toHaveURL(/\/backlog\/all/);
  await expect(page).toHaveTitle("Tandem backlog");
  await page.goBack();
  await expect(page.getByLabel("Your message")).toHaveValue("A draft I have not sent", { timeout: 20_000 });
  await expect(page).toHaveTitle(/^Chat: /);
  // The GitHub import page gives the title back too (review 2: the chat page restored its stale title).
  const nav = page.getByRole("navigation", { name: "Main" });
  await nav.getByRole("link", { name: "Import from GitHub" }).click();
  await expect(page).toHaveTitle("Import from GitHub");
  await nav.getByRole("link", { name: "Backlog" }).click();
  await expect(page).toHaveTitle("Tandem backlog");
});

/**
 * The drafts of the conversation in the browser's storage.
 *
 * @param page - The page.
 * @returns The stored keys ending in `.chat`.
 */
async function chatDrafts(page: Page): Promise<string[]> {
  return page.evaluate(() => Object.keys(window.localStorage).filter((key) => key.endsWith(".chat")));
}

test("a message on its way is never offered again as a draft; text typed meanwhile is kept", async ({
  page,
}) => {
  // The server takes its time before it answers a message (the first message reads the repository
  // first); the maintainer leaves the page meanwhile (reviews 2 and 3 of feature 435).
  await page.route("**/api/items/*/chat/messages", async (route) => {
    await new Promise((resolve) => setTimeout(resolve, 2500));
    await route.continue();
  });
  await openApp(page, app, `/items/${ITEM}/chat`);
  await expect(page.getByRole("region", { name: "The item" })).toContainText("Claude reads", {
    timeout: 20_000,
  });
  const composer = page.getByLabel("Your message");
  const nav = page.getByRole("navigation", { name: "Main" });
  // Leave, and come back only after the answer.
  await composer.fill("sent while leaving");
  await composer.press("Enter");
  await nav.getByRole("link", { name: "Backlog" }).click();
  await expect(page).toHaveURL(/\/backlog\/all/);
  await page.waitForTimeout(4000);
  await page.goBack();
  await expect(page.getByLabel("You", { exact: true }).first()).toContainText("sent while leaving", {
    timeout: 20_000,
  });
  await expect(composer).toHaveValue("");
  expect(await chatDrafts(page)).toEqual([]);
  // Leave, and come back before the answer: the message is not in the composer then or after.
  await expect(page.getByRole("button", { name: "Send" })).toBeVisible({ timeout: 20_000 });
  await composer.fill("sent and back at once");
  await composer.press("Enter");
  await nav.getByRole("link", { name: "Backlog" }).click();
  await expect(page).toHaveURL(/\/backlog\/all/);
  await page.waitForTimeout(300);
  await page.goBack();
  await expect(composer).toHaveValue("");
  await expect(page.getByLabel("You", { exact: true }).nth(1)).toContainText("sent and back at once", {
    timeout: 20_000,
  });
  await expect(page.getByRole("button", { name: "Send" })).toBeVisible({ timeout: 20_000 });
  await expect(composer).toHaveValue("");
  expect(await chatDrafts(page)).toEqual([]);
  // Text typed while a message is on its way is a new draft the answer does not wipe.
  await composer.fill("the first message");
  await composer.press("Enter");
  await expect(composer).toHaveValue("");
  await composer.fill("a follow-up typed meanwhile");
  await expect(page.getByLabel("You", { exact: true }).nth(2)).toContainText("the first message", {
    timeout: 20_000,
  });
  await expect(page.getByLabel("Claude").nth(2)).toContainText("You asked: the first message", {
    timeout: 20_000,
  });
  await expect(composer).toHaveValue("a follow-up typed meanwhile");
  expect(await chatDrafts(page)).toHaveLength(1);
});

test("a message that could not be sent always comes back to the composer, never dropped", async ({
  page,
}) => {
  await page.route("**/api/items/*/chat/messages", async (route) => {
    await new Promise((resolve) => setTimeout(resolve, 2500));
    await route.fulfill({
      status: 409,
      contentType: "application/json",
      body: JSON.stringify({ error: "conflict", message: "refused by the test" }),
    });
  });
  await openApp(page, app, `/items/${ITEM}/chat`);
  await expect(page.getByRole("region", { name: "The item" })).toContainText("Claude reads", {
    timeout: 20_000,
  });
  const composer = page.getByLabel("Your message");
  const nav = page.getByRole("navigation", { name: "Main" });
  // On the page: the text comes back with the error.
  await composer.fill("this one fails");
  await composer.press("Enter");
  await expect(composer).toHaveValue("");
  await expect(composer).toHaveValue("this one fails", { timeout: 10_000 });
  // Text typed while it was on its way stays, after the message that failed (review 4, PA).
  await composer.press("Enter");
  await expect(composer).toHaveValue("");
  await composer.fill("a follow-up");
  await expect(composer).toHaveValue("this one fails\n\na follow-up", { timeout: 10_000 });
  await composer.fill("this one fails");
  // Away from the page when it fails: the text waits as the draft.
  await composer.press("Enter");
  await nav.getByRole("link", { name: "Backlog" }).click();
  await expect(page).toHaveURL(/\/backlog\/all/);
  await page.waitForTimeout(3500);
  await page.goBack();
  await expect(composer).toHaveValue("this one fails", { timeout: 20_000 });
  // Back on the page before it fails: the shown composer takes it at once, and a toast says so
  // (review 4, PB).
  await composer.press("Enter");
  await nav.getByRole("link", { name: "Backlog" }).click();
  await expect(page).toHaveURL(/\/backlog\/all/);
  await page.waitForTimeout(300);
  await page.goBack();
  await expect(composer).toHaveValue("");
  await expect(composer).toHaveValue("this one fails", { timeout: 10_000 });
  await expect(page.getByText(/The message was not sent/).last()).toBeVisible();
  // Typing goes on from it: nothing of the message is lost.
  await composer.press("End");
  await composer.pressSequentially(" - edited");
  await expect(composer).toHaveValue("this one fails - edited");
});

test("without draft storage a failed message is still never lost", async ({ page }) => {
  // The browser refuses to store drafts (quota, a policy): only the page holds them (review 5).
  await page.addInitScript(() => {
    const setItem = Storage.prototype.setItem;
    Storage.prototype.setItem = function (key: string, value: string) {
      if (key.startsWith("backlog-app.draft."))
        throw new DOMException("refused by the test", "QuotaExceededError");
      setItem.call(this, key, value);
    };
  });
  await page.route("**/api/items/*/chat/messages", async (route) => {
    await new Promise((resolve) => setTimeout(resolve, 2500));
    await route.fulfill({
      status: 409,
      contentType: "application/json",
      body: JSON.stringify({ error: "conflict", message: "refused by the test" }),
    });
  });
  await openApp(page, app, `/items/${ITEM}/chat`);
  await expect(page.getByRole("region", { name: "The item" })).toContainText("Claude reads", {
    timeout: 20_000,
  });
  const composer = page.getByLabel("Your message");
  const nav = page.getByRole("navigation", { name: "Main" });
  // Back before the refusal, then typing: the shown composer gets the message before the new text.
  await composer.fill("the message that fails");
  await composer.press("Enter");
  await nav.getByRole("link", { name: "Backlog" }).click();
  await expect(page).toHaveURL(/\/backlog\/all/);
  await page.waitForTimeout(300);
  await page.goBack();
  await composer.fill("newer text");
  await expect(composer).toHaveValue("the message that fails\n\nnewer text", { timeout: 10_000 });
  await expect(page.getByText(/it is back in the conversation's composer/).last()).toBeVisible();
  // Away until the refusal, nothing can keep the message: the toast carries it.
  await composer.fill("the second message that fails\n\n- point one\n- point two");
  await composer.press("Enter");
  await nav.getByRole("link", { name: "Backlog" }).click();
  await expect(page).toHaveURL(/\/backlog\/all/);
  await expect(page.getByText(/this browser keeps no drafts/)).toBeVisible({ timeout: 10_000 });
  // The message in the toast keeps its lines (review 6), to be copied back whole.
  const kept = page.getByText(/^the second message that fails/);
  await expect(kept).toBeVisible();
  expect(await kept.evaluate((el) => (el as HTMLElement).innerText)).toBe(
    "the second message that fails\n\n- point one\n- point two",
  );
});
