// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Changing routes of the backlog (contracts/http-api.md, *Backlog (change)* and *Change
 * tray*; user stories 3, 4 and 6).
 *
 * Every route validates its body with the shared schema, then runs inside the write queue: edit
 * lock, gate, revision check, the backlog tool with the user's texts on stdin, and a tray entry
 * with the files the tool wrote. The application never writes a backlog file itself, except the
 * undo of its own uncommitted change (FR-022).
 */

import { Hono, type Context } from "hono";
import {
  admittingSection,
  ApiError,
  BlockRequestSchema,
  BodyRequestSchema,
  BulkRequestSchema,
  CloseRequestSchema,
  CommitRequestSchema,
  ConfirmRequestSchema,
  DecideRequestSchema,
  AttachmentRemoveRequestSchema,
  AttachmentUploadRequestSchema,
  ATTACHMENT_MAX_FILE,
  GithubBatchImportRequestSchema,
  ImportRequestSchema,
  LogRequestSchema,
  MoveRequestSchema,
  NewItemRequestSchema,
  OrderRequestSchema,
  ReplyRequestSchema,
  SetFieldsRequestSchema,
  StepRequestSchema,
  UnblockRequestSchema,
  UndoRequestSchema,
  VerifyRequestSchema,
  type Change,
  type ChangeResult,
  type ItemRow,
  type SectionName,
} from "@backlog-app/shared";
import type { Services } from "../services.ts";
import { type Base, type StagedChange } from "../backlog/write-queue.ts";
import { toolPosition } from "../backlog/positions.ts";
import { toolChangeForTray } from "../backlog/tray.ts";
import type { ToolChange } from "../backlog/tool.ts";
import { resolveRef } from "../repo/git.ts";
import { param, readBody, SLUG_PATTERN } from "./common.ts";

/** The tool's short name of each section (`--section`). */
export const SECTION_ARG: Record<SectionName, string> = {
  "In progress": "progress",
  Next: "next",
  "Decisions for the maintainer": "decisions",
  "Person steps": "person",
  Inbox: "inbox",
  Parked: "parked",
  Rejected: "rejected",
};

/** Body sections `body` may edit, by their names in the item format. */
const BODY_SECTIONS = new Set([
  "Problem",
  "Evidence",
  "Expected",
  "Decisions",
  "Approach",
  "Notes",
  "Question",
  "Options",
  "Recommendation",
  "Steps",
]);

/** One operation of the queue: what to run and how to describe it. */
interface Operation {
  /** Tray operation kind. */
  operation: Change["operation"];
  /** The tool's arguments (validated values only). */
  args: string[];
  /** Texts for `--input-json -`. */
  texts?: Record<string, unknown>;
  /** One line for the tray (`slug: Inbox -> Next #11`). */
  summary: string;
  /** The maintainer's reason. */
  reason?: string | null;
  /** Called with the tool's result (feature 429: the stored attachment name). */
  onResult?: (result: ToolChange) => void;
}

/**
 * Formats a header value for `set key=value` (lists as `a,b` or `[]`).
 *
 * @param value - The value.
 * @returns The text.
 */
function setValue(value: string | number | string[]): string {
  if (Array.isArray(value)) return value.length ? value.join(",") : "[]";
  return String(value);
}

/**
 * Creates the changing routes.
 *
 * @param services - The server's services.
 * @returns The routes, mounted under `/api`.
 */
