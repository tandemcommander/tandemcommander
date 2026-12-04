# Feature Specification: F3 shows an empty viewer window for about 10 s before the content appears

**Feature Branch**: `450-prohlizec-souboru-pomaly`
**Created**: 2026-12-04
**Status**: Draft
**Input**: Backlog item `prohlizec-souboru-pomaly` (GitHub issue #38): "Při prohlížení jakéhokoliv souboru (F3) se zobrazí prázdné okno, ale obsah se objeví snad až po 10 sekundách a to i u souborů s pár byte." Full description: `backlog/items/prohlizec-souboru-pomaly/desc.md` and its `evidence/`. From backlog item prohlizec-souboru-pomaly.

## Clarifications

### Maintainer decisions

- Implement the whole fix found on 2026-12-04 in this item, the keeper's reputation checking of the related item `the-rendering-engine-keeper-leaves-smartscreen-reputation` included - the measured cause of #38 is that defect (2026-12-04) - binding
- The goal is stability: analyse everything again in detail, fix, and above all test - before and after the fix, and for regressions of everything the shared WebView2 host serves (2026-12-04) - not followed (procedure): it decides how the run tests, not what is built (implement skill step 3.0); the run tested that way anyway - the probe before and after, the pair test, the 081 regression probe on both builds; the probes of 262, 408, 424 and 430 refused while the maintainer's own instance ran and are owed to a person (fix-log, release checklist)

### Session 2026-12-04

- Q: Is a native (non-WebView2) viewer part of the fix? → A: No - the maintainer said in the planning conversation that it is not wanted now (autonomous run: item - the conversation note recorded with the item's input).
- Q: Rename the made-up hosts to `*.localhost` or move to a custom scheme instead of turning reputation checking off? → A: No; the measured cause is reputation checking, and turning it off on every controller removes the wait without changing the page's origin (measured: content at +57 ms with a 2.7 s lookup); the alternatives are compared in `research.md` (autonomous run: conservative - changes least, keeps the origin, the content policy and the interception as they are).
- Q: Does the run add a Release log of the view phases or a "starting the engine" text in the empty window (the item's optional step D)? → A: No; a log file is stored data and a new text is a new UI string - both add risk the maintainer's stability goal does not ask for; recorded as a limit (autonomous run: item - Approach D says "only if they add no risk").
- Q: What moment counts as "the content" for the 0.5 s target, without adding a log to the product? → A: The page's own request for its content in the engine's network log - `text` for the Code Viewer, `doc.html` for the Markdown Viewer - converted to wall-clock time and compared with the moment the probe posts F3 (autonomous run: conservative - measurable on any build, before and after, with no product change).
- Q: How is FR-004 (an older instance running at the same time) tested? → A: The build before the change (0.4.0's arguments and settings) runs with its engine started, then this build views files in the same engine data folder; pass = this build's viewers show content as the same-version pair does today, and the older instance's viewers keep working (autonomous run: item - Approach B asks for exactly this check).
- Q: How many quick views does the keeper race (Edge Cases, second bullet) need? → A: Ten F3 views in quick succession right after the program starts (the keeper arms during the first), none with a SmartScreen request (autonomous run: conservative - enough to make an unlucky interleaving visible, short enough for every probe run).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A file viewed with F3 shows its content at once, also on a slow network (Priority: P1)

A user presses F3 on a small text file (Code Viewer) or a Markdown file (Markdown Viewer) on a machine whose DNS server answers slowly or not at all for names it does not know. Today every view waits for that lookup before the page is shown (measured: 2 s per view), and the window stays empty meanwhile. After the fix the content appears as fast as on a machine with a quick DNS server, every time.

**Why this priority**: it is the reported defect (GitHub #38) and the reason of the item.

**Independent Test**: with the made-up host's lookup slowed to several seconds (the `evidence/` method), view three small text files and one Markdown file and measure the time from F3 to the page's content request.

**Acceptance Scenarios**:

1. **Given** the made-up host's lookup takes several seconds, **When** the user presses F3 on a small `.txt` three times (cold engine, then warm), **Then** each view's content is requested by the page within 0.5 s of F3.
2. **Given** the same, **When** the user presses F3 on a small `.md`, **Then** its content is requested within 0.5 s of F3.
3. **Given** "Keep the rendering engine ready" is off, **When** the user views files, **Then** the same holds.

---

### User Story 2 - Viewing a file sends nothing to Microsoft's SmartScreen service (Priority: P1)

The program's privacy statement says it turns SmartScreen checks off for the viewers' engine. Today the hidden engine keeper leaves them on, and viewing a file sends the viewer's address to Microsoft. After the fix no view sends a SmartScreen request.

**Why this priority**: a public claim is false today, and the same setting is what makes each view wait (Story 1).

**Independent Test**: a network log of the engine over a session of several views (both viewers, keeper on and off) holds no request to a SmartScreen address.

**Acceptance Scenarios**:

1. **Given** the keeper is on (default), **When** the user views five files in both viewers, **Then** the engine's network log holds no SmartScreen request.
2. **Given** the keeper is off, **When** the same, **Then** likewise none.

---

### User Story 3 - Everything the viewers did before still works (Priority: P1)

Zoom, colour schemes, find, next / previous file, Markdown links and the copy control, Markdown refresh, the DPI behaviour, the keeper keeping the engine warm and re-arming after the engine dies - all behave as before.

**Why this priority**: the maintainer's goal is stability; the change touches the one host every web view of the product uses.

**Independent Test**: the regression probes of the features that built these behaviours (081, 262, 408, 424, 430) give the same results as on the build before the change.

**Acceptance Scenarios**:

1. **Given** the build before and after, **When** the regression probes run, **Then** every row that passed before passes after.
2. **Given** a viewer was closed, **When** a minute passes, **Then** the engine is still running for the next view (keeper warm), and after the engine is killed the next view works and re-arms the keeper.

### Edge Cases

- The installed WebView2 runtime does not offer the reputation setting (runtimes before `ICoreWebView2Settings8`): nothing fails; the view works as today (the setting is skipped).
- The keeper's controller is created while a viewer's page is navigating: the setting is applied as soon as the keeper's controller exists, before it can affect a later navigation.
- Another, older instance of the program (0.4.0) runs at the same time with its engine started: this version's viewers must not fail because of a change this feature makes to the engine's start arguments.
- A Markdown document with links, images (remote images consented) and the copy control: link handling and the copy host keep working.
- The portable edition (its own engine data folder): same behaviour.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every web view the product creates - the Code Viewer's and the Markdown Viewer's pages and the hidden engine keepers of both - MUST have reputation (SmartScreen) checking off on runtimes that offer the setting, set by one shared rule so that the keeper and the viewers cannot differ again.
- **FR-002**: Viewing a file MUST NOT wait for a name lookup of the viewers' made-up host: with that lookup slowed to several seconds, the page requests its content within 0.5 s of F3, cold and warm, keeper on and off, in both viewers.
- **FR-003**: The engine MUST NOT send the made-up host names to the network's DNS server (defence in depth: a rule in the one browser-arguments set that answers them as not found), **provided** FR-004 holds; if a measurement shows that FR-004 cannot hold with such a rule, the rule is left out and the reason recorded.
- **FR-004**: A concurrently running older instance (0.4.0) with its engine started MUST NOT make this version's viewers fail more than they do today.
- **FR-005**: No regression: zoom, schemes, find, next / previous file, Markdown links, the copy control, Markdown refresh, DPI handling, keeper warmth and keeper re-arm after the engine dies behave as before (the regression probes of 081, 262, 408, 424, 430).
- **FR-006**: The binding WebView2 contract (`architecture/11-webview2-integration.md`) MUST state that reputation checking applies per engine data folder and that every controller sets it through the one shared rule, with a guard that the setting is written in exactly one place.
- **FR-007**: The privacy statement MUST be true after the change without changing its text (it already says SmartScreen checks are off).
- **FR-008**: A probe MUST reproduce the defect on the build before the change (content late, SmartScreen requests) and show it gone after; it measures F3 to the page's content request, not only F3 to the window.

### Key Entities

- **Web view (controller)**: one engine surface; created by the shared host for a viewer window, or by a keeper (hidden, never navigates).
- **Engine data folder**: shared by every web view of the program; some engine settings (reputation checking) apply to all web views of the folder when any one of them asks for it.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: With the made-up host's lookup slowed to at least 5 s, F3 to content is under 0.5 s on 3 of 3 Code Viewer views and on the Markdown view (before: about 2 s each).
- **SC-002**: Zero SmartScreen requests in the engine's network log over at least five views, keeper on and off, and over ten quick views right after start (before: requests on the first views).
- **SC-005**: With the build before the change running and its engine started in the same engine data folder, this build's views show their content as today and the older instance's views keep working.
- **SC-003**: Every regression-probe row that passed on the build before the change passes after it.
- **SC-004**: The engine keeps running after the last viewer is closed (keeper on) and the first view after the engine is killed works.

## Assumptions

- Assumption (autonomous run): the reporter's "maybe 10 s" contains the measured per-view wait (2 s cut on WebView2 158) plus whatever else his machine costs; this feature removes the wait the program causes and cannot remove time spent by the engine starting its processes on his machine (named as a limit and in the reply to #38).
- Assumption (autonomous run): no Release log of the view phases and no "starting the engine" text (clarification above); the reply to the reporter asks for the measurements instead.
- Assumption (autonomous run): Windows 10 is not a supported platform of 0.4.0; the fix is platform-neutral.
- The measurement method (a slow `.local` name through `--host-resolver-rules`, a net-log through `WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS`, an own engine data folder through `WEBVIEW2_USER_DATA_FOLDER`) is a test seam of the engine, not of the product; the product's own arguments are unchanged by it (they are appended).
