# Feature Specification: PictView's Exif library brought up to date (libexif 0.6.26)

**Feature Branch**: `485-pictview-libexif-update`
**Created**: 2026-12-14
**Status**: Draft
**Input**: User description: "Backlog item pictview-exif-library-is-libexif-0-6-20-without-later-fixes - implement exactly what it describes." From backlog item pictview-exif-library-is-libexif-0-6-20-without-later-fixes.

## Clarifications

### Maintainer decisions

- none (the item has no `## Decisions` section)

### Session 2026-12-14

- Q: The item's *Expected* asks for "a decision first" between (a) updating the vendored library
  and re-applying the local patches, and (b) reading the dialog's Exif through the system image
  reader and keeping the library, updated, only behind *Update Thumbnail*. Which? → A: (a). Updating
  the library is part of both options ((b) keeps it "updated" too), it keeps what the Exif
  information window shows exactly as it is (same tags, same texts, same MakerNote entries), and
  neither option touches a maintainer-owned area (no public claim, network, stored data, plug-in
  interface, installer or shipping change). Option (b) would change the window's content and is
  left as a possible later item, not needed for the defect. (autonomous run: conservative)
- Q: Which upstream version - the 0.6.25 the item names, or the newest release? → A: libexif
  0.6.26 (tag `v0.6.26`, commit `b2edc5a8adf4d1b79ce9413a9c9d8f3ab871c082`, released 2026-04-14).
  The item was written naming 0.6.25 as the newest; 0.6.26 fixes three further CVEs
  (CVE-2026-40386, CVE-2026-40385, CVE-2026-32775 - the last a buffer overwrite in maker note
  handling), so installing 0.6.25 would ship known defects of exactly the kind the item removes.
  (autonomous run: item - its goal "a library without the fixes it misses")
