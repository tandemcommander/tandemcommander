// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file The API application: every route under `/api` (contracts/http-api.md).
 *
 * Access rules run before this application, in the outer server (`server.ts`); routes here assume
 * an authenticated same-origin request. Errors of any route become the API's error answers.
 */

import { readFileSync } from "node:fs";
import { basename, join } from "node:path";
import { Hono } from "hono";
import { streamSSE } from "hono/streaming";
import { z } from "zod";
import {
  ApiError,
  LoopStartOptionsSchema,
  SavedViewSchema,
  SettingsSchema,
  SettingsPatchSchema,
  ConfirmRequestSchema,
  RunItemRequestSchema,
  type StateView,
} from "@backlog-app/shared";
import type { Services } from "../services.ts";
import { aheadBehind } from "../repo/git.ts";
import { backlogReadRoutes } from "./backlog-read.ts";
import { backlogWriteRoutes } from "./backlog-write.ts";
import { runRoutes } from "./runs.ts";
import { featureRoutes } from "./features.ts";
import { aiRoutes } from "./ai.ts";
import { chatRoutes } from "./chat.ts";
import { errorAnswer, readBody } from "./common.ts";

/** Milliseconds between keep-alive pings on an event stream. */
const PING_MS = 15_000;

/** Cached ahead/behind counts (git rev-list on every state request would be wasteful). */
let aheadCache: { at: number; value: { ahead: number; behind: number } | null } = { at: 0, value: null };

/**
 * The overview state every tab shows in its top bar (also the `hello` event).
 *
 * @param services - The server's services.
 * @returns The state.
 */
export async function stateView(services: Services): Promise<StateView> {
  if (Date.now() - aheadCache.at > 30_000) {
    aheadCache = { at: Date.now(), value: await aheadBehind(services.ctx.repo.root).catch(() => null) };
  }
  const settings = services.settings.settings();
  return {
    gate: services.gate(),
    loop: services.loop.view,
    run: services.runs.summary(),
    tray: {
      pending: services.tray.pending().length,
      outside: (await services.tray.outside().catch(() => [])).length,
    },
    repo: {
      root: services.ctx.repo.root,
      name: basename(services.ctx.repo.root),
      branch: services.repo.state?.branch ?? "?",
      ahead: aheadCache.value?.ahead ?? null,
      behind: aheadCache.value?.behind ?? null,
    },
    source: services.source(),
    check: { total: services.read.peek()?.check.total ?? 0 },
    unseenEvents: services.notifications.after(settings.lastSeenEventId).length,
    dev: services.ctx.dev,
  };
}

/**
 * Creates the API application.
 *
 * @param services - The server's services.
 * @returns The Hono application.
 */
