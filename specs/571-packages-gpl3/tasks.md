# Tasks: The installer and the portable edition under the GPL version 3 or later

**Input**: Design documents from `/specs/571-packages-gpl3/`
**Prerequisites**: plan.md, spec.md, research.md, quickstart.md

## Phase 1: Setup

- [X] T001 Write `specs/571-packages-gpl3/fix-log.md` with the state before the change: the search hits, the source of `LICENSE.txt`, the results of the licence checks

## Phase 2: Foundational

None: the version 3 text is already in `doc/license/license_gpl3.txt`.

## Phase 3: User Story 1 - the packages carry the version 3 text (P1)

**Goal**: `LICENSE.txt` of both packages is the version 3 text. **Independent test**: `tools/check_licence_files.py`.

- [X] T002 [US1] Extend `tools/check_licence_files.py`: `LICENSE.txt` must be the version 3 text, both GPL texts must be in `doc\license` (fails before T003) (FR-001, FR-002, FR-003)
- [X] T003 [US1] Name `doc/license/license_gpl3.txt` as the source of `LICENSE.txt` in `setup/tandemcommander.iss` and in `licence_files()` of `tools/portable/make_portable_zip.py`, comments included (FR-001)
- [X] T004 [US1] Follow the new source in the probes `specs/441-installer-licence-texts/probe/installer_licence_probe.ps1`, `check_negatives.py` (with a variant "version 2 text again") and `specs/447-installer-silent-simple/probe/installer_probe.ps1`; run `check_negatives.py`

## Phase 4: User Story 2 - every text says the same (P1)

**Goal**: no text offers version 2 for the program or its packages. **Independent test**: the search of quickstart.md step 3.

- [X] T005 [P] [US2] `doc/third_party.txt`: version 3 or later, the sentence about the source files, the reason of the grammars not shipped (FR-005, FR-006)
- [X] T006 [P] [US2] `README.md` and `tools/portable/README-portable.txt` (FR-005, FR-006)
- [X] T007 [P] [US2] `tools/winget/templates/locale.en-US.yaml.in`: `License`, `LicenseUrl`, `CopyrightUrl` (FR-005)
- [X] T008 [P] [US2] `tools/sbom/sbom.py`: the program's licence (FR-005)
- [X] T009 [P] [US2] `tools/release/release.py` and `.claude/skills/tandem-release/reference.md`: the line of the release notes (FR-005)
- [X] T010 [P] [US2] `tools/codeview/build_web.py` and its output `src/plugins/codeview/web/licence-manifest.json`: the policy and the notices; no asset changes (FR-009)
- [X] T011 [US2] `src/lang/lang.rc` and `src/plugins/gitclient/lang/lang.rc2`: the two interface texts (FR-004)
- [x] T012 [US2] `translations/ui-overrides.json` and the two-stage refresh of `salamand` and `gitclient` in `translations/*/`; read back, `slt --verify`, `tools/test_translate_fit.py` (FR-004)

## Phase 5: User Story 3 - a developer knows the rule (P2)

**Goal**: documents ask for GPLv3-compatible parts. **Independent test**: read them.

- [X] T013 [P] [US3] `.specify/memory/constitution.md` 4.2.0 with the reason (FR-008)
- [X] T014 [P] [US3] `architecture/01-project-overview.md`, `architecture/04-dependencies.md`, `architecture/12-project-reference.md` (FR-008)
- [X] T015 [P] [US3] `architecture/06-plugin-architecture.md`: the note on outside plug-ins under "version 2 only"; `CLAUDE.md`: one line (FR-008)
- [X] T016 [US3] Check the table of `specs/571-packages-gpl3/research.md` against `tools/sbom/components.json`: a row for every shipped part (FR-012)

## Phase 6: Polish

- [X] T017 `CHANGELOG.md`: `## [Unreleased]` with the entry in plain words (FR-010)
- [x] T018 Full build in a folder of its own; all checks of quickstart.md; `git diff main` shows no changed `LICENSE`, source licence line or published record (FR-007, FR-011)
- [x] T019 Pictures of About and of the Git Client's About on the hidden desktop, in `specs/571-packages-gpl3/probe/` (FR-004)
- [X] T020 One Inbox item for the terms of MD5 (RSA), the ISZ SDK and the TWAIN header

## Dependencies

T001 first. US1, US2 and US3 do not depend on each other; T012 after T011; T018 and T019 after all of them.

## Parallel examples

T005-T010 change different files; T013-T015 as well.

## Implementation strategy

US1 alone is the legal substance; US1 and US2 land together, otherwise the packages would contradict themselves.
