# Feature Specification: The packages carry every licence text and notice their third-party parts require

**Feature Branch**: `456-third-party-notices`
**Created**: 2026-12-07
**Status**: Draft
**Input**: User description: "Backlog item the-third-party-notice-points-at-licence-texts-that-neither (backlog/items/the-third-party-notice-points-at-licence-texts-that-neither/desc.md) - implement exactly what it describes." From backlog item the-third-party-notice-points-at-licence-texts-that-neither.

## Background

Both packages (the installer and the portable ZIP) carry `LICENSE.txt`, the third-party notice
`doc\third_party.txt` and the licence texts of `doc\license\` (feature 441 made the two sets equal).
The notice refers the reader to texts that exist only in the source tree (WebView2's licence,
md4c's licence, the Code Viewer's per-asset licence list) and names 24 Apache-2.0 grammars whose
licence text neither package carries.

Measured at 2fb59501 (audit of everything the default build ships, see `fix-log.md` *Measurement*):

- the licence set has no Apache-2.0, MPL-2.0, Info-ZIP, MS-PL, WebView2, md4c, libssh2 or bzip2 text;
- the Code Viewer ships 236 grammars and colour themes (MIT 196, Apache-2.0 24, TextMate-permissive 9,
  MPL-2.0 3, BSD-3-Clause 2, BSD-2-Clause 1, ISC 1) without any of their copyright notices or licence
  texts; the pinned upstream packages carry them verbatim (their NOTICE files) for all but the 9
  TextMate-permissive grammars, whose texts are at the pinned addresses of the project's manual
  licence resolutions;
- the Code Viewer's regular-expression engine is the WebAssembly build of vscode-oniguruma 1.7.0
  (byte-identical), MIT (Microsoft) with Oniguruma (BSD-2-Clause, K.Kosako, whose licence requires
  the notice with binaries) - neither is named;
- compiled into shipped binaries but not named: Michael B. Allen's diff (MIT), Info-ZIP
  code in the ZIP plug-in (its licence requires its text with binaries), the Anti-Grain Geometry
  portion of nanosvg, WTL 10 (MS-PL) in the Portables plug-in (WIL, first listed here, was measured
  during the implementation as not shipped: only the trace server `src/tserver`, which no package
  carries, includes it - fix-log M5);
- the libssh2 entry lists fewer copyright holders than libssh2's own notice;
- entries for parts that are not in the packages: cmark-gfm and github-markdown-css (their plug-in
  was removed by feature 007), the Multimedia Viewer, CHMLIB and UnRAR plug-ins (built off), and
  OpenSSL (the FTP plug-in can load OpenSSL libraries a user provides; none ship); the notice still
  calls itself "Open Salamander Third Party Software Notices".

## Clarifications

### Maintainer decisions

- Scope: the whole third-party notice (`doc/third_party.txt`) and the licence texts of both packages (installer and portable ZIP) must satisfy the licence of every third-party part the default build ships - not only the three texts named in *Problem*. Whatever a licence requires of a binary distribution (its licence text, the copyright lines, NOTICE files, a source offer such as MPL-2.0's) is shipped in both packages; entries for parts that are no longer shipped are corrected or removed - the maintainer wants the packages licence- and legally correct before 0.5.0 (2026-12-07) - binding
- The item is closed only after a complete re-check of the finished change (both packages built and inspected) and an independent review - maintainer (2026-12-07) - not followed (procedure): it describes how the run closes the item; the run's own steps already require the independent review, and building and inspecting both packages is part of this feature's measurement (SC-001, SC-002) in any case

### Session 2026-12-07

- Q: Does the Code Viewer's `licence-manifest.json` ship, or is a per-asset notice enough? → A: the manifest does not ship; a generated Code Viewer notice file ships instead, holding for every shipped grammar and theme its licence, its upstream source and the upstream licence text with its copyright lines verbatim - more than the manifest says (autonomous run: item Notes - "when in doubt ship both" is met by a file that contains the manifest's facts and the texts)
- Q: Entries for parts that are not in the packages - delete or keep? → A: entries whose code is gone from the tree (cmark-gfm, github-markdown-css) are deleted; entries for code that is in the source tree but not built (Multimedia Viewer, CHMLIB, the UnRAR plug-in) move to a closing section that says so; OpenSSL is corrected to say no OpenSSL library is distributed (autonomous run: item Decisions - "corrected or removed")
- Q: WTL 10 is under MS-PL, which the FSF counts as incompatible with the GPL - remove WTL, or keep it? → A: this feature names WTL and ships the MS-PL text (what MS-PL asks of a distribution); whether the Portables plug-in may combine MS-PL code with GPL code is a licence judgement and a shipping question for the maintainer, recorded as a `decision` item (autonomous run: maintainer-owned - Shipping, real trade-off)
- Q: How does the Code Viewer notice stay true when the pinned packages change? → A: it is generated by a script from the pinned packages and the manual resolutions; a check run by `build.cmd` fails when a shipped grammar or theme has no block in it or the shipped regular-expression engine differs from the one it describes (autonomous run: conservative - refuse rather than drift)
- Q: Where is the source code form of the three MPL-2.0 grammars "available" (MPL-2.0 section 3.2)? → A: at the pinned upstream address given in each grammar's block of the Code Viewer notice file, and in this product's public source repository, where the shipped grammar modules are committed; the notice entry says both (autonomous run: conservative - two sources, both public and pinned)
- Q: The Info-ZIP code in the ZIP plug-in is modified; must the notice say so? → A: yes - the Info-ZIP licence requires altered versions to be plainly marked and not presented as Info-ZIP releases; the entry names the two files' origin, says they are modified, and that the plug-in is not an Info-ZIP release (autonomous run: item Decisions - what a licence requires)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Every licence text the notice refers to is in the package (Priority: P1)

A user, distributor or package reviewer opens the installation folder (or the portable ZIP) and
reads `doc\third_party.txt`: every licence text or notice file it refers to is in the package
under the name it gives; no reference points into the source tree.

**Why this priority**: it is the item's *Expected*; a reference to a missing file breaks the
licence obligation of the BSD, Apache and similar licences.

**Independent Test**: build both packages, list their `doc\license\` folders, and resolve every
file reference of the shipped `doc\third_party.txt` against them.

**Acceptance Scenarios**:

1. **Given** the packages of this feature, **When** every `doc\...` or `iconsets\...` name the
   notice gives is looked up, **Then** each exists in both packages, and no reference names a
   source-tree path (`src\...`).
2. **Given** the notice's WebView2 entry, **When** the reader opens the text it names, **Then** it
   is Microsoft's own WebView2 SDK licence, byte-equal to the vendored one.
3. **Given** the Apache-2.0, MPL-2.0, Info-ZIP and MS-PL licensed parts, **When** the reader looks
   for their licence texts, **Then** each text is in `doc\license\`.

---

### User Story 2 - The Code Viewer's grammars, themes and engine are attributed (Priority: P1)

A reader finds, for every grammar and colour theme the Code Viewer ships and for its
regular-expression engine, the licence, the upstream source and the copyright notice with the
licence text as the upstream project gives it.

**Why this priority**: 236 assets and a binary engine are distributed; MIT, BSD and ISC require
their copyright notices, Apache-2.0 and MPL-2.0 their texts, and MPL-2.0 says where the source is.

**Independent Test**: for each shipped asset of the build's licence manifest, find its block in
the shipped Code Viewer notice file; find Oniguruma's BSD notice and vscode-oniguruma's MIT notice.

**Acceptance Scenarios**:

1. **Given** the shipped Code Viewer notice file, **When** it is checked against the list of shipped
   grammars and themes, **Then** every one of the 236 has a block with its licence and source, and
   no excluded grammar or theme is described as shipped.
2. **Given** an MPL-2.0 grammar, **When** the reader reads its block, **Then** it names where its
   source code form is available and the MPL-2.0 text is in the package.
3. **Given** the engine, **When** the reader reads the file, **Then** Oniguruma's copyright notice,
   conditions and disclaimer and the vscode-oniguruma MIT notice are there.

---

### User Story 3 - The notice describes exactly what is shipped (Priority: P2)

The notice names every third-party part compiled into a shipped binary, gives each one's licence
and copyright as its licence requires, and says nothing that is not true of the packages.

**Why this priority**: the maintainer's decision extends the item to the whole notice.

**Independent Test**: compare the notice's entries with the audit list of `fix-log.md`
(*Measurement*): each shipped part has an entry; each entry is shipped or is in the section of
parts that are not.

**Acceptance Scenarios**:

1. **Given** the notice, **When** it is read, **Then** it has entries for Michael B. Allen's
   diff, the Info-ZIP code, the Anti-Grain Geometry portion of nanosvg and WTL; the libssh2 entry
   refers to libssh2's full notice; it is titled for Tandem Commander.
2. **Given** cmark-gfm and github-markdown-css, **When** the notice is read, **Then** they are not
   named; the Multimedia Viewer, CHMLIB and UnRAR plug-in entries are in a section saying their code
   is not part of the packages; the OpenSSL entry says no OpenSSL library is distributed.

---

### User Story 4 - The notice cannot silently drift (Priority: P3)

A maintainer who later changes the Code Viewer's pinned packages, adds a licence text to only one
package, or lets the notice refer to a file that does not ship, is stopped by the build.

**Why this priority**: the same gap returned after 070 and 441; a check keeps the fix.

**Independent Test**: run the check on the tree (passes), then on modified copies (a missing asset
block, a dangling reference, a changed engine): each fails with a message naming the cause.

**Acceptance Scenarios**:

1. **Given** the tree of this feature, **When** `build.cmd` runs, **Then** the new check passes.
2. **Given** a copy where a shipped grammar's block is missing, a notice reference names a file
   that is not in `doc\license\`, or the engine's bytes differ, **When** the check runs, **Then**
   it fails and names the cause.

### Edge Cases

- A grammar shipped under two names (an alias) - one block covers the file.
- An upstream NOTICE block covering several files - kept once, verbatim.
- A licence text in the upstream NOTICE that itself contains separator lines - kept verbatim,
  never split.
- The 9 TextMate-permissive grammars absent from the upstream NOTICE - their text comes from the
  pinned addresses of the manual resolutions, stored in the repository so the build stays offline.
- A file name the check reads from the notice that is a folder (`doc\license\`) - accepted as a
  folder.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Both packages MUST carry, in `doc\license\`, the texts: Apache License 2.0, Mozilla
  Public License 2.0, the Info-ZIP licence, the Microsoft Public License, WebView2 SDK's licence,
  md4c's licence, libssh2's notice and bzip2's licence, each byte-equal to its source in the
  repository.
- **FR-002**: Both packages MUST carry a Code Viewer notice file with, for each shipped grammar and
  colour theme, its name, licence, upstream source and the upstream licence text with copyright
  lines verbatim; and the notices of the regular-expression engine (Oniguruma BSD-2-Clause,
  vscode-oniguruma MIT) and of Shiki (MIT).
- **FR-003**: `doc\third_party.txt` MUST refer only to files the packages carry; it MUST NOT refer
  to a source-tree path as the place of a licence text.
- **FR-004**: `doc\third_party.txt` MUST have an entry for every third-party part compiled into or
  shipped with a binary of the default build, with its licence and the copyright lines its
  licence requires (Michael B. Allen's diff, Info-ZIP code, the AGG portion of nanosvg, WTL,
  Oniguruma and vscode-oniguruma added).
- **FR-005**: Entries for code that is no longer in the tree MUST be removed; entries for code in
  the tree but not built MUST be in a section that says so; the OpenSSL entry MUST say no OpenSSL
  library is distributed; the notice MUST be titled for Tandem Commander.
- **FR-006**: The MPL-2.0 grammars' entries MUST say where their source code form is available
  (the pinned upstream address and the product's source repository).
- **FR-006a**: The Info-ZIP entry MUST say the code is modified and that the plug-in is not an
  Info-ZIP release.
- **FR-007**: The installer and the portable ZIP MUST stay equal in their licence files (the check
  of feature 441 passes); `PRIVACY.md` *Installing and uninstalling* MUST stay true.
- **FR-008**: The Code Viewer notice file MUST be produced by a script from the pinned packages and
  the stored manual resolutions; the script MUST refuse when a shipped asset has no licence text.
- **FR-009**: A check run by `build.cmd` MUST fail when a shipped grammar or theme has no block in
  the Code Viewer notice file, when the notice refers to a file the packages do not carry, or when
  the shipped regular-expression engine differs from the one the notice file describes.
- **FR-010**: The WTL licence-compatibility question MUST be recorded for the maintainer as a
  `decision` item; this feature does not change what the Portables plug-in contains.

### Key Entities

- **Licence text**: a file in `doc\license\` both packages carry; byte-equal to its repository source.
- **Code Viewer notice file**: generated; one block per upstream licence block covering shipped assets.
- **Third-party notice**: `doc\third_party.txt`; one entry per third-party part.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In both built packages, 100% of the file references of `doc\third_party.txt` resolve
  to a carried file (0 dangling; before: at least 3 source-tree references and 0 Apache-2.0 text).
- **SC-002**: The installer's and the ZIP's licence file sets are identical by name and bytes.
- **SC-003**: 236 of 236 shipped Code Viewer assets have a block in the shipped notice file
  (before: 0 copyright notices shipped).
- **SC-004**: The new check fails on each of its negative controls (missing asset block, dangling
  reference, changed engine) and passes on the tree.

## Assumptions

- Assumption (autonomous run): the canonical licence texts come from the SPDX licence list
  (Apache-2.0, MPL-2.0, MS-PL, Info-ZIP); vendored texts are copied from the vendored source.
- Assumption (autonomous run): attribution that a licence does not require but costs nothing
  (bzip2, the AGG copyright line) is added; over-attribution is harmless, under-attribution is not.
- Assumption (autonomous run): the 0.4.0 and earlier published packages are not changed; this
  feature applies from the next release.
- Out of scope: replacing WTL (maintainer's decision, FR-010); the source distribution's own
  `LICENSE`/headers.