export function createApi(services: Services): Hono {
  const app = new Hono().basePath("/api");

  app.onError((error, c) => errorAnswer(error, c));
  app.notFound((c) => c.json({ error: { code: "not-found", message: "no such route" } }, 404));

  // --- session (contracts/security.md, *Token and bootstrap*) ---
  app.post("/session/claim", async (c) => {
    const { boot } = await readBody(c, z.object({ boot: z.string().min(1).max(100) }));
    const token = services.auth.claim(boot);
    if (!token)
      throw new ApiError(
        "unauthorized",
        "the start code is unknown, used or expired - open the address the app printed",
      );
    return c.json({ token, repo: { root: services.ctx.repo.root, name: basename(services.ctx.repo.root) } });
  });

  app.post("/session/link", (c) => {
    const url = new URL(c.req.url);
    return c.json({ url: `${url.origin}/?boot=${services.auth.mintBootCode()}` });
  });

  // A second launch asks this instance for a new start address (launcher secret checked by the gate).
  app.post("/instance/boot", (c) => {
    const url = new URL(c.req.url);
    return c.json({ url: `${url.origin}/?boot=${services.auth.mintBootCode()}` });
  });

  // --- overview state and the event stream ---
  app.get("/state", async (c) => c.json(await stateView(services)));

  app.get("/events", (c) =>
    streamSSE(c, async (stream) => {
      let closed = false;
      const unsubscribe = services.ctx.hub.subscribe(
        {
          write: (message) =>
            stream.writeSSE({
              event: message.event,
              id: String(message.id),
              data: JSON.stringify(message.data),
            }),
          close: () => {
            closed = true;
            void stream.close();
          },
        },
        await stateView(services),
      );
      stream.onAbort(() => {
        closed = true;
      });
      // Keep the connection alive and notice a vanished client.
      while (!closed) {
        await stream.sleep(PING_MS);
        if (closed) break;
        await stream.writeSSE({ event: "ping", data: "{}" }).catch(() => {
          closed = true;
        });
      }
      unsubscribe();
    }),
  );

  // --- backlog reads ---
  app.route("/", backlogReadRoutes(services));
  app.route("/", backlogWriteRoutes(services));
  app.route("/", runRoutes(services));
  app.route("/", featureRoutes(services, services.features, services.release));
  app.route("/", aiRoutes(services, services.ai));
  app.route("/", chatRoutes(services));

  // --- the loop (research R13) ---
  app.get("/loop", async (c) => {
    const view = services.loop.view ?? (await services.loop.refresh());
    // The loop appends its window lines to loop.log (one write per line, never replaced), so a
    // short read of its end is safe; the file may not exist on a machine where no loop ran yet.
    let logTail: string[];
    try {
      const text = readFileSync(join(services.ctx.repo.commonDir, "tandem-backlog-loop", "loop.log"), "utf8");
      logTail = text.split(/\r?\n/).filter(Boolean).slice(-200);
    } catch {
      logTail = [];
    }
    return c.json({ view, logTail });
  });

  /**
   * Whether the tray is committed before the loop starts or resumes: the request's explicit
   * choice (the start dialog's checkbox), else the setting *Auto-commit before loop* - `never`
   * leaves the tray alone (the loop then waits on the dirty tree), `ask` and `always` commit (the
   * dialog is where `ask` asks).
   *
   * @param explicit - The request's `commitTray`, if given.
   * @returns True to commit.
   */
  const commitBeforeLoop = (explicit: boolean | undefined): boolean =>
    explicit ?? services.settings.settings().autoCommitBeforeLoop !== "never";

  app.post("/loop/start", async (c) => {
    const options = await readBody(c, LoopStartOptionsSchema);
    // The loop starts only on a clean tree: commit the app's own changes first (research R11).
    if (commitBeforeLoop(options.commitTray)) await services.commitTrayForLoop();
    return c.json(await services.loopControl.start(options));
  });
  // One chosen item (FR-018): a single loop run of it in a new window; the order is not changed.
  app.post("/loop/run-item", async (c) => {
    const body = await readBody(c, RunItemRequestSchema);
    if (commitBeforeLoop(body.commitTray)) await services.commitTrayForLoop();
    return c.json(
      await services.loopControl.start({ item: body.slug, ...(body.model ? { model: body.model } : {}) }),
    );
  });
  app.post("/loop/pause", async (c) => c.json(await services.loopControl.pause()));
  app.post("/loop/resume", async (c) => {
    const body = (await c.req.json<{ commitTray?: boolean }>().catch(() => ({}))) as { commitTray?: boolean };
    if (commitBeforeLoop(body.commitTray)) await services.commitTrayForLoop();
    return c.json(await services.loopControl.resume());
  });
  app.post("/loop/stop", async (c) => c.json(await services.loopControl.stop()));
  app.post("/loop/kill", async (c) => {
    const { confirm } = await readBody(c, ConfirmRequestSchema);
    return c.json(await services.loopControl.kill(confirm));
  });

  // --- settings and saved views ---
  app.get("/settings", (c) => c.json(services.settings.settings()));
  // The settings page sends every setting it loaded; the narrative's language is changed only by the
  // view's own control (PATCH below), so a page loaded before a switch never undoes it (feature 436,
  // review 1).
  app.put("/settings", async (c) => {
    const next = await readBody(c, SettingsSchema);
    const stored = services.settings.settings();
    return c.json(services.settings.saveSettings({ ...next, narrativeLanguage: stored.narrativeLanguage }));
  });
  // One setting at a time (feature 436): only the fields named are written, so a view that changes
  // its own setting never overwrites one changed elsewhere (`lastSeenEventId`, the settings page).
  app.patch("/settings", async (c) => {
    const patch = await readBody(c, SettingsPatchSchema);
    const fields = Object.fromEntries(Object.entries(patch).filter(([, v]) => v !== undefined));
    return c.json(services.settings.updateSettings(fields));
  });
  app.get("/views", (c) => c.json({ views: services.settings.views() }));
  app.post("/views", async (c) =>
    c.json({ views: services.settings.saveView(await readBody(c, SavedViewSchema)) }),
  );
  app.delete("/views/:name", (c) =>
    // Hono already decodes the parameter; decoding again broke names with `%` (review).
    c.json({ views: services.settings.deleteView(c.req.param("name")) }),
  );

  return app;
}
