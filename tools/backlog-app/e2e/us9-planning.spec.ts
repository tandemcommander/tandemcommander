// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file End-to-end tests of feature 429 on Edge with the fake claude: the planning conversation
 * (hold for planning, proposals applied / edited / dismissed, the item showing the decision,
 * undo in the tray, release), attachments (chooser on the item page, preview, a pasted screenshot
 * in the composer naming it in the message, removal), the GitHub import page (the open issues
 * with their marks from a GitHub stand-in, a selected import with an edited area, a label
 * preview) and *Assess the issue (AI)*.
 */

import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import AxeBuilder from "@axe-core/playwright";
import { expect, test, type Page } from "@playwright/test";
import { APP_DIR, fixtureRepo, openApp, startApp, type App, type Fixture } from "./harness.ts";

let fixture: Fixture;
let app: App;

/** The fixture's open item of Next. */
const ITEM = "ftp-per-server-encoding-flag";

/** A small valid PNG (1 x 1, red). */
const PNG = Buffer.from(
  "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8DwHwAFBQIAX8jx0gAAAABJRU5ErkJggg==",
  "base64",
);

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
  user: { login: "reporter" },
  created_at: "2026-11-01T08:00:00Z",
  comments: 0,
  labels: labels.map((name) => ({ name })),
  ...extra,
});

test.use({ viewport: { width: 1600, height: 1000 } });

test.beforeEach(async () => {
  fixture = fixtureRepo();
  const gh = join(fixture.root, "..", `${fixture.root.split(/[\\/]/).pop()}-gh`);
  mkdirSync(gh, { recursive: true });
  const list = [
    issue(5, "Already imported", ["bug"]),
    issue(40, "Crash on paste into a zip", ["bug"]),
    issue(41, "A pull request", [], { pull_request: {} }),
    issue(42, "Dup", ["duplicate"]),
    issue(43, "Compare by content", ["enhancement", "triage"]),
  ];
  writeFileSync(
    join(gh, "repos_tandemcommander_tandemcommander_issues_state_open_per_page_100_page_1.json"),
    JSON.stringify(list),
  );
  writeFileSync(
    join(
      gh,
      "repos_tandemcommander_tandemcommander_issues_state_open_labels_triage_per_page_100_page_1.json",
    ),
    JSON.stringify([list[4]]),
  );
  for (const i of list)
    writeFileSync(
      join(gh, `repos_tandemcommander_tandemcommander_issues_${i.number}.json`),
      JSON.stringify(i),
    );
  app = await startApp(fixture.root, {
    BACKLOG_APP_CLAUDE: join(APP_DIR, "packages", "server", "test", "fixtures", "fake-claude-any.mjs"),
    BACKLOG_GITHUB_FIXTURE: gh,
    FAKE_CLAUDE_OUTPUT: JSON.stringify({
      type: "bug",
      severity: 6,
      area: "archives",
      who: "agent",
      summary: "Pasting into a ZIP crashes when the name has an exclamation mark.",
      reply: "Thanks - confirmed.",
    }),
  });
});

test.afterEach(() => {
  app.stop();
  fixture.cleanup();
});

/**
 * The item's desc.md on disk.
 *
 * @param slug - The item.
 * @returns Its text.
 */
const desc = (slug = ITEM): string =>
  readFileSync(join(fixture.root, "backlog", "items", slug, "desc.md"), "utf8");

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

