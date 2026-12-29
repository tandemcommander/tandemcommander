# Release procedure

The repeated steps of a release and the checks owed at every release.
Collected from `specs/NEXT-WORK.md` and `CLAUDE.md` by feature 242 (the
migration ledger rows `release-checklist` in
`specs/242-backlog-system/migration-ledger.md`); the preparation is the
skill `/tandem-release <x.y.z>` since feature 243. Building, tagging,
publishing and the winget submission are the maintainer's steps; an agent
session only prepares the tree. Steps that need a person and are not
repeated per release are items in `BACKLOG.md` (*Person steps*).

## Current release: 0.8.0 (build 202) — prepared, not published

- The state to release is `main` at the commit "Version 0.8.0: the tree
  prepared for the release (2026-12-29)" (prepared by `/tandem-release`). It
  carries features 552–570 (everything since `v0.7.0`; 568 is internal,
  without a changelog entry; 556 was carried over into 557). A feature
  release, so MINOR.
- The person checks of `manual-checks-owed-before-the-next-release` stay open,
  among them three of feature 570 (the new font and the text size on a real
  screen); none is recorded as gating this release.
- The previous release, 0.7.0 (build 201): tag `v0.7.0`, the GitHub release
  with its installer and portable ZIP, `microsoft/winget-pkgs#516992` merged.
- Branches that must not be tagged: `release-0.1.10` (on `origin`) —
  feature 132 without 135, whose *Update Thumbnail* damages the maker notes
  of real camera files; `release-0.1.10-final` (on `origin`) — features
  124–142 only, superseded by the release of 0.1.10 from `main`.
- Gating person steps:
  - (none)
- Verified by the skill: `release.py check` 0 findings,
  `check_encoding.py --strict` TOTAL 0. The skill builds and tests nothing:
  feature 570 was built and tested in its own run, the commit after it (the
  smaller program icon, `5c892408b`) is built by the GitHub workflow *Build*,
  which must be green before the tag; the maintainer builds the signed program.

## Version numbering

The one statement of the rule (feature 343); the constitution, `CLAUDE.md`,
the changelog preamble and `tools/release/release.py` refer here.

- Versions follow **Semantic Versioning `MAJOR.MINOR.PATCH`** (in the sources
  the upstream names `VERSINFO_SALAMANDER_MAJOR` / `MINORA` / `MINORB` stay).
- **MINOR** (`0.2.0`, `0.3.0`, …): a regular release — new features or
  user-visible changes. A release from `main` is normally a MINOR release.
- **PATCH** (`0.2.1`): fixes only. When `main` already carries features since
  the last release, the patch is made from a branch at the release tag
  (`release-x.y`), with only the fixes picked onto it.
- **MAJOR**: a deliberate break; `1.0.0` when the maintainer declares the
  product stable.
- The build number rises by one with every release, whatever the step.
- The plug-in interface version (`LAST_VERSION_OF_SALAMANDER`) and the
  plug-ins' own versions are independent of the product version.
- The configuration root (`HKCU\Software\Tandem Commander\Settings`) does not
  depend on the version; any step needs no migration. (Versions up to 0.1.10
  kept it under `…\0.1`; 0.2.0 and later copy it once at the first start.)
- `release.py` warns (`version-step`) when the target is not the next PATCH,
  MINOR or MAJOR version of the last release, and (`patch-kind`) when a PATCH
  release's lead does not name a fix; it refuses a version that is not higher
  than the last release or already tagged.
- Finished work adds its changelog entries under `## [Unreleased]`; the
  release turns that heading into `## [x.y.z] — YYYY-MM-DD`.

## Release records

A release changes exactly these nine records, in one commit
(`Version x.y.z: the tree prepared for the release (YYYY-MM-DD)`). This is
the one list; `CLAUDE.md` and the constitution point here, and
`tools/release/release.py` implements it (formats:
`specs/243-tandem-release-skill/contracts/records.md`).

