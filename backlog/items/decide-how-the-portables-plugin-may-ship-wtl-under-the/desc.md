---
title: Decide how the Portables plugin may ship WTL under the Microsoft Public License
type: decision
status: open
severity: 5
area: build-release
source: measure:456
who: person
created: 2026-12-07
updated: 2026-12-13
verified: -
effort: ?
feature: -
related: []
depends-on: []
reason: -
---

# Decide how the Portables plugin may ship WTL under the Microsoft Public License

## Problem

The Portables plugin (`portables=on` in `plugins.cfg`, shipped as `plugins/portables/portables.spl` in
both packages) compiles headers of the Windows Template Library (WTL) 10.0, which are licensed under
the Microsoft Public License (MS-PL). Tandem Commander is GPL-2.0-or-later. The Free Software
Foundation lists MS-PL as a free licence that is **incompatible with the GNU GPL** (its patent and
"distribute compiled code only under a licence that complies with this one" terms). Feature 456 made
the packages carry the MS-PL text and name WTL in `doc/third_party.txt`, which fulfils MS-PL's own
notice terms, but whether a GPL program may be distributed with MS-PL code compiled into one of its
plugins is a legal judgement the maintainer has to make; the code came this way from Open Salamander.

## Evidence

- `src/plugins/portables/precomp.h:56` (at a4f62feb) `#include "wtl/atlapp.h"`; the WTL headers
  `src/plugins/portables/wtl/atlapp.h`, `atlgdi.h`, `atluser.h`, `atlwinx.h`, `atlres.h`, each
  headed "Windows Template Library - WTL version 10.0 ... covered by the Microsoft Public License".
- `plugins.cfg`: `portables=on` (shipped in the installer and the portable ZIP).
- Feature 456 (`specs/456-third-party-notices/fix-log.md`, finding M9): `doc/license/license_ms-pl.txt`
  and the WTL entry of `doc/third_party.txt` added.
- FSF licence list, "Microsoft Public License (Ms-PL)": a free software licence, not compatible
  with the GNU GPL (https://www.gnu.org/licenses/license-list.html#ms-pl).

## Expected

The maintainer chooses one of the options; the chosen work (if any) becomes its own item, and the
answer is recorded so later audits do not reopen it.

## Question

May the Portables plugin keep shipping with the MS-PL licensed WTL headers compiled in, or must WTL
be removed from it (or the plugin from the default build)?

## Options

- **A - keep as it is.** The maintainer accepts that the plugin ships with WTL (as Open Salamander
  did), with the MS-PL text and the notice in the packages (done in 456). No code change; the risk
  of the incompatibility stays with the project.
- **B - replace WTL in the Portables plugin** with plain WinAPI or ATL (ATL is part of the
  Visual Studio libraries, like the C++ runtime). The plugin's own code uses mostly ATL
  (`ATL::CComPtr`, `ATL::CStringT`, `ATL::CCriticalSection`); what it uses of the four WTL
  headers is not measured yet (possibly little: a first grep of its own sources found no `WTL::`
  name). Then `license_ms-pl.txt` and the WTL entry can go.
- **C - switch the Portables plugin off** in the default build (`portables=off`) until B is done;
  users lose the plugin meanwhile; `PRIVACY.md` lists the shipped plugins and changes with it.

## Recommendation

B: it removes the question for good at the cost of one plugin's rewrite; A until it is done, since
the code has shipped this way for years and the notice now meets MS-PL's own terms.

## Log

- 2026-12-07 — created (source measure:456)
- 2026-12-07 — related item the-third-party-notice-points-at-licence-texts-that-neither done in feature 456
- 2026-12-13 — moved to Decisions for the maintainer