test("planning: hold, proposals applied / edited / dismissed, the decision on the item, undo, release", async ({
  page,
}) => {
  await openApp(page, app, `/items/${ITEM}/chat`);
  await expect(page.getByRole("heading", { level: 1 })).toContainText("FTP per-server encoding flag", {
    timeout: 20_000,
  });
  // Hold for planning: the item is blocked with the reason "being planned".
  await page.getByRole("button", { name: "Hold for planning" }).click();
  await expect(page.getByRole("button", { name: "Planned - release" })).toBeVisible({ timeout: 20_000 });
  expect(desc()).toContain("status: blocked");
  expect(desc()).toContain("reason: being planned");
  // A reply with two section proposals and a fields proposal.
  await talk(page, "Let us settle it. PROPOSE-TWO PROPOSE-FIELDS", 0);
  const first = page.getByLabel("Proposal 1.1");
  await expect(first).toBeVisible({ timeout: 20_000 });
  await expect(first).toContainText("Adds to Decisions");
  await expect(page.getByLabel("Proposal 1.2")).toContainText("Replaces Expected");
  await expect(page.getByLabel("Proposal 1.3")).toContainText("Severity");
  // Apply the decision as proposed.
  await first.getByRole("button", { name: "Apply", exact: true }).click();
  await expect(first).toContainText("applied", { timeout: 20_000 });
  expect(desc()).toContain("- Keep the dialog modal - the maintainer decided (2026-11-29)");
  // The applied card shows what it changed, once (review 429: it diffed against the item now).
  expect((await first.getByLabel("Changes").innerText()).match(/Keep the dialog modal/g)).toHaveLength(1);
  // Edit the Expected proposal, then apply.
  const second = page.getByLabel("Proposal 1.2");
  await second.getByRole("button", { name: "Edit then apply" }).click();
  const editor = page.getByRole("dialog", { name: "Edit the proposal, then apply" });
  await editor.getByLabel("The new text of Expected").fill("The probe row Y passes - edited.");
  await editor.getByRole("button", { name: "Apply" }).click();
  await expect(second).toContainText("applied", { timeout: 20_000 });
  expect(desc()).toContain("The probe row Y passes - edited.");
  // Clearing a field in the editor keeps its input (review 429: the field vanished).
  const third = page.getByLabel("Proposal 1.3");
  await third.getByRole("button", { name: "Edit then apply" }).click();
  const fieldsEditor = page.getByRole("dialog", { name: "Edit the proposal, then apply" });
  await fieldsEditor.getByLabel("Severity").fill("");
  await expect(fieldsEditor.getByLabel("Severity")).toBeVisible();
  await fieldsEditor.getByLabel("Severity").fill("3");
  await fieldsEditor.getByRole("button", { name: "Cancel" }).click();
  // Dismiss the fields proposal: nothing changes.
  await third.getByRole("button", { name: "Dismiss" }).click();
  await expect(third).toContainText("dismissed", { timeout: 20_000 });
  expect(desc()).not.toContain("severity: 4");
  // The decisions show in the window's header.
  await expect(page.getByRole("region", { name: "Decisions" })).toContainText("Keep the dialog modal", {
    timeout: 20_000,
  });
  // The next message tells Claude what happened (seen in the fake's echo of the first line).
  await talk(page, "What now?", 1);
  // Release.
  await page.getByRole("button", { name: "Planned - release" }).click();
  await expect(page.getByRole("button", { name: "Hold for planning" })).toBeVisible({ timeout: 20_000 });
  expect(desc()).toContain("status: open");
  // The item page: decisions highlighted, no open proposal left.
  await openApp(page, app, `/items/${ITEM}`);
  await expect(page.getByRole("region", { name: "Decisions" })).toContainText("Keep the dialog modal", {
    timeout: 20_000,
  });
  await expect(page.getByText(/proposals? you have not applied/)).toHaveCount(0);
  const result = await new AxeBuilder({ page }).withTags(["wcag2a", "wcag2aa", "wcag21aa"]).analyze();
  expect(
    result.violations.map((v) => `${v.id}: ${v.nodes.map((n) => n.target.join(" ")).join(" | ")}`),
  ).toEqual([]);
});

