// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file Component test of the Narrative view's sends of language stamps (feature 438, review 3): the
 * view is rendered in jsdom over the recorded run of the e2e replay, growing as a live run's story
 * does, and the stamp posts are counted. A failed or refused send is not repeated on every render -
 * a live run re-renders on nearly every trace event - but only with a new bubble (and, for a failed
 * one, after the view's own 5 s retry).
 */

import { existsSync, readFileSync } from "node:fs";
import { join } from "node:path";
import { act, cleanup, render } from "@testing-library/react";
import { QueryClient, QueryClientProvider } from "@tanstack/react-query";
import { afterEach, describe, expect, it, vi } from "vitest";
import { normalizeTraceLine, RunStory, type StoryEntry } from "@backlog-app/shared";
import { NarrativeView } from "@/features/live/narrative-view.tsx";
import { forgetStamps } from "@/features/live/narrative-model.ts";

/**
 * The story of the recorded run after each of its events, oldest first.
 *
 * @returns One story view per event.
 */
function storySnapshots(): StoryEntry[][] {
  // jsdom gives the test module no file URL: find the fixture from the working folder (the app's
  // root, or the web package when run from there).
  const fixture = ["e2e", "fixtures", "live-run-trace.jsonl"];
  const path = [join(process.cwd(), ...fixture), join(process.cwd(), "..", "..", ...fixture)].find((p) =>
    existsSync(p),
  )!;
  const bytes = readFileSync(path);
  const story = new RunStory("item");
  const snapshots: StoryEntry[][] = [];
  let start = 0;
  for (let i = 0; i < bytes.length; i++) {
    if (bytes[i] !== 0x0a) continue;
    const line = bytes.subarray(start, i).toString("utf8").replace(/\r$/, "");
    for (const event of normalizeTraceLine(line, start, i + 1)) {
      story.apply(event);
      snapshots.push(story.view());
    }
    start = i + 1;
  }
  return snapshots;
}

/**
 * Renders the view over the growing story with the stamp posts answered by `status`.
 *
 * @param runId - The run (each case its own, so the page's stamps start empty).
 * @param status - The answer to every stamp post.
 * @returns The number of posts and the number of renders.
 */
async function sendsWhileGrowing(runId: string, status: number): Promise<{ posts: number; renders: number }> {
  let posts = 0;
  vi.stubGlobal("fetch", (input: RequestInfo | URL, init?: RequestInit) => {
    const url = typeof input === "string" ? input : input instanceof URL ? input.href : input.url;
    const json = (body: unknown, code = 200) =>
      Promise.resolve(
        new Response(JSON.stringify(body), { status: code, headers: { "Content-Type": "application/json" } }),
      );
    if (url.endsWith("/api/settings")) return json({ narrativeLanguage: "en" });
    if (url.includes("/narrative-stamps") && (init?.method ?? "GET") === "GET") return json({ stamps: {} });
    if (url.includes("/narrative-stamps")) {
      posts++;
      return status === 200
        ? json({ stamps: {} })
        : json({ error: { code: status === 500 ? "internal" : "refused", message: "no" } }, status);
    }
    return json({});
  });
  const snapshots = storySnapshots();
  // About 20 renders as the story grows, as a live run's view re-renders with new events.
  const steps = snapshots.filter(
    (_, i) => i % Math.ceil(snapshots.length / 20) === 0 || i === snapshots.length - 1,
  );
  const client = new QueryClient({ defaultOptions: { queries: { retry: false } } });
  const view = (entries: StoryEntry[]) => (
    <QueryClientProvider client={client}>
      <NarrativeView runId={runId} entries={entries} follow />
    </QueryClientProvider>
  );
  const { rerender } = render(view(steps[0]!));
  // Let the settings and the stored stamps load.
  await act(async () => {
    await new Promise((r) => setTimeout(r, 50));
  });
  for (const entries of steps.slice(1)) {
    rerender(view(entries));
    await act(async () => {
      await new Promise((r) => setTimeout(r, 10));
    });
  }
  return { posts, renders: steps.length };
}

/**
 * Tells React whether the test drives it through act() (the testing library's default) or lets it
 * render on its own as in a page.
 *
 * @param on - act() drives React.
 */
function actEnvironment(on: boolean): void {
  (globalThis as { IS_REACT_ACT_ENVIRONMENT?: boolean }).IS_REACT_ACT_ENVIRONMENT = on;
}

describe("NarrativeView sends", () => {
  afterEach(() => {
    cleanup();
    vi.unstubAllGlobals();
    vi.restoreAllMocks();
    forgetStamps();
    actEnvironment(true);
  });

  it("sends once per batch of new bubbles when the server takes them", async () => {
    const { posts, renders } = await sendsWhileGrowing("run-ok", 200);
    expect(posts).toBeGreaterThan(0);
    expect(posts).toBeLessThan(renders);
  });

  it("does not repeat a refused or failed send on every render (438 review 3)", async () => {
    const ok = await sendsWhileGrowing("run-ok-2", 200);
    cleanup();
    forgetStamps();
    for (const status of [422, 500]) {
      const failing = await sendsWhileGrowing(`run-${status}`, status);
      // With the hold, a failed send is repeated only with a new bubble - never more often than the
      // sends of a server that takes them (the 5 s retry does not come within this test).
      expect(failing.posts, String(status)).toBeLessThanOrEqual(ok.posts);
      cleanup();
      forgetStamps();
    }
  });

  /**
   * The server for the retry cases: fails the first `failures` posts with a 500 (after `delay` ms),
   * then stores.
   *
   * @param failures - Posts that fail.
   * @param delay - How long each post takes.
   * @returns The counts of posts and of stored posts.
   */
  function failingServer(failures: number, delay = 0): { posts: number; stored: number } {
    actEnvironment(false);
    const log = { posts: 0, stored: 0 };
    vi.stubGlobal("fetch", (input: RequestInfo | URL, init?: RequestInit) => {
      const url = typeof input === "string" ? input : input instanceof URL ? input.href : input.url;
      const json = (body: unknown, code = 200) =>
        new Promise<Response>((resolve) =>
          setTimeout(
            () =>
              resolve(
                new Response(JSON.stringify(body), {
                  status: code,
                  headers: { "Content-Type": "application/json" },
                }),
              ),
            url.includes("/narrative-stamps") && init?.method === "POST" ? delay : 0,
          ),
        );
      if (url.endsWith("/api/settings")) return json({ narrativeLanguage: "en" });
      if (url.includes("/narrative-stamps") && (init?.method ?? "GET") === "GET") return json({ stamps: {} });
      if (url.includes("/narrative-stamps")) {
        log.posts++;
        if (log.posts <= failures) return json({ error: { code: "internal", message: "down" } }, 500);
        log.stored++;
        return json({ stamps: {} });
      }
      return json({});
    });
    return log;
  }

  /**
   * Waits as a page does, outside act(): React renders a wake when it comes, as in the browser - a
   * long act() would hold the state updates of the timers inside it until its end.
   *
   * @param ms - How long.
   * @returns When the time passed.
   */
  const wait = async (ms: number) => {
    actEnvironment(false);
    await new Promise((r) => setTimeout(r, ms));
  };

  /**
   * The recorded run's whole story.
   *
   * @returns Its entries.
   */
  const whole = () => {
    const all = storySnapshots();
    return all[all.length - 1]!;
  };

  it("sends a failed send again after the view was hidden and shown again (438 review 4)", async () => {
    const log = failingServer(1);
    const entries = whole();
    const client = new QueryClient({ defaultOptions: { queries: { retry: false } } });
    const view = () => (
      <QueryClientProvider client={client}>
        <NarrativeView runId="run-hidden" entries={entries} follow={false} />
      </QueryClientProvider>
    );
    const first = render(view());
    await wait(200);
    expect(log.posts).toBe(1);
    first.unmount(); // another view of the dashboard chosen within 5 s
    render(view()); // the Narrative view shown again
    await wait(6500);
    expect(log.stored, `posts ${log.posts}`).toBeGreaterThan(0);
  }, 15_000);

  it("sends a failed send again while a live run re-renders without new bubbles (438 review 4)", async () => {
    const log = failingServer(1);
    const entries = whole();
    const client = new QueryClient({ defaultOptions: { queries: { retry: false } } });
    const view = (e: StoryEntry[]) => (
      <QueryClientProvider client={client}>
        <NarrativeView runId="run-live" entries={e} follow />
      </QueryClientProvider>
    );
    const { rerender } = render(view(entries));
    await wait(200);
    expect(log.posts).toBe(1);
    for (let i = 0; i < 7; i++) {
      rerender(view([...entries])); // an event that joins the current bubble: same beats
      await wait(1000);
    }
    expect(log.stored, `posts ${log.posts}`).toBeGreaterThan(0);
  }, 20_000);

  it("sends a failed send again when the view re-rendered while it ran (438 review 4)", async () => {
    const log = failingServer(1, 300);
    const entries = whole();
    const client = new QueryClient({ defaultOptions: { queries: { retry: false } } });
    const view = (e: StoryEntry[]) => (
      <QueryClientProvider client={client}>
        <NarrativeView runId="run-inflight" entries={e} follow />
      </QueryClientProvider>
    );
    const { rerender } = render(view(entries));
    await wait(100);
    expect(log.posts).toBe(1);
    rerender(view([...entries])); // the effect of the running send is cleaned up
    await wait(6500);
    expect(log.stored, `posts ${log.posts}`).toBeGreaterThan(0);
  }, 15_000);

  it("sends a failed send again when the view was hidden while it ran (438 review 5)", async () => {
    const log = failingServer(1, 1500);
    const entries = whole();
    const client = new QueryClient({ defaultOptions: { queries: { retry: false } } });
    const view = () => (
      <QueryClientProvider client={client}>
        <NarrativeView runId="run-hidden-inflight" entries={entries} follow={false} />
      </QueryClientProvider>
    );
    const first = render(view());
    await wait(200);
    expect(log.posts).toBe(1); // the send runs
    first.unmount(); // another view chosen while it runs
    render(view()); // the Narrative view shown again before it fails
    await wait(8000);
    expect(log.stored, `posts ${log.posts}`).toBeGreaterThan(0);
  }, 15_000);

  it("sends a failed send again with a coarse clock (438 review 5)", async () => {
    // A retry and its failure in one clock tick must still wake the view (a clock rounded to 100 ms).
    const realPerf = performance.now.bind(performance);
    const realDate = Date.now.bind(Date);
    vi.spyOn(performance, "now").mockImplementation(() => Math.floor(realPerf() / 100) * 100);
    vi.spyOn(Date, "now").mockImplementation(() => Math.floor(realDate() / 100) * 100);
    const log = failingServer(2, 5);
    const client = new QueryClient({ defaultOptions: { queries: { retry: false } } });
    render(
      <QueryClientProvider client={client}>
        <NarrativeView runId="run-coarse" entries={whole()} follow={false} />
      </QueryClientProvider>,
    );
    await wait(12_000);
    expect(log.stored, `posts ${log.posts}`).toBeGreaterThan(0);
  }, 20_000);
});
