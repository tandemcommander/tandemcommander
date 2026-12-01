// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file End-to-end tests of feature 437 on Edge with the fake claude: the *Auto-apply* mode of the
 * item conversation - its default stored on the settings page and read back, the conversation's
 * switch, a reply's proposals applied without a click and shown as collapsed lines that expand to
 * the diff, a proposal the automatic apply had to leave shown as a card with its reason and its
 * buttons, Undo from the change tray, and the switch turned off for one conversation.
 */

import { existsSync, readFileSync } from "node:fs";
import { join } from "node:path";
import AxeBuilder from "@axe-core/playwright";
import { expect, test, type Page } from "@playwright/test";
import { APP_DIR, fixtureRepo, openApp, startApp, type App, type Fixture } from "./harness.ts";

let fixture: Fixture;
let app: App;

/** The fixture's open item of Next. */
const ITEM = "ftp-per-server-encoding-flag";

/** The item the fake claude's PROPOSE-NEWITEM creates. */
const CREATED = "export-of-the-planned-list-can-wait";

/** The decision the fake claude proposes for PROPOSE-DECISION. */
const DECISION = "- Keep the dialog modal - the maintainer decided (2026-11-29)";

test.use({ viewport: { width: 1600, height: 1000 } });

test.beforeEach(async () => {
  fixture = fixtureRepo();
  app = await startApp(fixture.root, {
    BACKLOG_APP_CLAUDE: join(APP_DIR, "packages", "server", "test", "fixtures", "fake-claude-any.mjs"),
  });
});

test.afterEach(() => {
  app.stop();
  fixture.cleanup();
});

/**
 * The item's desc.md on disk.
 *
 * @returns Its text.
 */
const desc = (): string => readFileSync(join(fixture.root, "backlog", "items", ITEM, "desc.md"), "utf8");

/**
 * Sends a message in the conversation and waits for the reply.
 *
 * @param chat - The conversation page.
 * @param text - The message.
 * @param n - The 0-based index of the reply.
 */
async function talk(chat: Page, text: string, n: number): Promise<void> {
  await chat.getByLabel("Your message").fill(text);
  await chat.getByLabel("Your message").press("Enter");
  await expect(chat.getByLabel("Claude").nth(n)).toContainText("You asked:", { timeout: 20_000 });
  await expect(chat.getByRole("button", { name: "Send" })).toBeVisible({ timeout: 20_000 });
}

test("auto-apply: the stored default, collapsed lines, a card with its reason, undo from the tray", async ({
  page,
}) => {
  // The default, set once on the settings page, is read back after a reload.
  await openApp(page, app, "/settings");
  const setting = page.getByLabel("Apply Claude's proposals automatically in item conversations");
  await expect(setting).not.toBeChecked({ timeout: 20_000 });
  await setting.check();
  await page.getByRole("button", { name: "Save settings" }).click();
  await expect(page.getByText("Settings saved")).toBeVisible({ timeout: 20_000 });
  await page.reload();
  await expect(page.getByLabel("Apply Claude's proposals automatically in item conversations")).toBeChecked({
    timeout: 20_000,
  });

  // The conversation's switch starts at the default; the texts say what the mode does.
  await openApp(page, app, `/items/${ITEM}/chat`);
  const toggle = page.getByRole("checkbox", { name: "Auto-apply" });
  await expect(toggle).toBeChecked({ timeout: 20_000 });
  await expect(page.getByRole("log", { name: "The conversation" })).toContainText(
    "with Auto-apply on they are applied as each reply ends",
  );

  // A reply with a section, a fields and a new-item proposal: applied without a click, in order.
  await talk(page, "Settle it. PROPOSE-DECISION PROPOSE-FIELDS PROPOSE-NEWITEM", 0);
  const decision = page.getByLabel("Proposal 1.1");
  const fields = page.getByLabel("Proposal 1.2");
  await expect(decision).toContainText("Auto-applied: Change a section - Decisions", { timeout: 20_000 });
  await expect(fields).toContainText("Auto-applied: Change fields - Severity, Effort", { timeout: 20_000 });
  await expect(page.getByLabel("Proposal 1.3")).toContainText(`Auto-applied: New Inbox item - ${CREATED}`, {
    timeout: 20_000,
  });
  expect(existsSync(join(fixture.root, "backlog", "items", CREATED, "desc.md"))).toBe(true);
  await expect(decision.getByRole("button", { name: "Apply", exact: true })).toHaveCount(0);
  await expect(decision.getByLabel("Changes")).toHaveCount(0);
  expect(desc()).toContain(DECISION);
  expect(desc()).toContain("severity: 4");
  // The collapsed line expands to the diff and collapses again.
  const open = decision.getByRole("button", { name: /Auto-applied: Change a section - Decisions/ });
  await expect(open).toHaveAttribute("aria-expanded", "false");
  await open.click();
  await expect(open).toHaveAttribute("aria-expanded", "true");
  await expect(decision.getByLabel("Changes")).toContainText("Keep the dialog modal");
  await open.click();
  await expect(decision.getByLabel("Changes")).toHaveCount(0);

  // The same decision again: the tool refuses it; it stays a card with the reason and its buttons.
  await talk(page, "again PROPOSE-DECISION", 1);
  const again = page.getByLabel("Proposal 2.1");
  await expect(again).toContainText("Not applied automatically:", { timeout: 20_000 });
  await expect(again).toContainText("already holds this text");
  await expect(again.getByRole("button", { name: "Dismiss" })).toBeVisible();
  expect(desc().split(DECISION)).toHaveLength(2);

  const result = await new AxeBuilder({ page }).withTags(["wcag2a", "wcag2aa", "wcag21aa"]).analyze();
  expect(
    result.violations.map((v) => `${v.id}: ${v.nodes.map((n) => n.target.join(" ")).join(" | ")}`),
  ).toEqual([]);

  // Undo in the change tray takes the automatic changes back, newest first.
  await page.getByRole("button", { name: /uncommitted change/ }).click();
  await page.getByRole("button", { name: "Undo", exact: true }).click();
  await expect
    .poll(() => existsSync(join(fixture.root, "backlog", "items", CREATED, "desc.md")), { timeout: 20_000 })
    .toBe(false);
  await page.getByRole("button", { name: "Undo", exact: true }).click();
  await expect.poll(() => desc().includes("severity: 4"), { timeout: 20_000 }).toBe(false);
  await page.getByRole("button", { name: "Undo", exact: true }).click();
  await expect.poll(() => desc().includes(DECISION), { timeout: 20_000 }).toBe(false);
  await page.keyboard.press("Escape");

  // Off for this conversation only: the next proposal waits as a card; the default stays on.
  await toggle.uncheck();
  await expect(toggle).not.toBeChecked({ timeout: 20_000 });
  await talk(page, "once more PROPOSE-DECISION", 2);
  const manual = page.getByLabel("Proposal 3.1");
  await expect(manual.getByRole("button", { name: "Apply", exact: true })).toBeVisible({ timeout: 20_000 });
  await expect(manual).not.toContainText("Auto-applied");
  expect(desc()).not.toContain(DECISION);
  await openApp(page, app, "/settings");
  await expect(page.getByLabel("Apply Claude's proposals automatically in item conversations")).toBeChecked({
    timeout: 20_000,
  });
});