| Record | What the release sets |
|--------|----------------------|
| `src/plugins/shared/spl_vers.h` | `VERSINFO_SALAMANDER_*`, `VERSINFO_BUILDNUMBER` (= the highest build of any release + 1, normally the previous one's) and its history entry naming the version; `LAST_VERSION_OF_SALAMANDER` changes only with the plug-in API |
| `setup/tandemcommander.iss` | `MyAppVersion` |
| `CHANGELOG.md` | one section `## [x.y.z] — YYYY-MM-DD` holding everything unreleased (the `## [Unreleased]` section), opened by the lead `**Build N.** <Kind> release. …` (the winget summary: ≤ 900 characters, no `#`) |
| `PRIVACY.md` | "This statement describes Tandem Commander x.y.z … In <previous>, the version before it, …" and "Last updated YYYY-MM-DD." |
| `CLAUDE.md` | the product line (version, build, release date, features, previous version / build / tag) and *Status* |
| `architecture/12-project-reference.md` | the product line |
| `backlog/RELEASE.md` | *Current release* (heading, state to release, branches not to tag, gating person steps) |
| `release_notes/release_notes_vx.y.z.md` | the text of the GitHub release (tracked); published with the hashes added by `release.py body` (*Releasing*, step 2) |
| `README.md` | `**Current version**: x.y.z (released YYYY-MM-DD)`, and **the whole text reviewed against the release**: the feature list, installation, portable edition, build commands, policy counts, repository structure — whatever the release changed is rewritten; the marker `<!-- README reviewed for release: x.y.z -->` records the review (`stamp` sets it to `TODO-README`, `check` fails until the skill has reviewed; since 2026-12-20, after the README had stayed at 0.2.0 through four releases) |

## Preparing the tree

1. Closing pass on the state to release, **before** the skill (it does not
   build or test; as done for 0.1.10 on 2026-10-14, recorded in commit
   `8e5d6c8a`): `build.cmd full` Debug and `build.cmd full release`
   succeed, and so does `build.cmd full release portable` with
   `specs/428-portable-build/probe/zip_check.py` PASS on its ZIP (428; the
   tree still has the released version, so the ZIP goes to
   `build\tandemcommander\`, never over a published file in `setup\output`); `saltests` 0 failed; `tools/check_encoding.py` TOTAL 0; the
   probes of the release's features and the regressions they name, on the
   hidden desktop (`tools/run_on_hidden_desktop.ps1`), 0 FAIL. Record every
   FAIL or NOT DRIVEN row with its reason (a known intermittent failure, a
   service not running); a row owed to a person becomes a person step.
2. On `main`, the day of the release: **`/tandem-release <x.y.z>`** (the
   number by *Version numbering*). It refuses a released or lower version, a
   dirty tree and a copyright year that has passed; asks when the step is not
   the next PATCH, MINOR or MAJOR version, when not on `main`, when gating
   person steps are open, and when an open decision concerns the release's
   content; reviews the delta since the previous tag (user-visible changes
   all in the changelog, unapplied drafts, privacy triggers); sets the eight
   records; checks them (`python tools/release/release.py check <x.y.z>`,
   `tools/check_encoding.py --strict`); commits once, locally.
   `--dry-run` shows what it would change.

## Releasing (the maintainer)

1. Merge the release branch if any. **If the release happens on another day
   than the prepared one, run `/tandem-release <x.y.z>` again that day** —
   it moves every date (changelog, `PRIVACY.md`, `CLAUDE.md`, the project
   reference, the release notes) and folds what was added since — and
   commit before tagging.
2. `build.cmd dist` (feature 428): one command builds and signs both editions —
   the normal tree and the signed installer (`full release rebuild sign setup`),
   then the portable tree and its ZIP of signed binaries (`full release rebuild
   sign portable`), then the SBOM (the list of the third-party parts, feature
   560) — and ends with `DIST OK` and the three files of the version in
   `setup\output\` with size and SHA-256. On a failure it prints
   `DIST FAILED at step <n>` and removes what the failing step wrote. It
   refuses before any work when the version's tag exists, the certificate is
   not in the store, or `OPENSAL_BUILD_DIR` is not the default `build\` (the
   installer packs that tree); an earlier build of the same version is set
   aside as `*.before-dist-<time>`. Then
   `python tools/release/release.py artifacts <x.y.z>`: all files there, the
   ZIP's program the portable edition, every executable file of both validly
   signed, the SBOM made from the present list for this version. After the last change of the files, `python tools/release/release.py
   body <x.y.z>` writes `setup\output\release_body_v<x.y.z>.md`: the release notes
   with the SHA-256 of the files (feature 535); it refuses while `artifacts` has a
   finding.
3. Tag `v<x.y.z>`. A rebuild after tagging (a fix found late) needs the tag
   removed first (it is not pushed yet) - `dist` refuses a tagged version.
4. The **Publish to winget** workflow stays **on**: publishing the GitHub
   release (step 5) opens the winget pull request by itself (so it did for
   0.1.10 and 0.2.0). `microsoft/winget-pkgs#426090` (0.1.7) was merged on
   2026-10-08; the old rule to switch the workflow off no longer applies.
5. Publish the GitHub release **with the three files attached** under
   their exact names `tandemcommander-<x.y.z>-x64-setup.exe`,
   `tandemcommander-<x.y.z>-x64-portable.zip` and
   `tandemcommander-<x.y.z>-sbom.cdx.json` (560) (the program's new-version
   check offers a release to the installed program only with the installer,
   feature 123, and to the portable edition only with the ZIP, feature 428;
   the ZIP is part of every release from the one after 0.3.0; not a draft,
   not a pre-release); its body is `setup\output\release_body_v<x.y.z>.md` of
   step 2 (not the tracked notes: they have no hashes).

## After publishing (the maintainer)

- Compare the SHA-256 GitHub reports for the uploaded files
  (`gh release view v<x.y.z> --json assets`, field `digest`) with the release
  text: a difference means that another build was attached.
- Check the "newer version" notification once with the **previous** Release
  build against the real endpoint (feature 123).
- Run one antivirus scan of the Release build (the core makes an outbound
  connection at start-up since 123); submit false positives of the release
  to the vendors (Avast review: `specs/076-avast-false-positive-review/`).
- winget: check that the workflow run succeeded and follow the pull request
  `PavelStupka.TandemCommander version <x.y.z>` in microsoft/winget-pkgs
  until it is merged. If the run failed, *Run workflow* from `main` (never
  from the tag) or `tools\winget\publish.ps1 -Version <x.y.z> -Submit`. The
  manifest fixes of the 072 audit are the backlog item
  `winget-manifest-fixes-from-072-audit`.
- A bumped tree is not a published release: check the tag and
  `setup/output` (published installers are archived there; rebuilding an
  unbumped version overwrites them — verify the hash against
  `tools/winget/manifests`).

## Security fixes and advisories

The public promise is `SECURITY.md` (feature 533): the latest MINOR version,
and serious security defects of the previous MINOR for 30 days after the newer
one was released. A change of the promise changes that file.

**A report** arrives in the repository's security tab under *Advisories* with
the status *Triage*; **Accept and open as draft** makes it a draft advisory,
still private. Keep its details out of issues, public branches, commit messages
and `backlog/` until the fix is released: `main` is public. Publish the
advisory with the fix or after it, never before; it names the affected
versions and the version with the fix.

**A fix for the latest MINOR** goes into the next release from `main`, or, when
it cannot wait and `main` already carries features, into a PATCH release from a
branch at the last tag (*Version numbering*). Merge that branch back into
`main` afterwards: `release.py` refuses the next release (`inconsistent`) while
`main` does not state the last released version and build.

**A fix for the previous MINOR** (say 0.5.1 while 0.6.1 is out):

1. `git fetch --tags`, then branch `release-0.5` from the newest tag of that
   MINOR; only the fix goes onto it.
2. `/tandem-release` cannot prepare it: `release.py` refuses a version lower
   than the last release (`not-higher`). Set the *Release records* by hand on
   the branch, as they existed at its tag.
3. The build number is the highest released one plus one, not the branch's
   previous one plus one, which a newer version already has. `release.py check
   0.5.1` of the branch may still expect that one (the tool of 0.6.1 and older
   does): its findings that name the build are then expected, every other
   finding is real. Only tagged versions count: when the same defect is fixed
   in both MINORs, prepare and tag the fix of the latest MINOR first, then
   this one.
4. Build, check the artifacts and tag (*Releasing*, steps 2 and 3).
5. Add the version's changelog section to `main` as well. `release.py` expects
   one section per release tag, sorted by version: 0.5.1 goes between 0.6.0
   and 0.5.0.
6. Switch the **Publish to winget** workflow off: publishing starts it from
   the tag, and the script of 0.6.0 and older downloads an unpinned
   `wingetcreate` and gives it the token (feature 496).
7. Publish the GitHub release with both files and with **Set as the latest
   release** not selected. The program's update check reads the latest release:
   marked so, the older version would hide the newer one from every user.
8. Switch the workflow on again. To offer the version in winget too, run
   `tools\winget\publish.ps1 -Version 0.5.1 -Submit` from `main`.

## Standing dates

### Renewal of the code-signing certificate (expires 2027-08-03)

Installed copies accept an update only when its signer's thumbprint is in the
list they were built with (`SalUpdSignerThumbprints`,
`src/common/salupdinstall.h`). A copy that does not know the new certificate
refuses the installer and offers only the browser download. The thumbprint must
therefore be out at least one release before the certificate signs anything:

| By | Step |
|----|------|
| **2027-05-03** | Order the new certificate at Certum **with the same identity** (subject `CN=Open Source Developer Pavel Stupka, O=Open Source Developer, L=Tábor, S=Jihočeský kraj, C=CZ`): antivirus reputation and the administrators' publisher rules hang on it. Install it into the certificate store. |
| **2027-06-01** | **Release A**: the new thumbprint is added to the list next to the old one; `tools/codesign/codesign.cfg` still names the old certificate, so release A is signed with the old one. |
| at least one release and four weeks after A, at the latest **2027-07-26** | **Release B**: `codesign.cfg` names the new certificate. The old thumbprint stays in the list. |
| 2027-08-03, 16:29 Czech time | The old certificate expires. Files signed before stay valid through their timestamp; nothing can be signed with it any more. |
| the first release after it | The old thumbprint may leave the list. When the list changes, SHA-256 pins may replace the SHA-1 ones (optional; `tools/check_update_pin.py` and `codesign.cfg` change with it). |

- Users who skip release A get the browser download once; say so in the notes
  of release B.
- A changed subject is announced in the notes of release B: the values are in
  `architecture/13-enterprise-readiness.md` §9.1, which changes with it.
- If the certificate is late and release A cannot come out before 2027-08-03,
  no release can be signed in between: every installed copy then needs one
  manual download. Order early.

### A stolen or misused signing key

1. Have Certum revoke the certificate and get a new one.
2. Release at once a version signed with the **new** certificate whose list
   holds **only** the new thumbprint. Installed copies refuse it and offer the
   browser download; the release notes and an advisory (*Security fixes and
   advisories*) say why.
3. **Revocation never reaches installed copies.** The update check does not ask
   for it (`WTD_REVOKE_NONE`, decided in feature 420: no further network
   traffic). A stolen key is disowned only by a version that no longer lists its
   thumbprint; until then a copy accepts a file signed with it, provided that
   the file also comes from this repository's GitHub release, whose SHA-256 the
   program compares.
4. Tell administrators to deny the old certificate (§9.1). Asking for revocation
   on line would be new network communication: a decision with a change of
   `PRIVACY.md`, not a part of this procedure.