export function backlogWriteRoutes(services: Services): Hono {
  const app = new Hono();
  const { queue, tray, tool } = services;

  /**
   * Runs one or more tool operations in the queue and records them in the tray.
   *
   * @param purpose - For the edit lock.
   * @param base - The view's revisions.
   * @param slug - The item of `base.item`.
   * @param operations - The operations, in order (a later one runs only if the earlier ones did).
   * @returns The answer of the route.
   */
  const apply = async (
    purpose: string,
    base: Base,
    slug: string | null,
    operations: Operation[],
  ): Promise<ChangeResult> => {
    const answer = await queue.run(purpose, base, slug, async (ctx) => {
      let last: StagedChange | null = null;
      const findings: ChangeResult["findings"] = [];
      const notices: string[] = [];
      for (const op of operations) {
        const { result, before } = await toolChangeForTray(
          tray,
          tool,
          op.args,
          op.texts ?? {},
          {
            operation: op.operation,
            slugs: slug ? [slug] : [],
            summary: op.summary,
            reason: op.reason ?? null,
          },
          ctx.root,
        );
        op.onResult?.(result);
        findings.push(...result.findings);
        notices.push(...result.notices);
        last = ctx.stage({
          operation: op.operation,
          slugs: result.slugs.length ? result.slugs : slug ? [slug] : [],
          summary: op.summary,
          reason: op.reason ?? null,
          before,
          written: result.written,
          findings: result.findings,
        });
        // A written change with check findings stops the chain: never build on a broken state.
        if (result.findings.length > 0) break;
      }
      const itemSlug = last?.slugs[0] ?? slug;
      return {
        last,
        findings,
        notices,
        channel: ctx.channel,
        board: ctx.hashOf("backlog/BACKLOG.md") ?? "",
        item: itemSlug ? ctx.hashOf(`backlog/items/${itemSlug}/desc.md`) : null,
      };
    });
    // The queue filled in the tray entry (state, commit) before it answered.
    const change: Change | null = answer.last?.change ?? null;
    return {
      ok: true,
      findings: answer.findings,
      notices: answer.notices,
      change,
      board: answer.board,
      item: answer.item,
      channel: answer.channel,
      commit: change?.commit ?? null,
    };
  };

  /**
   * Refuses a change of the item a run works on before anything runs (the queue would also
   * catch it by the file's hash, with a less telling message).
   *
   * @param slug - The item.
   * @throws ApiError `frozen-item`.
   */
  const assertNotFrozen = (slug: string): void => {
    const frozen = services.gate().frozenSlug;
    if (frozen === slug) {
      throw new ApiError(
        "frozen-item",
        `${slug} is the item a run works on - it is never changed by the app meanwhile`,
      );
    }
  };

  /**
   * The slug of a changing route (never the frozen item).
   *
   * @param c - The request context.
   * @returns The validated slug.
   */
  const slugOf = (c: Context): string => {
    const slug = param(c.req.param("slug"), SLUG_PATTERN, "item");
    assertNotFrozen(slug);
    return slug;
  };

  /**
   * The tool's position for a position the page counted (feature 414, review 2 / 3).
   *
   * @param section - The target section.
   * @param position - The page's 1-based position, or undefined (the end).
   * @param moved - The item being placed, if it exists already.
   * @returns The position for `--position`.
   */
  const toolPositionIn = (
    section: SectionName,
    position: number | undefined,
    moved?: string,
  ): Promise<number | undefined> => toolPosition(services, section, position, moved);

  /**
   * The section an item belongs in after its type / who change (where a position given with the
   * change counts).
   *
   * @param slug - The item.
   * @param type - The new type, if it changes.
   * @param who - The new who, if it changes.
   * @returns The section, or null when the item is not on the board.
   */
  const sectionAfter = async (slug: string, type?: string, who?: string): Promise<SectionName | null> => {
    for (const section of (await services.read.snapshot()).rawBoard.sections) {
      const row = section.rows.find((r): r is ItemRow => r.kind === "item" && r.slug === slug);
      if (row) return admittingSection({ type: type ?? row.type, who: who ?? row.who });
    }
    return null;
  };

  /**
   * The tool's position for a position given with a type / who change.
   *
   * @param slug - The item.
   * @param position - The page's position, or undefined.
   * @param type - The new type, if it changes.
   * @param who - The new who, if it changes.
   * @returns The position for the tool.
   */
  const toolPositionAfter = async (
    slug: string,
    position: number | undefined,
    type?: string,
    who?: string,
  ): Promise<number | undefined> => {
    if (position === undefined) return position;
    const section = await sectionAfter(slug, type, who);
    return section ? toolPositionIn(section, position, slug) : position;
  };

  // --- items (user story 3) ---
  app.post("/items/:slug/fields", async (c) => {
    const slug = slugOf(c);
    const body = await readBody(c, SetFieldsRequestSchema);
    const pairs = Object.entries(body.set)
      .filter(([key]) => key !== "title")
      .map(([key, value]) => `${key}=${setValue(value)}`);
    const texts: Record<string, unknown> = {};
    if (typeof body.set["title"] === "string") texts["title"] = body.set["title"];
    if (body.reason) texts["log"] = body.reason;
    const changed = Object.keys(body.set).join(", ");
    const setType = body.set["type"];
    const setWho = body.set["who"];
    const position = await toolPositionAfter(
      slug,
      body.position,
      typeof setType === "string" ? setType : undefined,
      typeof setWho === "string" ? setWho : undefined,
    );
    return c.json(
      await apply(`set ${changed} of ${slug}`, body.base, slug, [
        {
          operation: "set",
          args: ["set", slug, ...pairs, ...(position ? ["--position", String(position)] : [])],
          texts,
          summary: `${slug}: set ${Object.entries(body.set)
            .map(([k, v]) => `${k}=${setValue(v)}`)
            .join(", ")}`,
          reason: body.reason ?? null,
        },
      ]),
    );
  });

  app.post("/items/:slug/move", async (c) => {
    const slug = slugOf(c);
    const body = await readBody(c, MoveRequestSchema);
    const operation: Change["operation"] =
      body.section === "Parked" ? "park" : body.section === "Rejected" ? "reject" : "move";
    const position = await toolPositionIn(body.section, body.position, slug);
    return c.json(
      await apply(`move ${slug} to ${body.section}`, body.base, slug, [
        {
          operation,
          args: [
            "move",
            slug,
            "--section",
            SECTION_ARG[body.section],
            ...(position ? ["--position", String(position)] : []),
          ],
          texts: body.reason ? { reason: body.reason } : {},
          summary: `${slug}: -> ${body.section}${body.position ? ` #${body.position}` : ""}`,
          reason: body.reason ?? null,
        },
      ]),
    );
  });

  app.post("/sections/:section/order", async (c) => {
    const name = Object.entries(SECTION_ARG).find(([, arg]) => arg === c.req.param("section"))?.[0] as
      SectionName | undefined;
    if (!name) throw new ApiError("not-found", "no such section");
    const body = await readBody(c, OrderRequestSchema);
    const frozen = services.gate().frozenSlug;
    if (frozen && body.order.includes(frozen)) assertNotFrozen(frozen);
    // The running item is shown in In progress, so the page's order of its section lacks it; the
    // tool wants every row: it goes back where the files have it (feature 371).
    let order = body.order;
    if (frozen) {
      const raw = (await services.read.snapshot()).rawBoard.sections.find((s) => s.name === name)?.rows ?? [];
      const slugs = raw.filter((r): r is ItemRow => r.kind === "item").map((r) => r.slug);
      const at = slugs.indexOf(frozen);
      if (at >= 0) order = [...order.slice(0, at), frozen, ...order.slice(at)];
    }
    return c.json(
      await apply(`reorder ${name}`, body.base, null, [
        {
          operation: "reorder",
          args: ["reorder", "--section", SECTION_ARG[name]],
          texts: { order },
          summary: `${name} reordered`,
        },
      ]),
    );
  });

  app.post("/items/:slug/block", async (c) => {
    const slug = slugOf(c);
    const body = await readBody(c, BlockRequestSchema);
    return c.json(
      await apply(`block ${slug}`, body.base, slug, [
        {
          operation: "block",
          args: ["block", slug],
          texts: { reason: body.reason },
          summary: `${slug}: blocked`,
          reason: body.reason,
        },
      ]),
    );
  });

  app.post("/items/:slug/unblock", async (c) => {
    const slug = slugOf(c);
    const body = await readBody(c, UnblockRequestSchema);
    return c.json(
      await apply(`unblock ${slug}`, body.base, slug, [
        {
          operation: "unblock",
          args: ["unblock", slug],
          texts: body.note ? { note: body.note } : {},
          summary: `${slug}: unblocked`,
          reason: body.note ?? null,
        },
      ]),
    );
  });

  // --- items (user story 4) ---
  app.post("/items/:slug/close", async (c) => {
    const slug = slugOf(c);
    const body = await readBody(c, CloseRequestSchema);
    return c.json(
      await apply(`close ${slug}`, body.base, slug, [
        {
          operation: "close",
          args: ["remove", slug],
          texts: { reason: body.reason },
          summary: `${slug}: closed`,
          reason: body.reason,
        },
      ]),
    );
  });

  app.post("/items/:slug/body/:section", async (c) => {
    const slug = slugOf(c);
    const section = c.req.param("section");
    if (!BODY_SECTIONS.has(section)) throw new ApiError("not-found", "no such body section");
    const body = await readBody(c, BodyRequestSchema);
    const texts: Record<string, unknown> = body.remove ? { remove: true } : { markdown: body.markdown ?? "" };
    if (body.log) texts["log"] = body.log;
    return c.json(
      await apply(`edit ${section} of ${slug}`, body.base, slug, [
        {
          operation: "body",
          args: ["body", slug, "--section", section],
          texts,
          summary: `${slug}: ${body.remove ? "removed" : "edited"} ${section}`,
          reason: body.log ?? null,
        },
      ]),
    );
  });

  // --- attachments (feature 429) ---
  app.post("/items/:slug/attachments", async (c) => {
    const slug = slugOf(c);
    const body = await readBody(c, AttachmentUploadRequestSchema);
    // The tool checks the name and the limits; the size is checked here too, so a file above the
    // limit is refused before the bytes go through a process.
    const size = Math.floor((body.base64.replace(/=+$/, "").length * 3) / 4);
    if (size > ATTACHMENT_MAX_FILE) {
      throw new ApiError(
        "too-large",
        `attachment ${body.name} is ${size} bytes - the limit is ${ATTACHMENT_MAX_FILE} bytes (10 MB) per file`,
      );
    }
    let stored = body.name;
    const result = await apply(`attach ${body.name} to ${slug}`, body.base, slug, [
      {
        operation: "attach",
        // `--name=<value>`: a name that starts with '-' is never taken for an option.
        args: ["attach", slug, `--name=${body.name}`, "--on-collision", body.onCollision],
        texts: { base64: body.base64 },
        summary: `${slug}: attached ${body.name}`,
        reason: null,
        onResult(r) {
          stored = r.attachment ?? body.name;
          // the tray says what happened: the stored name, and replaced when it was (final check)
          const replaced = r.notices.includes(`replaced ${stored}`);
          this.summary = `${slug}: ${replaced ? "replaced" : "attached"} ${stored}`;
        },
      },
    ]);
    return c.json({ ...result, name: stored });
  });

  app.post("/items/:slug/attachments/:name/remove", async (c) => {
    const slug = slugOf(c);
    const name = c.req.param("name");
    if (!name || name.length > 200) throw new ApiError("invalid-request", "no attachment name");
    const body = await readBody(c, AttachmentRemoveRequestSchema);
    return c.json(
      await apply(`remove ${name} of ${slug}`, body.base, slug, [
        {
          operation: "detach",
          args: ["detach", slug, `--name=${name}`],
          summary: `${slug}: removed attachment ${name}`,
          reason: null,
        },
      ]),
    );
  });

  app.post("/items/:slug/steps/:n", async (c) => {
    const slug = slugOf(c);
    const n = param(c.req.param("n"), /^[1-9]\d{0,2}$/, "step");
    const body = await readBody(c, StepRequestSchema);
    return c.json(
      await apply(`step ${n} of ${slug}`, body.base, slug, [
        {
          operation: "step",
          args: ["step", slug, n, body.done ? "--done" : "--undone"],
          texts: body.note ? { note: body.note } : {},
          summary: `${slug}: step ${n} ${body.done ? "done" : "reopened"}`,
          reason: body.note ?? null,
        },
      ]),
    );
  });

  app.post("/items/:slug/decide", async (c) => {
    const slug = slugOf(c);
    const body = await readBody(c, DecideRequestSchema);
    const { then } = body;
    let action: string;
    switch (then.action) {
      case "move":
        if (!then.section) throw new ApiError("invalid-request", "a move needs a section");
        {
          const position = await toolPositionIn(then.section, then.position, slug);
          action = `move:${SECTION_ARG[then.section]}${position ? `@${position}` : ""}`;
        }
        break;
      case "set-type":
        if (!then.type) throw new ApiError("invalid-request", "set-type needs a type");
        {
          const position = await toolPositionAfter(slug, then.position, then.type, then.who);
          action = `set-type:${then.type}${then.who ? `,who:${then.who}` : ""}${position ? `@${position}` : ""}`;
        }
        break;
      default:
        action = then.action;
    }
    const args = ["decide", slug, "--option", body.option, "--then", action];
    if (then.type && (then.action === "move" || then.action === "keep")) args.push("--type", then.type);
    return c.json(
      await apply(`decide ${slug}`, body.base, slug, [
        {
          operation: "decide",
          args,
          texts: { decision: body.decision },
          summary: `${slug}: decided ${body.option} (${action})`,
          reason: body.decision,
        },
      ]),
    );
  });

  app.post("/items/:slug/reply", async (c) => {
    const slug = slugOf(c);
    const body = await readBody(c, ReplyRequestSchema);
    return c.json(
      await apply(`reply of ${slug}`, body.base, slug, [
        {
          operation: "reply",
          args: ["reply", slug, "--state", body.state],
          summary: `${slug}: reply ${body.state}`,
        },
      ]),
    );
  });

  app.post("/items/:slug/log", async (c) => {
    const slug = slugOf(c);
    const body = await readBody(c, LogRequestSchema);
    return c.json(
      await apply(`log on ${slug}`, body.base, slug, [
        {
          operation: "log",
          args: ["log", slug],
          texts: { text: body.text },
          summary: `${slug}: log line`,
          reason: body.text,
        },
      ]),
    );
  });

  app.post("/items/:slug/verify", async (c) => {
    const slug = slugOf(c);
    const body = await readBody(c, VerifyRequestSchema);
    const main = await resolveRef(services.ctx.repo.root, "main");
    if (!main) throw new ApiError("refused", "there is no main branch to verify against");
    return c.json(
      await apply(`verify ${slug}`, body.base, slug, [
        {
          operation: "verify",
          args: ["verify", slug, "--commit", main.slice(0, 12)],
          texts: body.note ? { note: body.note } : {},
          summary: `${slug}: verified at ${main.slice(0, 8)}`,
          reason: body.note ?? null,
        },
      ]),
    );
  });

  app.post("/items", async (c) => {
    const body = await readBody(c, NewItemRequestSchema);
    const args = ["new", "--type", body.type, "--severity", String(body.severity), "--area", body.area];
    if (body.who) args.push("--who", body.who);
    if (body.effort) args.push("--effort", body.effort);
    if (body.source) args.push("--source", body.source);
    if (body.related?.length) args.push("--related", body.related.join(","));
    if (body.dependsOn?.length) args.push("--depends-on", body.dependsOn.join(","));
    if (body.slug) args.push("--slug", body.slug);
    const texts: Record<string, unknown> = { title: body.title };
    for (const key of [
      "problem",
      "evidence",
      "expected",
      "approach",
      "notes",
      "question",
      "options",
      "recommendation",
      "steps",
    ] as const) {
      if (body[key]) texts[key] = body[key];
    }
    // The new item is placed in a second operation, once its slug is known.
    const placePosition = body.place
      ? await toolPositionIn(body.place.section, body.place.position)
      : undefined;
    const answer = await queue.run(`new item ${body.title.slice(0, 40)}`, body.base, null, async (ctx) => {
      const before = tray.snapshot(ctx.root);
      const created = await tool.change(args, texts, { root: ctx.root });
      const slug = created.slugs[0] ?? "";
      let last = ctx.stage({
        operation: "new",
        slugs: created.slugs,
        summary: `${slug}: created in Inbox`,
        reason: null,
        before,
        written: created.written,
        findings: created.findings,
      });
      const findings = [...created.findings];
      const notices = [...created.notices];
      if (body.place && body.place.section !== "Inbox" && created.findings.length === 0) {
        const beforeMove = tray.snapshot(ctx.root);
        const moved = await tool.change(
          [
            "move",
            slug,
            "--section",
            SECTION_ARG[body.place.section],
            ...(placePosition ? ["--position", String(placePosition)] : []),
          ],
          {},
          { root: ctx.root },
        );
        findings.push(...moved.findings);
        notices.push(...moved.notices);
        last = ctx.stage({
          operation: "move",
          slugs: [slug],
          summary: `${slug}: -> ${body.place.section}${body.place.position ? ` #${body.place.position}` : ""}`,
          reason: null,
          before: beforeMove,
          written: moved.written,
          findings: moved.findings,
        });
      }
      return {
        last,
        findings,
        notices,
        channel: ctx.channel,
        board: ctx.hashOf("backlog/BACKLOG.md") ?? "",
        item: ctx.hashOf(`backlog/items/${slug}/desc.md`),
      };
    });
    const change = answer.last.change;
    const result: ChangeResult = {
      ok: true,
      findings: answer.findings,
      notices: answer.notices,
      change,
      board: answer.board,
      item: answer.item,
      channel: answer.channel,
      commit: change?.commit ?? null,
    };
    return c.json(result);
  });

  app.post("/import-github", async (c) => {
    const body = await readBody(c, ImportRequestSchema);
    if ((body.number === undefined) === (body.label === undefined)) {
      throw new ApiError("invalid-request", "give either an issue number or a label");
    }
    const args = ["import-github"];
    if (body.number !== undefined) args.push(String(body.number));
    else args.push(`--label=${body.label!}`);
    if (body.area) args.push(`--area=${body.area}`);
    if (body.severity !== undefined) args.push("--severity", String(body.severity));
    if (body.type && body.number !== undefined) args.push(`--type=${body.type}`);
    if (body.dryRun) {
      // Feature 429: a preview writes nothing, so it needs no edit lock and leaves no tray entry;
      // the tool's per-issue lines come back as notices.
      if (body.number !== undefined) throw new ApiError("invalid-request", "a preview is for a label");
      args.push("--dry-run");
      const preview = await tool.change(args, {});
      const board = (await services.read.snapshot()).board.revision;
      return c.json({
        ok: true,
        findings: [],
        notices: preview.notices,
        change: null,
        board,
        item: null,
        channel: "tray",
        commit: null,
      } satisfies ChangeResult);
    }
    return c.json(
      await apply(`import GitHub ${body.number ?? body.label}`, body.base, null, [
        {
          operation: "import",
          args,
          summary: `imported GitHub ${body.number !== undefined ? `#${body.number}` : `label ${body.label}`}`,
        },
      ]),
    );
  });

  // Feature 429, user story 5: several issues, each with its own area / type / severity, one tool
  // call and one tray entry per issue (undo per issue). A refusal of one (already imported, a pull
  // request, GitHub not answering) does not stop the others.
  app.post("/import-github/batch", async (c) => {
    const body = await readBody(c, GithubBatchImportRequestSchema);
    const results: { number: number; ok: boolean; slug: string | null; refused: string | null }[] = [];
    let last: ChangeResult | null = null;
    let first = true;
    for (const issue of body.issues) {
      try {
        // The view's board revision is checked with the first import; the later ones follow the
        // app's own changes (as the bulk changes do).
        const base = first ? body.base : {};
        first = false;
        let created: string | null = null;
        last = await apply(`import GitHub #${issue.number}`, base, null, [
          {
            operation: "import",
            args: [
              "import-github",
              String(issue.number),
              `--area=${issue.area}`,
              `--type=${issue.type}`,
              "--severity",
              String(issue.severity),
            ],
            summary: `imported GitHub #${issue.number}`,
            onResult: (r) => {
              created = r.slugs[0] ?? null;
            },
          },
        ]);
        results.push({ number: issue.number, ok: true, slug: created, refused: null });
      } catch (error) {
        if (error instanceof ApiError && (error.code === "refused" || error.code === "tool-failed")) {
          results.push({ number: issue.number, ok: false, slug: null, refused: error.message });
          continue;
        }
        // Anything else (the gate closed, changed underneath): this and the later issues are not
        // imported; the answer still lists what was (review 429).
        const why = error instanceof Error ? error.message : String(error);
        for (const rest of body.issues.slice(body.issues.indexOf(issue))) {
          results.push({ number: rest.number, ok: false, slug: null, refused: `not imported: ${why}` });
        }
        break;
      }
    }
    const board = (await services.read.snapshot()).board.revision;
    return c.json({
      ok: results.some((r) => r.ok),
      findings: last?.findings ?? [],
      notices: last?.notices ?? [],
      change: last?.change ?? null,
      board: last?.board ?? board,
      item: null,
      channel: last?.channel ?? "tray",
      commit: last?.commit ?? null,
      results,
    });
  });

  // --- bulk changes (user story 6) ---
  app.post("/bulk", async (c) => {
    const body = await readBody(c, BulkRequestSchema);
    const results: { slug: string; ok: boolean; refused?: string; findings?: unknown[] }[] = [];
    // One queued operation per item, each validated by the tool on its own. The view's board
    // revision is checked with the first item (the later ones follow the app's own changes): a
    // bulk change on a stale view is refused before anything is written, like every other change.
    let first = true;
    const frozen = services.gate().frozenSlug;
    for (const slug of body.slugs) {
      const { operation } = body;
      if (slug === frozen) {
        // The item a run works on is skipped with a refusal, the rest of the bulk change goes on.
        results.push({
          slug,
          ok: false,
          refused: `${slug} is the item a run works on - never changed meanwhile`,
        });
        continue;
      }
      let op: Operation;
      switch (operation.kind) {
        case "block":
          op = {
            operation: "block",
            args: ["block", slug],
            texts: { reason: operation.reason },
            summary: `${slug}: blocked`,
            reason: operation.reason,
          };
          break;
        case "unblock":
          op = {
            operation: "unblock",
            args: ["unblock", slug],
            texts: operation.note ? { note: operation.note } : {},
            summary: `${slug}: unblocked`,
          };
          break;
        case "move":
          op = {
            operation:
              operation.section === "Parked" ? "park" : operation.section === "Rejected" ? "reject" : "move",
            args: ["move", slug, "--section", SECTION_ARG[operation.section]],
            texts: operation.reason ? { reason: operation.reason } : {},
            summary: `${slug}: -> ${operation.section}`,
            reason: operation.reason ?? null,
          };
          break;
        case "set":
          op = {
            operation: "set",
            // The title is the user's text: it goes on stdin like in `/fields`, never into the
            // arguments (review S4; contract: user text reaches the tools only as JSON on stdin).
            args: [
              "set",
              slug,
              ...Object.entries(operation.set)
                .filter(([k]) => k !== "title")
                .map(([k, v]) => `${k}=${setValue(v)}`),
            ],
            texts: {
              ...(typeof operation.set["title"] === "string" ? { title: operation.set["title"] } : {}),
              ...(operation.reason ? { log: operation.reason } : {}),
            },
            summary: `${slug}: set ${Object.keys(operation.set).join(", ")}`,
            reason: operation.reason ?? null,
          };
          break;
      }
      try {
        const base = first ? { ...(body.base.board ? { board: body.base.board } : {}) } : {};
        first = false;
        const answer = await apply(`bulk ${operation.kind} ${slug}`, base, slug, [op]);
        results.push({ slug, ok: true, findings: answer.findings });
      } catch (error) {
        // A stale view or a closed gate refuses the whole bulk change, not just this item.
        if (
          error instanceof ApiError &&
          (error.code === "changed-underneath" || error.code === "gate-closed")
        ) {
          if (results.length === 0) throw error;
          results.push({ slug, ok: false, refused: error.message });
          break;
        }
        results.push({ slug, ok: false, refused: error instanceof Error ? error.message : String(error) });
      }
    }
    return c.json({ results });
  });

  // --- check fixes and the stale lock ---
  app.post("/check/sync", async (c) =>
    c.json(
      await apply("sync the overview", {}, null, [
        { operation: "sync", args: ["sync"], summary: "overview synced" },
      ]),
    ),
  );

  app.post("/lock/release-stale", async (c) => {
    const { confirm } = await readBody(c, ConfirmRequestSchema);
    const view = await services.loop.fresh();
    const lock = view?.lock;
    if (!lock) throw new ApiError("refused", "the run lock is free");
    if (!lock.stale)
      throw new ApiError(
        "refused",
        "the run lock is not stale (younger than 24 hours) - it belongs to a run",
      );
    if (view.live || view.orphanClaude)
      throw new ApiError("refused", "a loop or a claude of a run is still alive - the lock is in use");
    if (confirm !== lock.slug) throw new ApiError("refused", `type '${lock.slug}' to confirm`);
    const result = await services.tool.releaseStaleLock();
    await services.loop.fresh();
    services.publishGate();
    return c.json({ output: result });
  });

  // --- the change tray ---
  app.get("/tray", async (c) => c.json(await tray.view()));

  // Undo and commit act on the primary working tree: never while a run holds it (feature 371).
  app.post("/tray/undo", async (c) => {
    const { changeId } = await readBody(c, UndoRequestSchema);
    const change = await queue.run("undo a change", null, null, () => Promise.resolve(tray.undo(changeId)), {
      channels: ["tray", "commit"],
    });
    return c.json({ change });
  });

  app.post("/tray/commit", async (c) => {
    const body = await readBody(c, CommitRequestSchema);
    const hash = await queue.run(
      "commit the change tray",
      null,
      null,
      () => tray.commit(body.message, body.includeOutside),
      { channels: ["tray", "commit"] },
    );
    return c.json({ commit: hash });
  });

  return app;
}
