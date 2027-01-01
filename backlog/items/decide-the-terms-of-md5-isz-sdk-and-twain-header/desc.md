---
title: Decide about the terms of MD5 by RSA, the ISZ SDK and the TWAIN header
type: decision
status: new
severity: 4
area: build-release
source: measure:571
who: person
created: 2027-01-01
updated: 2027-01-01
verified: -
effort: ?
feature: -
related: [decide-how-the-portables-plugin-may-ship-wtl-under-the, establish-the-licence-of-the-info-zip-derived-reduce-decoder]
depends-on: []
reason: -
---

# Decide about the terms of MD5 by RSA, the ISZ SDK and the TWAIN header

## Problem

Feature 571 wrote down for every part of the packages whether its licence goes together with the GNU GPL version 3. Three
parts have no clear answer. They had none under version 2 either, and no item names them yet:

- **MD5** (`src/md5.cpp`; *Find* uses it for duplicate files, and the program offers it to plug-ins): derived from the RSA
  reference code. Its licence asks to name RSA "in all material mentioning or referencing this software or this function" - more
  than the GPL allows a part to ask for (version 3, section 7 b, allows attributions in the material itself and in legal notices).
- **The ISZ SDK** of EZB Systems (`src/plugins/uniso/isz.cpp`, `isz.h`, the UnISO plug-in): the notice says "All Rights
  Reserved"; no terms are in the source tree. Whether code of the SDK or only the description of the format was used is not known.
- **`twain.h`** of the TWAIN Working Group (`src/plugins/pictview/twain`, the PictView plug-in): "All rights reserved", no
  terms in the header. It holds constants and structures of a public interface, no code.

## Evidence

Measured at 74c35bac6 (2027-01-01).

- `doc/third_party.txt`, sections *MD5 (RSA Data Security)*, *EZB Systems, Inc.*, *TWAIN Working Group*.
- `tools/sbom/components.json`: `md5-abzug` (RSA-MD), `isz-sdk` (LicenseRef-EZB-ISZ-SDK), `twain-header` (LicenseRef-TWAIN).
- The opening comment of `src/plugins/pictview/twain/twain.h`: copyright lines and a revision history, no licence.
- `specs/571-packages-gpl3/research.md`, *Parts of the packages*; `doc/license/license_gpl3.txt`, section 7.

## Expected

The maintainer chooses for each part; chosen work becomes an item of its own, and the answer is recorded so that later audits
do not open it again.

## Notes

Not verified: whether the TWAIN Working Group publishes a later `twain.h` with a licence, and where the ISZ code came from.
gnu.org could not be reached during the run, so the FSF's list was not searched for the RSA licence.

## Question

Are the three parts kept as they are, or replaced?

## Options

- **A - keep all three.** No work. Open Salamander shipped them the same way and the notices are in the packages; the small
  risk stays.
- **B - replace MD5 by the function of Windows** (BCrypt), keep the other two. A small change in one file of the core; it
  removes the clearest of the three questions. The digests are the same, so nothing changes for users.
- **C - replace all three.** ISZ would be written again from a description of the format, and `twain.h` taken from a version
  the TWAIN Working Group publishes with a licence, if there is one. Much more work for a rarely used format and for scanners.

## Recommendation

B: it costs little. `twain.h` describes an interface and holds no code, so its risk is the lowest. The ISZ part stays an open
risk until somebody finds out whether it holds code of the SDK (`doc/third_party.txt` says it "utilizes the ISZ SDK").

## Log

- 2027-01-01 — created (source measure:571)
