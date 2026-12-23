---
title: Plug-in windows on their own threads are blurry on a monitor with another scaling
type: improvement
status: new
severity: 4
area: other-plugins
source: leftover:536
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: -
effort: L
feature: -
related: []
depends-on: []
reason: -
---

# Plug-in windows on their own threads are blurry on a monitor with another scaling

## Problem

Since feature 536 the main window, dialogs, Find and the internal viewer are sharp on every monitor. Windows a plug-in opens on its own thread (File Comparator, PictView, Database Viewer, FTP operation window and others) are still stretched by Windows on a monitor whose scaling differs from the one at sign-in: right size, but blurry.

## Evidence

By design of 536 (`specs/536-per-monitor-dpi/spec.md`, *Clarifications* and FR-007): the process default stays system aware, `src/manifest.xml`, so that plug-ins measuring with system metrics keep working. The core side is `src/saldpi.h` (`SalDpiEnterThread`), not available to plug-ins. Not measured on a real second monitor.

## Expected

The windows of the plug-ins shipped by default enter per-monitor awareness one by one and lay themselves out again on `WM_DPICHANGED`; plug-ins that do not are unchanged.

## Log

- 2026-12-23 — created (source leftover:536)
