// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file The routes of the app (analysis A4 §2.2): every view, filter, tab and selection is in the
 * address, so the back button, bookmarks and "copy link" work (FR-009).
 *
 * Code-based TanStack Router routes; pages read their parameters through `getRouteApi`, so this
 * file is the only one that imports every page.
 */

import { createRootRoute, createRoute, createRouter } from "@tanstack/react-router";
import { Layout } from "./layout.tsx";
import { HomePage } from "@/features/home/home-page.tsx";
import { BacklogPage } from "@/features/backlog/backlog-page.tsx";
import { ItemPage } from "@/features/item/item-page.tsx";
import { ClosedPage, ClosedItemPage } from "@/features/closed/closed-page.tsx";
import { CheckPage } from "@/features/check/check-page.tsx";
import { LoopPage } from "@/features/loop/loop-page.tsx";
import { SettingsPage } from "@/features/settings/settings-page.tsx";
import { LivePage } from "@/features/live/live-page.tsx";
import { RunsPage } from "@/features/runs/runs-page.tsx";
import { RunPage } from "@/features/runs/run-page.tsx";
import { TriagePage } from "@/features/triage/triage-page.tsx";
import { NewItemPage } from "@/features/new-item/new-item-page.tsx";
import { GithubImportPage } from "@/features/github/import-page.tsx";
import { FeaturesPage, FeaturePage } from "@/features/features/feature-page.tsx";
import { ReleasePage } from "@/features/release/release-page.tsx";
import { AskPage } from "@/features/ask/ask-page.tsx";
import { ChatPage } from "@/features/chat/chat-page.tsx";

/**
 * Reads a string search parameter.
 *
 * @param value - The raw value.
 * @returns The string, or empty.
 */
function text(value: unknown): string {
  return typeof value === "string" ? value : "";
}

/** The root: the layout around every page. */
const rootRoute = createRootRoute({ component: Layout });

/** Home (dashboard). */
const homeRoute = createRoute({ getParentRoute: () => rootRoute, path: "/", component: HomePage });

/** A backlog section (or `all`) with filter, sort and selection in the search parameters. */
const backlogRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/backlog/$section",
  validateSearch: (search: Record<string, unknown>) => ({ q: text(search["q"]), sel: text(search["sel"]) }),
  component: BacklogPage,
});

/** One item, full page, with its tab. */
const itemRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/items/$slug",
  validateSearch: (search: Record<string, unknown>) => ({ tab: text(search["tab"]) }),
  component: ItemPage,
});

/** The conversation about one item, in its own window (feature 371; the layout renders no frame). */
const chatRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/items/$slug/chat",
  component: ChatPage,
});

/** The closed-items archive. */
const closedRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/closed",
  validateSearch: (search: Record<string, unknown>) => ({ q: text(search["q"]) }),
  component: ClosedPage,
});

/** One closed item. */
const closedItemRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/closed/$slug",
  component: ClosedItemPage,
});

/** The consistency check. */
const checkRoute = createRoute({ getParentRoute: () => rootRoute, path: "/check", component: CheckPage });

/** The loop: state, control, its log. */
const loopRoute = createRoute({ getParentRoute: () => rootRoute, path: "/loop", component: LoopPage });

/**
 * Reads the optional view of the run dashboard (feature 419): absent when the address names none,
 * so links without it stay valid; the dashboard falls back to the overview for anything unknown.
 *
 * @param search - The raw search parameters.
 * @returns The view parameter, if any.
 */
function runViewSearch(search: Record<string, unknown>): { view?: string } {
  const view = text(search["view"]);
  return view ? { view } : {};
}

/** The live run, with the chosen view of its dashboard. */
const liveRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/live",
  validateSearch: runViewSearch,
  component: LivePage,
});

/** Run history. */
const runsRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/runs",
  validateSearch: (search: Record<string, unknown>) => ({
    outcome: text(search["outcome"]),
    q: text(search["q"]),
  }),
  component: RunsPage,
});

/** One run with its transcript. */
const runRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/runs/$id",
  validateSearch: runViewSearch,
  component: RunPage,
});

/** Inbox triage, optionally at one item. */
const triageRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/triage",
  validateSearch: (search: Record<string, unknown>) => ({ at: text(search["at"]) }),
  component: TriagePage,
});

/** The new-item form, optionally prefilled. */
const newItemRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/new",
  validateSearch: (search: Record<string, unknown>) => ({
    type: text(search["type"]),
    from: text(search["from"]),
  }),
  component: NewItemPage,
});

/** Import from GitHub (feature 429, user story 5). */
const githubImportRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/import",
  component: GithubImportPage,
});

/** Feature records. */
const featuresRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/features",
  component: FeaturesPage,
});

/** One feature's records. */
const featureRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/features/$nnn",
  validateSearch: (search: Record<string, unknown>) => ({ file: text(search["file"]) }),
  component: FeaturePage,
});

/** Release readiness. */
const releaseRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/release",
  component: ReleasePage,
});

/** Questions about the backlog. */
const askRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/ask",
  validateSearch: (search: Record<string, unknown>) => ({ q: text(search["q"]) }),
  component: AskPage,
});

/** Settings. */
const settingsRoute = createRoute({
  getParentRoute: () => rootRoute,
  path: "/settings",
  component: SettingsPage,
});

/** The route tree. */
const routeTree = rootRoute.addChildren([
  homeRoute,
  backlogRoute,
  itemRoute,
  chatRoute,
  closedRoute,
  closedItemRoute,
  checkRoute,
  loopRoute,
  liveRoute,
  runsRoute,
  runRoute,
  triageRoute,
  newItemRoute,
  githubImportRoute,
  featuresRoute,
  featureRoute,
  releaseRoute,
  askRoute,
  settingsRoute,
]);

/**
 * Reads the search part of an address as plain text values. The router's default parses values
 * as JSON and turns `344` into a number and `true` into a boolean, which `validateSearch` then
 * dropped, and `"code page"` lost its quotes - every search value of this app is text (review).
 *
 * @param search - `?q=...&sel=...` or without the `?`.
 * @returns The values by name.
 */
function parseSearch(search: string): Record<string, string> {
  return Object.fromEntries(new URLSearchParams(search.startsWith("?") ? search.slice(1) : search));
}

/**
 * Writes search values as plain text, leaving out empty ones (`?q=` says nothing).
 *
 * @param search - The values by name.
 * @returns `?a=b&...`, or empty.
 */
function stringifySearch(search: Record<string, unknown>): string {
  const params = new URLSearchParams();
  for (const [name, value] of Object.entries(search)) {
    if (value !== undefined && value !== null && value !== "")
      params.set(name, typeof value === "string" ? value : JSON.stringify(value));
  }
  const text = params.toString();
  return text ? `?${text}` : "";
}

/** The router. */
export const router = createRouter({
  routeTree,
  defaultPreload: "intent",
  scrollRestoration: true,
  parseSearch,
  stringifySearch,
});

declare module "@tanstack/react-router" {
  /** Registers the router's types for typed links and parameters. */
  interface Register {
    /** The app's router. */
    router: typeof router;
  }
}