- Q: Upstream carries an Apple maker note module that its own build has switched off ("disabled
  until apple makernote can also be saved"). Vendor it? → A: No - only the files the library
  compiles are vendored; the record names the omitted folder. (autonomous run: conservative)
- Q: The old tree carried a handful of local changes besides the 132 and 142 patches (MSVC warning
  pragmas, `_()` mapped to `TranslateText`, `<crtdbg.h>` in the memory module, a variable renamed
  `b2`). Which are re-applied? → A: Each local change is re-applied only where the new code still
  needs it (the translation hook, the wide loader of 142, the IFD1 guard of 132 if upstream does
  not already reject that offset, the build's warning needs); each one is listed in the record with
  the reason it stays or goes. (autonomous run: item - "re-apply the local patches ... the exact
  upstream version and patch list are recorded")
- Q: The Exif window lets the user highlight tags, and the highlighted tags are stored in the
  plug-in's configuration by their number (a MakerNote entry as its tag + 0x5678, repeated Canon
  entries numbered on). Must an entry the old library listed keep its number with the new one? →
  A: Yes - a highlight the user stored must still mark the same entry; the comparison of
  User Story 2 compares the numbers too, and a changed number of an entry listed before is a
  defect of this feature (fixed in EXIF.DLL's numbering, not accepted). (autonomous run:
  conservative - stored data keeps its meaning)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A crafted photo cannot crash the program through the Exif window (Priority: P1)

A user opens a JPEG photo in PictView and chooses *Exif information*. The photo comes from the
internet, a messenger or an untrusted card. Its Exif block has been crafted: a value with many
fractions, a Windows "XP" title without an end, a Nikon lens record with zero denominators. Today
each of these writes past a buffer, reads past the data or divides by zero inside the program's
own process - Tandem Commander can crash or be made to run foreign code. After the change the
window opens and lists the tags it understands; nothing is written or read outside the data.

**Why this priority**: it is the defect - a memory write reached by a user action on a file.

**Independent Test**: the measurement harness (the same calls the Exif window makes, under the
address sanitizer) run on the crafted inputs and on a mutation run over real camera files; and the
program itself opening the crafted photos' Exif window on the hidden desktop.

**Acceptance Scenarios**:

1. **Given** a JPEG whose Exif block holds a RATIONAL tag with 60 components, **When** its Exif
   window is opened, **Then** the window opens, the value is shown shortened, and no memory outside
   the value's buffer is written.
2. **Given** a JPEG with an XP title of 8 bytes without a terminating zero, **When** its Exif
   window is opened, **Then** the title is shown from those 8 bytes only and nothing past them is
   read.
3. **Given** a JPEG with a Nikon maker note whose lens record has zero denominators, **When** its
   Exif window is opened, **Then** the window opens and the program keeps running.
4. **Given** the 91 real camera JPEGs of the public sample set mutated at random, **When** each
   mutant is parsed the way the Exif window parses it, **Then** no mutant crashes the library.

---

### User Story 2 - Real photos show the same Exif information as before (Priority: P2)

A user who looks at the Exif information of ordinary camera photos sees the same tags with the
same values and MakerNote entries as before the update (new upstream decoding may name a tag that
was unnamed before, or word a value better; nothing that was shown disappears without a reason).

**Why this priority**: the update must not take away what the window showed.

**Independent Test**: every file of the real sample set listed through the old and the new library;
the lists are compared tag by tag and every difference is explained.

**Acceptance Scenarios**:

1. **Given** the 91 real JPEGs, **When** both libraries list them, **Then** every tag the old one
   listed is listed by the new one with the same number (the number a stored highlight uses),
   and every changed text is traced to an upstream change.

---

### User Story 3 - Update Thumbnail and the plug-in's other uses of the library keep working (Priority: P3)

*Update Thumbnail* (132, 135, 142) and the library's other exports keep their behaviour; the
library keeps its exports and their ordinals so an older plug-in still loads it.

**Why this priority**: the library is shared by these paths; the update must not break them.

**Independent Test**: the existing Update Thumbnail probe (`thumb132_probe.ps1`) and the 267
Exif / rotation probe after the update.

**Acceptance Scenarios**:

1. **Given** the updated library, **When** the 132 Update Thumbnail probe runs, **Then** every row
   passes as before.
2. **Given** the updated library, **When** its export table is listed, **Then** the eight exports
   keep ordinals @1 to @8.

### Edge Cases

- A file name outside the code page or longer than MAX_PATH: the wide loader of 142 must still read
  it.
- An Exif block whose IFD1 offset is near 4 GB (the 132 guard): still refused without a read
  outside the data.
- The no-fixups load used by the orientation export: still loads.
- Translated texts: the library's display texts still pass through the translation hook (no
  translation files ship today, so the texts are English; a translation file would still apply).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The vendored Exif library MUST be upstream libexif 0.6.26 (the files the upstream
  build compiles), with the local patches re-applied and nothing else changed.
- **FR-002**: The 142 wide-path loader MUST be kept with the same behaviour.
- **FR-003**: The 132 IFD1 offset guard MUST be kept unless the upstream code already refuses that
  offset; the record says which.
- **FR-004**: The library's eight exports MUST keep their names and ordinals @1-@8, and its
  version export its value semantics.
- **FR-005**: The library's display texts MUST keep passing through the plug-in's translation hook.
- **FR-006**: The upstream version, its commit and every local patch (file, reason) MUST be recorded
  in the source tree beside the library and in the feature record.
- **FR-007**: The crafted inputs of the measurement (RATIONAL overflow, unterminated XP title,
  Nikon lens divide by zero) MUST parse without a memory error or exception, and a mutation run over
  the real sample set MUST show no crash.
- **FR-008**: The Exif information window MUST show, for real photos, every tag the old library
  showed, under the same number a stored highlight uses (differences explained).
- **FR-009**: The licence notice of the shipped third-party code MUST name the library and its
  version if the project's third-party notice lists libraries.

### Key Entities

- **Vendored library**: the libexif source files, the version marker, the list of local patches.
- **Measurement harness**: a program making the Exif window's calls under the address sanitizer;
  crafted inputs; the real sample set.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 3 of 3 crafted inputs (each as a bare Exif block and as a JPEG) crash the old library
  and parse cleanly with the new one.
- **SC-002**: A mutation run of at least 1,000,000 mutants over the 91 real photos shows 0 crashes
  with the new library (the old one crashes within the first few thousand).
- **SC-003**: 91 of 91 real photos list every tag the old library listed; every changed value is
  explained.
- **SC-004**: The Update Thumbnail probe of 132 and the Exif probe of 267 pass as before.
- **SC-005**: The program opening the crafted photos' Exif window on the hidden desktop keeps
  running (before: it ends).

## Assumptions

- Assumption (autonomous run): no translation files for the library's texts ship today
  (`plugins\pictview\lang\exif` is not built), so the texts the window shows are English before and
  after; new upstream texts have no translation either.
- Assumption (autonomous run): the upstream sources are fetched from the project's public
  repository (github.com/libexif/libexif, tag `v0.6.26`); nothing is sent.
- Assumption (autonomous run): EXIF.DLL's own code (`exif.c`, `jpeg-data.c`, the translation
  code) stays as it is except where the new library's interface requires a change.
- Out of scope: reading the Exif information through the system image reader (option (b));
  TIFF / camera raw Exif (item `pictview-no-exif-command-and-no-automatic-turn-for-tiff-and`); the
  other vendored libraries (item `update-vendored-zlib-sqlite-libssh2`).
