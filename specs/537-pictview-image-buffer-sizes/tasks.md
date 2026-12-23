# Tasks: PictView refuses image sizes it cannot hold

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md), [quickstart.md](quickstart.md)

## Phase 1: Setup

- [X] T001 Store the measuring harness, its build script and the crafted files' generator in specs/537-pictview-image-buffer-sizes/probe/ and record the result before the change in specs/537-pictview-image-buffer-sizes/fix-log.md

## Phase 2: Foundational

- [X] T002 Write the size rules in src/common/salimagebuf.h (FR-001, FR-002)
- [X] T003 Write their checks in src/saltests/imagebuf537_tests.inc and add them to src/saltests/saltests.cpp and src/vcxproj/saltests/saltests.vcxproj

## Phase 3: User Story 1 - a crafted picture cannot harm the program (P1)

**Independent test**: probe/bufharness.exe, all rows PASS; the crafted files end with a code

- [X] T004 [US1] Use the rules in DecodeFrame, DecodeSourceToDib and TryReducedDecode, and refuse the doubling past 32 bits in OpenFromCallbacks, in src/plugins/pictview/wicengine.cpp (FR-001 to FR-003)
- [X] T005 [US1] Run the harness and the pixel harness of feature 120 (FR-005), results in specs/537-pictview-image-buffer-sizes/probe/

## Phase 4: User Story 2 - the thumbnail limit (P2)

**Independent test**: saltests rows of the megapixel rule

- [X] T006 [US2] Compare exact numbers in CPluginInterfaceForThumbLoader::LoadThumbnail in src/plugins/pictview/thumbs.cpp (FR-004)

## Phase 5: User Story 3 - Image Information (P3)

**Independent test**: probe/pv537_probe.ps1

- [X] T007 [P] [US3] Write the viewer probe specs/537-pictview-image-buffer-sizes/probe/pv537_probe.ps1 and run it on the build before the change
- [X] T008 [US3] Show the exact size in CImgPropDialog in src/plugins/pictview/dialogs.cpp (FR-006)

## Phase 6: Checks

- [X] T009 Run tools/check_encoding.py, build.cmd, saltests and the probe after the change; record them in specs/537-pictview-image-buffer-sizes/fix-log.md

- [X] T010 Keep the ranges and the zoom of the viewer valid for any claimed size in src/plugins/pictview/render1.cpp and render2.cpp (FR-007, found by T007)

## Dependencies

T001 and T007's run before the change come first; T002 before T003, T004, T006, T008; T009 last. MVP: phases 1 to 3.
T003 and T004 can be written side by side, as can T006 and T008 (different files).