test("attachments: chooser, preview, a pasted screenshot named in the message, removal", async ({ page }) => {
  await openApp(page, app, `/items/${ITEM}`);
  const section = page.getByRole("region", { name: "Attachments" });
  await expect(section).toContainText("Attachments (0)", { timeout: 20_000 });
  await section.getByLabel("Choose files to attach").setInputFiles([
    { name: "shot.png", mimeType: "image/png", buffer: PNG },
    { name: "log.txt", mimeType: "text/plain", buffer: Buffer.from("line one\nline two\n") },
  ]);
  await expect(section).toContainText("Attachments (2)", { timeout: 20_000 });
  expect(
    readFileSync(join(fixture.root, "backlog", "items", ITEM, "attachments", "shot.png")).equals(PNG),
  ).toBe(true);
  // The text attachment previews as text.
  await section.getByRole("button", { name: "log.txt", exact: true }).click();
  await expect(page.getByRole("dialog", { name: "log.txt" })).toContainText("line two", { timeout: 20_000 });
  await page.getByRole("dialog", { name: "log.txt" }).getByRole("button", { name: "Close" }).first().click();
  // The image previews as an image from a blob URL.
  await section.getByRole("button", { name: "shot.png", exact: true }).click();
  const img = page.getByRole("dialog", { name: "shot.png" }).getByRole("img", { name: "shot.png" });
  await expect(img).toBeVisible({ timeout: 20_000 });
  expect(await img.getAttribute("src")).toMatch(/^blob:/);
  await page.keyboard.press("Escape");
  // The same name again asks: keep both.
  await section
    .getByLabel("Choose files to attach")
    .setInputFiles([{ name: "SHOT.png", mimeType: "image/png", buffer: PNG }]);
  await page
    .getByRole("dialog", { name: "An attachment of this name exists" })
    .getByRole("button", { name: "Keep both" })
    .click();
  await expect(section).toContainText("SHOT (2).png", { timeout: 20_000 });
  // A pasted screenshot in the conversation becomes an attachment named in the message.
  await openApp(page, app, `/items/${ITEM}/chat`);
  const box = page.getByLabel("Your message");
  await box.click();
  await page.evaluate(async (b64) => {
    const bytes = Uint8Array.from(atob(b64), (c) => c.charCodeAt(0));
    const file = new File([bytes], "image.png", { type: "image/png" });
    const data = new DataTransfer();
    data.items.add(file);
    const target = document.querySelector('textarea[aria-label="Your message"]')!;
    target.dispatchEvent(
      new ClipboardEvent("paste", { clipboardData: data, bubbles: true, cancelable: true }),
    );
    await new Promise((r) => setTimeout(r, 10));
  }, PNG.toString("base64"));
  const chips = page.getByLabel("Attached to the next message");
  await expect(chips).toContainText(/pasted-\d{8}-\d{9}\.png/, { timeout: 20_000 });
  await talk(page, "What does the screenshot show?", 0);
  await expect(page.getByLabel("Attached").first()).toContainText(/pasted-\d{8}-\d{9}\.png/);
  // Removal from the item page.
  await openApp(page, app, `/items/${ITEM}`);
  await page
    .getByRole("region", { name: "Attachments" })
    .getByRole("button", { name: "Remove log.txt" })
    .click();
  await expect(page.getByRole("region", { name: "Attachments" })).not.toContainText("log.txt", {
    timeout: 20_000,
  });
});

test("GitHub import: the open issues with their marks, a selected import, a label preview, the assessment", async ({
  page,
}) => {
  await openApp(page, app, "/backlog/inbox");
  await page.getByRole("link", { name: "Import from GitHub" }).first().click();
  const table = page.getByRole("table", { name: "Open issues" });
  await expect(table).toBeVisible({ timeout: 30_000 });
  await expect(table.getByRole("row", { name: "Issue 41", exact: true })).toContainText(
    "skipped: a pull request",
  );
  await expect(table.getByRole("row", { name: "Issue 42", exact: true })).toContainText(
    "skipped: labelled duplicate",
  );
  await expect(table.getByRole("row", { name: "Issue 5", exact: true })).toContainText("ship-network-plugin");
  await expect(table.getByRole("row", { name: "Issue 40", exact: true })).toContainText("new");
  // Import #40 with another area.
  await table.getByLabel("Select issue 40").check();
  await table.getByLabel("Area of issue 40").selectOption("archives");
  await page.getByRole("button", { name: /Import selected \(1\)/ }).click();
  const results = page.getByLabel("Import results");
  await expect(results).toContainText("#40", { timeout: 30_000 });
  const link = results.getByRole("link");
  const slug = (await link.textContent())!.trim();
  expect(desc(slug)).toContain("source: github#40");
  expect(desc(slug)).toContain("area: archives");
  // The list marks it imported after reading again.
  await expect(
    page.getByRole("table", { name: "Open issues" }).getByRole("row", { name: "Issue 40", exact: true }),
  ).toContainText(slug, {
    timeout: 30_000,
  });
  // A label preview writes nothing.
  await page.getByLabel("Label").fill("triage");
  await page.getByRole("button", { name: "Preview", exact: true }).click();
  await expect(page.getByRole("list", { name: "Preview" })).toContainText("would import #43", {
    timeout: 30_000,
  });
  // The assessment of the imported item.
  await link.click();
  await page.getByRole("button", { name: "More actions" }).click();
  await page.getByRole("menuitem", { name: /Assess the issue/ }).click();
  const dialog = page.getByRole("dialog", { name: /Assess GitHub issue #40/ });
  await expect(dialog.getByLabel("Problem (from the issue)")).toHaveValue(/exclamation mark/, {
    timeout: 30_000,
  });
  await dialog.getByRole("button", { name: "Apply the assessment" }).click();
  await expect(dialog).toHaveCount(0, { timeout: 20_000 });
  expect(desc(slug)).toContain("Pasting into a ZIP crashes");
  expect(desc(slug)).toContain("severity: 6");
});
