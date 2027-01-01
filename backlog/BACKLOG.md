# Tandem Commander — Backlog

All planned work: bugs, features, improvements, debts, decisions and steps
owed to a person. **The order of rows is the priority**, top first. Only the
maintainer triages and reorders; agents add new items to *Inbox* and nothing
else. Each row links to its item's description `items/<slug>/desc.md`, which
is the only source of the item's data: every column except **#** and the
row's place is written by `bin/backlog.sh sync` (every
changing command of the tool runs it). Manage the backlog with
`/tandem-backlog`; run one item autonomously with `/tandem-backlog-implement`.
Formats: `specs/242-backlog-system/contracts/`. Runs: `RUNS.md`. Release
procedure: `RELEASE.md`.

Last triaged: 2027-01-01

Go to: [In progress](#in-progress) (0) · [Next](#next) (181) · [Decisions for the maintainer](#decisions-for-the-maintainer) (26) · [Person steps](#person-steps) (103) · [Inbox](#inbox) (101) · [Parked](#parked) (50) · [Rejected](#rejected) (56) · [Legend](#legend)

## In progress

| # | Item | Type | Sev | Area | Feature |
|---|---|---|---|---|---|

## Next

| # | Item | Type | Sev | Area | Who | Effort | Status |
|---|---|---|---|---|---|---|---|
| 1 | [SFTP: a window with the progress of a transfer](items/sftp-window-with-the-progress-of-a-transfer/desc.md) | improvement | 6 | sftp | agent | M | open |
| 2 | [SFTP: replace libssh2 with libssh, with the post-quantum key exchange](items/sftp-replace-libssh2-with-libssh-and-post-quantum-exchange/desc.md) | improvement | 6 | sftp | agent | L | open |
| 3 | [Group Policy foundation: policy reader, settings overlay and a probe seam](items/policy-layer-foundation/desc.md) | feature | 6 | enterprise | agent | L | open |
| 4 | [Group Policy: update control, ADMX/ADML templates and managed settings shown](items/policy-update-check-and-install/desc.md) | feature | 7 | enterprise | agent | L | open |
| 5 | [Group Policy: plug-ins, credentials, configuration and command execution](items/plugin-governance-enforcement/desc.md) | feature | 6 | enterprise | agent | L | open |
| 6 | [Explorer policies: HKLM, refresh, NoViewOnDrive and command parsing](items/explorer-policies-hklm-refresh-and-noviewondrive/desc.md) | improvement | 6 | enterprise | agent | L | open |
| 7 | [Administrator guide: deployment, policies and security review answers](items/administrator-guide-deployment-policies-security/desc.md) | improvement | 5 | enterprise | agent | M | open |
| 8 | [Git Client trust decision goes stale when the config changes in an open tab](items/git-client-trust-decision-goes-stale-when-the-config-changes/desc.md) | bug | 5 | git-client | agent | M | blocked |
| 9 | [Dark theme: black checkbox labels in plug-in windows on some Windows builds](items/dark-checkbox-labels-other-windows-builds/desc.md) | bug | 4 | other-plugins | both | M | blocked |
| 10 | [ISO plug-in: a raw 2352-byte-sector dump of a UDF VAT disc does not open](items/iso-plug-in-a-raw-2352-byte-sector-dump-of-a-udf-vat-disc/desc.md) | bug | 4 | archives | agent | S | open |
| 11 | [ISO plug-in: an NRG image of Nero v1 (NERO footer) is opened without its track table](items/iso-plug-in-an-nrg-image-of-nero-v1-nero-footer-is-opened/desc.md) | bug | 4 | archives | agent | M | open |
| 12 | [ISO plug-in: a failed NRG table read leaves its tracks for the plain-image fallback](items/iso-plug-in-a-failed-nrg-table-read-leaves-its-tracks-for/desc.md) | bug | 4 | archives | agent | S | open |
| 13 | [ISO plug-in: an NRG DAOX chunk applies track entries read past its own end](items/iso-plug-in-an-nrg-daox-chunk-applies-track-entries-read/desc.md) | bug | 4 | archives | agent | S | open |
| 14 | [ISO plug-in: an ISO 9660 + UDF image written by Windows is kept after a whole unpack](items/iso-plug-in-an-iso-9660-udf-image-written-by-windows-is-kept/desc.md) | bug | 4 | archives | agent | S | open |
| 15 | [TAR: a name with an unpaired surrogate stored as WTF-8 is read as another name](items/tar-wtf8-names-read-in-code-page/desc.md) | bug | 4 | archives | agent | M | open |
| 16 | [UnCAB: a cabinet whose entry name is refused fails without any message](items/uncab-a-cabinet-whose-entry-name-is-refused-fails-without/desc.md) | bug | 4 | archives | agent | S | open |
| 17 | [A path typed into an archive opens another letter equal only by the byte fold](items/archive-path-typed-opens-another-letter-equal-by-byte-fold/desc.md) | bug | 4 | archives | agent | M | open |
| 18 | [A binary cpio member in the last 512 bytes of the archive is not recognised](items/a-binary-cpio-member-in-the-last-512-bytes-of-the-archive-is/desc.md) | bug | 4 | archives | agent | S | open |
| 19 | [ISO plug-in: a crafted image of folders naming one directory with many lengths lists slowly](items/iso-plug-in-a-crafted-image-of-folders-naming-one-directory/desc.md) | bug | 4 | archives | agent | M | open |
| 20 | [Git Client trust value is a 32-bit hash and a hook is compared by size and time only](items/git-client-trust-value-is-a-32-bit-hash-and-a-hook-is/desc.md) | bug | 4 | git-client | agent | M | open |
| 21 | [FTP: CR, LF and NUL from a decoded address reach FTP commands and proxy CONNECT](items/ftp-cr-lf-and-nul-from-a-decoded-address-reach-ftp-commands/desc.md) | bug | 4 | ftp | agent | S | open |
| 22 | [Markdown Viewer freezes on a large code block (quadratic highlighting)](items/markdown-viewer-freezes-on-a-large-code-block/desc.md) | bug | 4 | other-plugins | agent | S | open |
| 23 | [Markdown Viewer raw HTML link hints may contact servers without consent](items/markdown-viewer-raw-html-link-hints-may-contact-servers/desc.md) | bug | 4 | privacy-security | agent | S | open |
| 24 | [PE Viewer dumps structures at file offsets it never checks against the file size](items/pe-viewer-dumps-structures-at-unchecked-file-offsets/desc.md) | bug | 4 | other-plugins | agent | M | open |
| 25 | [Portable session folder in a shared TEMP can be pre-created by another user](items/portable-session-folder-in-a-shared-temp-can-be-pre-created/desc.md) | bug | 4 | enterprise | agent | S | open |
| 26 | [Release signing passes files whose signature has no timestamp](items/release-signing-passes-files-whose-signature-lacks-timestamp/desc.md) | bug | 4 | build-release | agent | S | open |
| 27 | [Updater in an elevated instance writes and deletes in a user-writable folder](items/updater-in-an-elevated-instance-writes-through-a-user-folder/desc.md) | bug | 4 | privacy-security | agent | M | open |
| 28 | [Tree view: refresh only the expanded folder that changed](items/tree-view-refresh-only-the-expanded-folder-that-changed/desc.md) | improvement | 6 | panels-ui | agent | L | open |
| 29 | [MSI installer: per-machine WiX package built by build.cmd](items/msi-installer-build/desc.md) | feature | 6 | enterprise | agent | L | open |
| 30 | [MSI and Inno side by side: guards both ways, updater and Restart Manager](items/msi-inno-coexistence-and-updater/desc.md) | feature | 6 | enterprise | both | M | open |
| 31 | [Git Client: Clean of untracked files and a Recovery view](items/git-client-clean-of-untracked-files-and-a-recovery-view/desc.md) | feature | 5 | git-client | agent | M | open |
| 32 | [Git Client: Search view, file history and blame](items/git-client-search-view-file-history-and-blame/desc.md) | feature | 5 | git-client | agent | L | open |
| 33 | [Git Client: submodule and worktree management](items/git-client-submodule-and-worktree-management/desc.md) | feature | 5 | git-client | agent | L | open |
| 34 | [DeepL key lies in the working tree, which every local account may modify](items/deepl-key-in-a-working-tree-every-local-account-may-modify/desc.md) | improvement | 5 | tooling | both | S | open |
| 35 | [Live run: the Narrative view should tell what the run changes and why, not just "It changed the code"](items/live-run-the-narrative-view-should-tell-what-the-run-changes/desc.md) | improvement | 4 | tooling | agent | L | open |
| 36 | [ISO plug-in: a UDF image with data past its VAT does not open although the VAT is in the file](items/iso-plug-in-a-udf-image-with-data-past-its-vat-does-not-open/desc.md) | improvement | 4 | archives | agent | M | open |
| 37 | [Two builds of one commit give different binaries (no /Brepro, build-time strings)](items/builds-not-bit-reproducible/desc.md) | tech-debt | 4 | build-release | agent | M | open |
| 38 | [Git Client probes: a failed registry restore goes unnoticed and leaks options into the real key](items/git-client-probes-a-failed-registry-restore-goes-unnoticed/desc.md) | tech-debt | 4 | tooling | agent | M | open |
| 39 | [FTP: the data connection is not bound to the server's address](items/ftp-the-data-connection-is-not-bound-to-the-server-address/desc.md) | improvement | 4 | ftp | agent | M | open |
| 40 | [Git Client clones submodules by default even with a Git below the security floor](items/git-client-clones-submodules-by-default-below-the-git-floor/desc.md) | improvement | 4 | git-client | agent | S | open |
| 41 | [Machine default UI language for first starts (policy) before the Windows language](items/machine-default-ui-language-for-first-starts-policy-before/desc.md) | improvement | 4 | enterprise | agent | S | open |
| 42 | [Machine-wide defaults for new profiles instead of the every-start config.reg](items/machine-wide-defaults-for-new-profiles/desc.md) | improvement | 4 | enterprise | agent | M | open |
| 43 | [MSI release integration: release records, artifacts check, PRIVACY and README](items/msi-release-integration/desc.md) | tech-debt | 4 | enterprise | agent | S | open |
| 44 | [Update check fails behind a shared NAT: GitHub API limits 60 requests per hour](items/update-check-endpoint-rate-limit-behind-nat/desc.md) | improvement | 4 | enterprise | agent | M | open |
| 45 | [winget manifest fixes (072 audit): DisplayName, ProductCode; PrivacyUrl check](items/winget-manifest-fixes-from-072-audit/desc.md) | bug | 3 | build-release | agent | S | open |
| 46 | [translate.merge keeps a stale machine translation when the English text changes](items/translate-merge-keeps-a-stale-machine-translation-when-the/desc.md) | bug | 3 | translations | agent | S | open |
| 47 | [Desktop view (Folders plug-in) repeats its shell columns after a view-mode switch](items/desktop-view-folders-plug-in-repeats-its-shell-columns-after/desc.md) | bug | 3 | other-plugins | agent | S | open |
| 48 | [Compare Directories misses a case-only pair beside a soft-hyphen or NFD name](items/compare-directories-misses-a-case-only-pair-beside-a-soft/desc.md) | bug | 3 | panels-ui | agent | M | open |
| 49 | [Find window: the viewer next / previous file takes the first case-insensitive twin](items/find-window-the-viewer-next-previous-file-takes-the-first/desc.md) | bug | 3 | panels-ui | agent | S | open |
| 50 | [Menu bar hot keys typed after F10 arrive as code-page bytes](items/menubar-loop-wide-mnemonics/desc.md) | bug | 3 | panels-ui | agent | S | open |
| 51 | [Settings import ends the highlighting list at a damaged entry](items/settings-import-ends-the-highlighting-list-at-a-damaged/desc.md) | bug | 3 | panels-ui | agent | S | open |
| 52 | [SFTP: a Copy posted right after a failed upload and its reconnect may open nothing](items/sftp-a-copy-posted-right-after-a-failed-upload-and-its/desc.md) | bug | 3 | sftp | agent | ? | open |
| 53 | [User Menu errors name the command, not the file or folder at fault](items/user-menu-errors-name-the-file-or-folder/desc.md) | bug | 3 | panels-ui | agent | M | open |
| 54 | [A hidden User Menu batch that stops at its chcp or cd line tells nobody](items/user-menu-hidden-batch-silent-early-end/desc.md) | bug | 3 | panels-ui | agent | M | open |
| 55 | [User Menu: a shortcut command may start in the item folder, not its own Start in](items/user-menu-shortcut-start-in-folder/desc.md) | bug | 3 | panels-ui | agent | S | open |
| 56 | [Settings import ends the viewers, editors and User Menu lists at a damaged entry](items/settings-import-ends-the-viewers-editors-and-user-menu-lists/desc.md) | bug | 3 | panels-ui | agent | S | open |
| 57 | [Archive Update: an archive rewritten with its old size and time is not checked again](items/archive-update-archive-same-stamp/desc.md) | bug | 3 | archives | agent | S | open |
| 58 | [A rename via a temporary name can leave the source there silently after a cancel](items/rename-via-temp-left-silently/desc.md) | bug | 3 | file-ops | agent | S | open |
| 59 | [Screen readers get garbled names from the core path labels (CStaticText)](items/screen-readers-get-garbled-names-from-the-core-path-labels/desc.md) | bug | 3 | encoding | both | M | open |
| 60 | [SFTP: files open when a connection is lost stay allocated until exit](items/sftp-open-handles-of-lost-connection-leak/desc.md) | bug | 3 | sftp | agent | M | open |
| 61 | [SFTP: a stalled upload or a server disconnect leaks the whole session](items/sftp-session-leak-after-partial-send-or-disconnect/desc.md) | bug | 3 | sftp | agent | M | open |
| 62 | [SFTP: a server reply shorter than the protocol allows waits for the timeout](items/sftp-short-reply-waits-for-timeout/desc.md) | bug | 3 | sftp | agent | M | open |
| 63 | [Clipped labels in the Czech translation (74)](items/translations-clipped-labels-cs/desc.md) | bug | 3 | translations | both | M | open |
| 64 | [Clipped labels in the German translation (98)](items/translations-clipped-labels-de/desc.md) | bug | 3 | translations | both | M | open |
| 65 | [Clipped labels in the Spanish translation (89)](items/translations-clipped-labels-es/desc.md) | bug | 3 | translations | both | M | open |
| 66 | [Clipped labels in the French translation (159)](items/translations-clipped-labels-fr/desc.md) | bug | 3 | translations | both | L | open |
| 67 | [Clipped labels in the Hungarian translation (45)](items/translations-clipped-labels-hu/desc.md) | bug | 3 | translations | both | M | open |
| 68 | [Clipped labels in the Dutch translation (78)](items/translations-clipped-labels-nl/desc.md) | bug | 3 | translations | both | M | open |
| 69 | [Clipped labels in the Romanian translation (74)](items/translations-clipped-labels-ro/desc.md) | bug | 3 | translations | both | M | open |
| 70 | [Clipped labels in the Slovak translation (85)](items/translations-clipped-labels-sk/desc.md) | bug | 3 | translations | both | M | open |
| 71 | [ZIP does not say the temporary file is the only copy when the archive vanished](items/zip-does-not-say-the-temporary-file-is-the-only-copy/desc.md) | bug | 3 | archives | agent | S | open |
| 72 | [ISO plug-in: a valid xorriso ISO + HFS+ hybrid opens with Cannot read sector 00000020](items/iso-plug-in-a-valid-xorriso-iso-hfs-hybrid-opens-with-cannot/desc.md) | bug | 3 | other-plugins | agent | S | open |
| 73 | [Tar unpack skips FIFO and device members without a word](items/tar-unpack-skips-fifo-and-device-members-without-a-word/desc.md) | bug | 3 | archives | agent | S | open |
| 74 | [ISO plug-in: an HFS+ name with U+0000 inside is listed cut at it](items/iso-plug-in-an-hfs-name-with-u-0000-inside-is-listed-cut-at/desc.md) | bug | 3 | archives | agent | S | open |
| 75 | [ISO plug-in: an Ubuntu-style install image with an Apple partition map shows Cannot read sector #00000200](items/iso-plug-in-an-ubuntu-style-install-image-with-an-apple/desc.md) | bug | 3 | other-plugins | agent | S | open |
| 76 | [ISO plug-in: a UDF file whose track does not open is left partly written in the target](items/iso-plug-in-a-udf-file-whose-track-does-not-open-is-left/desc.md) | bug | 3 | archives | agent | S | open |
| 77 | [ISO plug-in: Cancel in the Error Creating Directory box does not stop a whole unpack](items/iso-plug-in-cancel-in-the-error-creating-directory-box-does/desc.md) | bug | 3 | archives | agent | S | open |
| 78 | [FTP: an upload that ends between another upload's existence check and its lock](items/ftp-an-upload-that-ends-between-another-upload-s-existence/desc.md) | bug | 3 | ftp | agent | M | open |
| 79 | [ISO plug-in: a UDF VAT whose descriptors cover less than its length is read with heap content](items/iso-plug-in-a-udf-vat-whose-descriptors-cover-less-than-its/desc.md) | bug | 3 | archives | agent | S | open |
| 80 | [ISO plug-in: a UDF folder of several blocks in a VAT partition is read past its mapping](items/iso-plug-in-a-udf-folder-of-several-blocks-in-a-vat/desc.md) | bug | 3 | archives | agent | S | open |
| 81 | [ISO plug-in: NRG tracks of the subchannel modes 0x0F / 0x10 / 0x11 get a wrong type or size](items/iso-plug-in-nrg-tracks-of-the-subchannel-modes-0x0f-0x10/desc.md) | bug | 3 | archives | agent | S | open |
| 82 | [ISO plug-in: an unknown UDF partition map type leaves its translation undefined](items/iso-plug-in-an-unknown-udf-partition-map-type-leaves-its/desc.md) | bug | 3 | archives | agent | S | open |
| 83 | [A path typed into an archive that matches two case twins opens the root silently](items/a-path-typed-into-an-archive-that-matches-two-case-twins/desc.md) | bug | 3 | archives | agent | S | open |
| 84 | [A typed archive target in another case of a non-ASCII letter still makes a twin](items/typed-archive-target-non-ascii-case-makes-a-twin/desc.md) | bug | 3 | archives | agent | M | open |
| 85 | [Registry Editor View: a key that cannot be opened is still read with an unset handle](items/registry-editor-view-a-key-that-cannot-be-opened-is-still/desc.md) | bug | 3 | other-plugins | agent | S | open |
| 86 | [Unpack of a tar file member whose name ends in a folder mark shows a WriteFile error](items/unpack-of-a-tar-file-member-whose-name-ends-in-a-folder-mark/desc.md) | bug | 3 | archives | agent | S | open |
| 87 | [Viewer shows a short code-page file ending in a non-ASCII letter as UTF-8](items/viewer-shows-a-short-code-page-file-ending-in-a-non-ascii/desc.md) | bug | 3 | encoding | agent | S | open |
| 88 | [Pack Overwrite into an archive reached through a symbolic link replaces the link](items/pack-overwrite-into-an-archive-reached-through-a-symbolic/desc.md) | bug | 3 | archives | agent | M | open |
| 89 | [ISO plug-in: an Xbox entry name with a NUL byte inside is listed cut at the NUL](items/iso-plug-in-an-xbox-entry-name-with-a-nul-byte-inside-is/desc.md) | bug | 3 | archives | agent | S | open |
| 90 | [ISO plug-in: an Xbox folder entry claiming a huge size allocates it before reading](items/iso-plug-in-an-xbox-folder-entry-claiming-a-huge-size/desc.md) | bug | 3 | archives | agent | S | open |
| 91 | [Git Client: a held question dropped at a tab close leaves a pull stash unannounced](items/git-client-a-held-question-dropped-at-a-tab-close-leaves-a/desc.md) | bug | 3 | git-client | agent | M | open |
| 92 | [Git Client review round 4 leftovers: cut output, temp copies, locks, tooltips](items/git-client-review-round-4-leftovers-cut-output-temp-copies/desc.md) | bug | 3 | git-client | agent | M | open |
| 93 | [Git Client hides the stash-kept line after a cut long filter error](items/git-client-hides-the-stash-kept-line-after-a-cut-long-filter/desc.md) | bug | 3 | git-client | agent | S | open |
| 94 | [Git Client log ends a quoted command early at a quote or end text inside it](items/git-client-log-ends-a-quoted-command-early-at-a-quote-or-end/desc.md) | bug | 3 | git-client | agent | M | open |
| 95 | [Git Client log shows a configured command when its last line starts with remote:](items/git-client-log-shows-a-configured-command-when-its-last-line/desc.md) | bug | 3 | git-client | agent | S | open |
| 96 | [A menu popup (main menu, context menu, Change Drive menu) is sometimes painted only partly](items/a-main-menu-popup-opened-with-the-keyboard-is-sometimes/desc.md) | bug | 3 | panels-ui | agent | - | open |
| 97 | [DBViewer CSV options: an Other separator refused after part of the settings was written](items/dbviewer-csv-options-an-other-separator-refused-after-part/desc.md) | bug | 3 | other-plugins | agent | S | open |
| 98 | [A configuration file with an unterminated quoted value name crashes the import](items/a-config-file-with-an-unterminated-quoted-name-crashes/desc.md) | bug | 3 | data-safety | agent | S | open |
| 99 | [Backlog app chat can read secrets in the tree and Auto-apply them into an item](items/backlog-app-chat-can-read-secrets-and-auto-apply-them/desc.md) | bug | 3 | tooling | agent | S | open |
| 100 | [Backlog app launcher opens an unchecked address from a stale instance's port](items/backlog-app-launcher-opens-an-unchecked-address-from-a-stale/desc.md) | bug | 3 | tooling | agent | S | open |
| 101 | [FTP: a server reply without an end grows the receive buffer without a limit](items/ftp-a-server-reply-without-an-end-grows-the-buffer-unbounded/desc.md) | bug | 3 | ftp | agent | S | open |
| 102 | [ISO plug-in: an HFS+ catalog or partition map with huge counts is trusted](items/iso-plug-in-an-hfs-catalog-or-map-with-huge-counts/desc.md) | bug | 3 | other-plugins | agent | S | open |
| 103 | [Markdown Viewer remote images have no time limit and can stall the viewer](items/markdown-viewer-remote-images-have-no-time-limit/desc.md) | bug | 3 | other-plugins | agent | S | open |
| 104 | [PNG writer of the plug-in icon cache can write past its heap buffer](items/png-writer-of-the-plug-in-icon-cache-writes-past-its-buffer/desc.md) | bug | 3 | plugin-api | agent | S | open |
| 105 | [PR comment guard passes pull requests whose changes it never checked](items/pr-comment-guard-passes-prs-whose-changes-it-never-checked/desc.md) | bug | 3 | build-release | both | S | open |
| 106 | [Git Client: interactive rebase and squash merge](items/git-client-interactive-rebase-and-squash-merge/desc.md) | feature | 3 | git-client | agent | L | open |
| 107 | [Backlog app: the item chat gives the whole page height to the conversation and a wider column](items/backlog-app-the-item-chat-gives-the-whole-page-height-to-the/desc.md) | improvement | 3 | tooling | agent | S | open |
| 108 | [winget: offer a per-user install (--scope user), proven in Windows Sandbox first](items/winget-per-user-scope-entry/desc.md) | improvement | 3 | build-release | both | M | open |
| 109 | [PictView Update Thumbnail: file time, hard links, per-file box, orientation](items/pictview-update-thumbnail-142-leftovers/desc.md) | improvement | 3 | pictview | agent | M | open |
| 110 | [Quick search: first keystroke over 100,000 non-ASCII names takes about 335 ms](items/quick-search-first-keystroke-over-100-000-non-ascii-names/desc.md) | improvement | 3 | panels-ui | agent | M | open |
| 111 | [A refused configuration file does not say which key is outside the program root](items/a-refused-configuration-file-does-not-say-which-key-is/desc.md) | improvement | 3 | panels-ui | agent | S | open |
| 112 | [Code Viewer: no Auto-Select of the code page and no explicit Set as default](items/code-viewer-no-auto-select-of-the-code-page-and-no-explicit/desc.md) | improvement | 3 | other-plugins | both | M | open |
| 113 | [The left-aside message names only the salNNN entry, not the entry it was](items/left-aside-message-names-the-entry/desc.md) | improvement | 3 | file-ops | agent | S | open |
| 114 | [SFTP: run about 1,500 connections to show the key-exchange failure gone](items/sftp-key-exchange-soak-1500-connections/desc.md) | tech-debt | 3 | sftp | agent | S | open |
| 115 | [ISO plug-in: a whole unpack of an image with audio or left-out tracks fails without saying why](items/iso-plug-in-a-whole-unpack-of-an-image-with-audio-or-left/desc.md) | improvement | 3 | archives | agent | S | open |
| 116 | [ISO plug-in: listing a disc image reads every sector of examined Form 2 files](items/iso-plug-in-listing-a-disc-image-reads-every-sector-of/desc.md) | improvement | 3 | archives | agent | M | open |
| 117 | [A cpio name stored after its data on a refused name is reported, not extracted](items/a-cpio-name-stored-after-its-data-on-a-refused-name-is/desc.md) | improvement | 3 | archives | agent | M | open |
| 118 | [Backlog app tests fail now and then removing their fixture folder with EPERM](items/backlog-app-tests-fail-now-and-then-removing-their-fixture/desc.md) | tech-debt | 3 | tooling | agent | S | open |
| 119 | [Git Client GUI probes of 449, 451 and 452 fail rows on the unchanged plug-in](items/git-client-gui-probes-of-449-451-and-452-fail-rows-on-the/desc.md) | tech-debt | 3 | tooling | agent | M | open |
| 120 | [Inno installer: display name, minimum Windows version, SYSTEM-context restart](items/inno-installer-managed-deployment-fixes/desc.md) | improvement | 3 | enterprise | agent | S | open |
| 121 | [Portable edition: a distinct identity so App Control rules can tell it apart](items/portable-edition-distinct-identity-for-app-control/desc.md) | improvement | 3 | enterprise | agent | S | open |
| 122 | [Read-only session after the lock box: probe rows and two small polish steps](items/read-only-session-after-the-lock-box-probe-rows-and-two/desc.md) | improvement | 3 | enterprise | agent | S | open |
| 123 | [Release notes: a For administrators section checked by release.py](items/release-notes-administrator-section/desc.md) | tech-debt | 3 | enterprise | agent | S | open |
| 124 | [Saved-password code frees plain and scrambled secrets without wiping them](items/saved-password-code-frees-secrets-without-wiping-them/desc.md) | tech-debt | 3 | privacy-security | agent | S | open |
| 125 | [Remove the program's runtime self-registration of the Explorer shell extension](items/shell-extension-runtime-self-registration/desc.md) | tech-debt | 3 | enterprise | agent | S | open |
| 126 | [WebView2 host hardening: worker CSP, exact document match, lockdown in Release](items/webview2-host-hardening-worker-csp-exact-match-lockdown/desc.md) | improvement | 3 | webview | agent | S | open |
| 127 | [Release checklist line of feature 425 shows a garbled Czech folder name](items/release-checklist-line-of-feature-425-shows-a-garbled-czech/desc.md) | bug | 2 | tooling | agent | S | open |
| 128 | [PE Viewer: version-resource names printed with a narrow %ls (suspected)](items/peviewer-version-names-narrow-ls/desc.md) | bug | 2 | other-plugins | agent | S | open |
| 129 | [FTP: server reply cut inside a character; Logs window caret counts bytes](items/ftp-reply-cut-and-logs-caret-bytes/desc.md) | bug | 2 | ftp | agent | S | open |
| 130 | [Renamer: two error messages still append a stale system reason](items/renamer-stale-error-reasons/desc.md) | bug | 2 | other-plugins | agent | S | open |
| 131 | [Plug-ins show a literal "%1" in Windows error texts that have inserts](items/plugins-error-text-literal-inserts/desc.md) | bug | 2 | other-plugins | agent | S | open |
| 132 | [Message box shows a plug-in's code-page URL text as UTF-8](items/msgbox-plugin-url-text-code-page/desc.md) | bug | 2 | encoding | agent | S | open |
| 133 | [Archive operations through a re-pointed name: four gaps recorded by 145 / 146](items/archive-ops-repointed-name-recorded-gaps/desc.md) | bug | 2 | archives | agent | M | open |
| 134 | [Quick search keys skip canonical reordering of combining marks](items/quick-search-keys-skip-canonical-reordering-of-combining/desc.md) | bug | 2 | encoding | agent | S | open |
| 135 | [FTP: a mask ? takes two code-page bytes of a legacy server as one letter](items/ftp-mask-letters-by-server-encoding/desc.md) | bug | 2 | ftp | agent | S | open |
| 136 | [Turkish / Azeri locale: index.html and INDEX.HTML never compare as one name](items/turkish-azeri-locale-index-html-and-index-html-never-compare/desc.md) | bug | 2 | panels-ui | agent | ? | open |
| 137 | [Archive Update: a time-zone or daylight-saving change marks an unchanged member](items/archive-update-time-zone-change-mark/desc.md) | bug | 2 | archives | both | S | open |
| 138 | [Git Client: Undo of a discard or a reset during a conflict restores only part](items/git-client-undo-of-a-discard-or-a-reset-during-a-conflict/desc.md) | bug | 2 | git-client | agent | M | open |
| 139 | [Git Client log keeps a command line that looks like a Git line before an echo](items/git-client-log-keeps-a-command-line-that-looks-like-a-git/desc.md) | bug | 2 | git-client | agent | S | open |
| 140 | [Plug-ins draw their own code-page text with GDI A functions after the UTF-8 setting is switched](items/plug-ins-draw-their-own-code-page-text-with-gdi-a-functions/desc.md) | bug | 2 | other-plugins | agent | - | open |
| 141 | [FTP parsing rules: the error is selected at a byte position, shifted by non-ASCII letters](items/ftp-parsing-rules-the-error-is-selected-at-a-byte-position/desc.md) | bug | 2 | ftp | agent | S | open |
| 142 | [RAR delete passes the bare archive name; custom packer overruns a stack buffer](items/rar-delete-passes-the-bare-archive-name-packer-overruns/desc.md) | bug | 2 | archives | agent | S | open |
| 143 | [PictView Exif highlights: crafted Canon maker notes can give two entries one number](items/pictview-exif-highlights-crafted-canon-maker-notes-can-give/desc.md) | bug | 2 | pictview | agent | S | open |
| 144 | [SFTP: an open that fails after an OK reply hides the real error or waits out the timeout](items/sftp-an-open-that-fails-after-an-ok-reply-hides-the-real/desc.md) | bug | 2 | sftp | agent | S | open |
| 145 | [UnCAB: a code-page next-cabinet name makes the whole cabinet path decoded in the code page](items/uncab-a-code-page-next-cabinet-name-makes-the-whole-cabinet/desc.md) | bug | 2 | other-plugins | agent | S | open |
| 146 | [Git Client: remote branch rename, stash rows in the graph, patches and archive](items/git-client-remote-branch-rename-stash-rows-in-the-graph/desc.md) | improvement | 2 | git-client | agent | M | open |
| 147 | [Git Client: "No staging" File Status mode](items/git-client-no-staging-file-status-mode/desc.md) | improvement | 2 | git-client | agent | M | open |
| 148 | [Git Client: compact toolbar and Open in New Window for a repository tab](items/git-client-compact-toolbar-and-open-in-new-window-for-a/desc.md) | improvement | 2 | git-client | agent | S | open |
| 149 | [Git Client: image diff, syntax colouring and LFS content in diffs](items/git-client-image-diff-syntax-colouring-and-lfs-content-in/desc.md) | feature | 2 | git-client | agent | L | open |
| 150 | [Git Client: Git LFS locks](items/git-client-git-lfs-locks/desc.md) | feature | 2 | git-client | agent | M | open |
| 151 | [The 092 name comparator reads both names to their ends (2x-16x slower sorts)](items/name-comparator-reads-whole-names/desc.md) | tech-debt | 2 | encoding | agent | M | open |
| 152 | [Mixed-template guard: no reverse rule, sinks found by variable names](items/mixed-template-guard-reverse-rule/desc.md) | tech-debt | 2 | tooling | agent | S | open |
| 153 | [7-Zip: two-form password passes in Test, F3 view, Delete and Cancel not driven](items/7zip-two-form-password-passes-not-driven/desc.md) | tech-debt | 2 | archives | agent | M | open |
| 154 | [CI: ilammy/msvc-dev-cmd@v1 is a Node 20 action with no Node 24 release](items/ci-msvc-dev-cmd-action-has-no-node-24-release/desc.md) | tech-debt | 2 | build-release | both | S | open |
| 155 | [Stale winget claims in project records and publish.ps1 order (072 audit)](items/winget-records-stale-claims-from-072-audit/desc.md) | tech-debt | 2 | build-release | agent | S | open |
| 156 | [Unpack refused at a link names a temporary folder, not the archive folder](items/unpack-refused-at-a-link-names-a-temporary-folder-not-the/desc.md) | improvement | 2 | archives | agent | S | open |
| 157 | [PictView: no Exif command and no automatic turn for TIFF and camera raw files](items/pictview-no-exif-command-and-no-automatic-turn-for-tiff-and/desc.md) | improvement | 2 | pictview | agent | M | open |
| 158 | [Refreshing a changed archive with edited files lists it twice](items/archive-refresh-lists-changed-archive-twice/desc.md) | improvement | 2 | archives | agent | M | open |
| 159 | [Git Client: per-commit author override](items/git-client-per-commit-author-override/desc.md) | improvement | 2 | git-client | agent | S | open |
| 160 | [Git Client: pinned repositories and remote URL commands](items/git-client-pinned-repositories-and-remote-url-commands/desc.md) | improvement | 2 | git-client | agent | S | open |
| 161 | [Tree view: leftovers of the empty-folder look after review round 48](items/tree-view-leftovers-of-the-empty-folder-look-after-review/desc.md) | improvement | 2 | panels-ui | agent | S | open |
| 162 | [Git Client: closing the program waits up to 10 s for a background fetch](items/git-client-ownership-question-and-unload-still-wait-on-git/desc.md) | tech-debt | 2 | git-client | agent | S | open |
| 163 | [Probe 457 signin.ps1 row Q5 fails since 461: the kept pull result locks the repository](items/probe-457-signin-ps1-row-q5-fails-since-461-the-kept-pull/desc.md) | tech-debt | 2 | tooling | agent | S | open |
| 164 | [The Enter Master Password help page does not mention the weak-password warning](items/the-enter-master-password-help-page-does-not-mention-the/desc.md) | improvement | 2 | help-docs | agent | S | open |
| 165 | [ADML policy texts in the other enabled languages](items/adml-translations-beyond-en-us/desc.md) | improvement | 2 | enterprise | agent | S | open |
| 166 | [Core leftovers: OLE drop formats, temp names, notepad switch, crash reader](items/core-leftovers-ole-drop-temp-names-notepad-crash-reader/desc.md) | tech-debt | 2 | privacy-security | agent | S | open |
| 167 | [The crash message invites a public issue without saying the report holds paths](items/crash-message-invites-a-public-issue-without-privacy-warning/desc.md) | improvement | 2 | privacy-security | agent | S | open |
| 168 | [Shared hosts: priority boost on RDS and one error box per failed settings save](items/multi-session-host-small-fixes/desc.md) | improvement | 2 | enterprise | agent | S | open |
| 169 | [Release artifacts check unpacks ZIP paths unchecked, accepts any signer](items/release-artifacts-check-unpacks-zip-paths-unchecked/desc.md) | tech-debt | 2 | build-release | agent | S | open |
| 170 | [Repository .gitignore relies on machine-local rules for secret files](items/repository-gitignore-relies-on-machine-local-secret-rules/desc.md) | tech-debt | 2 | tooling | agent | S | open |
| 171 | [Git Client drops an internal-looking echo line before the echo redaction](items/git-client-drops-an-internal-looking-echo-line-before-the/desc.md) | bug | 1 | git-client | agent | S | open |
| 172 | [Git Client progress window cut-line check misjudges 64 KiB lines](items/git-client-progress-window-cut-line-check-misjudges-64-kib/desc.md) | bug | 1 | git-client | agent | S | open |
| 173 | [A Find ignore item becomes empty when its stored path cannot be read](items/find-ignore-item-becomes-empty-when-its-path-cannot-be-read/desc.md) | bug | 1 | long-paths | agent | S | open |
| 174 | [A .gz stored name over 64 KiB with a short last part after a backslash is refused](items/gz-stored-name-over-64k-with-short-last-part-refused/desc.md) | bug | 1 | archives | agent | S | open |
| 175 | [Registry Editor Export: small leftovers of review 486 (link folder, error text, probe)](items/registry-editor-export-small-leftovers-of-review-486-link/desc.md) | bug | 1 | data-safety | agent | S | open |
| 176 | [TAR: a hard link to a name that clashes after cleaning copies the other member](items/tar-hard-link-to-name-clashing-after-cleaning-copies-other/desc.md) | bug | 1 | archives | agent | S | open |
| 177 | [106's packself probe row A-zip-noask-refused is stale since 119](items/packself-probe-stale-row/desc.md) | tech-debt | 1 | tooling | agent | S | open |
| 178 | [Plug-in threads ended by CThreadQueue leave their CCallStack registered](items/plugin-thread-kills-leave-callstack/desc.md) | tech-debt | 1 | plugin-api | agent | M | open |
| 179 | [Code Viewer: its known limitations are not stated anywhere a user can read](items/codeview-limitations-not-stated-for-users/desc.md) | improvement | 1 | help-docs | agent | S | open |
| 180 | [Retire never-built legacy utilities, dead vendored trees and stray root files](items/retire-never-built-legacy-utilities-and-dead-vendored-trees/desc.md) | tech-debt | 1 | build-release | agent | M | open |
| 181 | [run_on_hidden_desktop.ps1 breaks on log paths with cmd metacharacters](items/run-on-hidden-desktop-breaks-on-log-paths-with-cmd-chars/desc.md) | tech-debt | 1 | tooling | agent | S | open |

## Decisions for the maintainer

| # | Item | Sev | Area | Status |
|---|---|---|---|---|
| 1 | [Establish the licence of the Info-ZIP derived Reduce decoder and deflate code of the ZIP plugin](items/establish-the-licence-of-the-info-zip-derived-reduce-decoder/desc.md) | 6 | archives | open |
| 2 | [Decide how the Portables plugin may ship WTL under the Microsoft Public License](items/decide-how-the-portables-plugin-may-ship-wtl-under-the/desc.md) | 5 | build-release | open |
| 3 | [Decide how autonomous agent runs are kept away from the signing key and secrets](items/decide-how-agent-runs-are-kept-away-from-signing-and-secrets/desc.md) | 5 | tooling | open |
| 4 | [Enterprise: MSI scope and how it coexists with an Inno installation](items/enterprise-decide-msi-scope-and-inno-coexistence/desc.md) | 5 | enterprise | open |
| 5 | [Enterprise: choose the MSI toolchain and how it is vendored](items/enterprise-decide-msi-toolchain/desc.md) | 5 | enterprise | open |
| 6 | [FTP: decide whether to remove the dormant OpenSSL 1.0 FTPS code or rebuild FTPS](items/ftp-decide-on-the-dormant-openssl-1-0-ftps-code/desc.md) | 2 | ftp | open |
| 7 | [Git Client: Later ideas (Git-flow, three-way merge editor, bisect, subtrees, custom actions, hosting, Git in the panels)](items/git-client-later-ideas-git-flow-three-way-merge-editor/desc.md) | 0 | git-client | open |
| 8 | [ISO plug-in: APFS, original HFS and HFSX parts of a hybrid are never listed - mark them?](items/iso-plug-in-apfs-original-hfs-and-hfsx-parts-of-a-hybrid-are/desc.md) | 7 | other-plugins | open |
| 9 | [Keep Video CD images after a whole unpack until their video extracts whole?](items/keep-video-cd-images-after-a-whole-unpack-until-their-video/desc.md) | 7 | archives | open |
| 10 | [ISO plug-in: HFS+ resource forks beside file data are dropped by Unpack](items/iso-plug-in-an-hfs-file-with-data-and-a-resource-fork-loses/desc.md) | 7 | archives | open |
| 11 | [Markdown Viewer copy control: may a document make a click overwrite the clipboard](items/markdown-viewer-copy-control-may-a-document-make-a-click/desc.md) | 4 | other-plugins | open |
| 12 | [Ship the Network plug-in (nethood) enabled?](items/decide-ship-network-plugin-nethood/desc.md) | 3 | other-plugins | open |
| 13 | [A .gz file whose stored name is too long for Windows: refuse it or use the archive name](items/a-gz-file-whose-stored-name-is-too-long-for-windows-refuse/desc.md) | 3 | archives | open |
| 14 | [Archive Update: how to tell a member rewritten with the same size and time](items/archive-update-same-stamp-member-decision/desc.md) | 3 | archives | open |
| 15 | [FTP: should the plug-in ask a server whether it speaks UTF-8 (FEAT)?](items/ftp-ask-server-utf8-feat-decision/desc.md) | 3 | ftp | open |
| 16 | [Renamer subdirectories: list nested folder links as items or skip them](items/renamer-subdirectories-list-nested-folder-links-as-items-or/desc.md) | 3 | data-safety | open |
| 17 | [State a deliberate minimum Windows version in the program and installer?](items/decide-windows-version-floor/desc.md) | 2 | build-release | open |
| 18 | [SFTP: a recursive Change Attributes gives one mode to files and folders alike](items/decide-sftp-recursive-change-attributes-modes/desc.md) | 5 | sftp | open |
| 19 | [PE Viewer: write the dump as UTF-8 with a BOM?](items/decide-peviewer-dump-utf8-with-bom/desc.md) | 2 | other-plugins | open |
| 20 | [checkver plug-in still checks Open Salamander's site: redirect it or drop it](items/checkver-update-channel-decision/desc.md) | 2 | other-plugins | open |
| 21 | [Forced Disk Map unload in a shell command: cancel the shell window or terminate](items/forced-disk-map-unload-in-a-shell-command-cancel-the-shell/desc.md) | 2 | other-plugins | open |
| 22 | [FTP: a path whose escaped form does not fit MAX_PATH is left half-escaped](items/ftp-escaped-path-does-not-fit-decision/desc.md) | 2 | ftp | open |
| 23 | [Should the program come back after a reboot or sign-in (RESTART_NO_REBOOT)?](items/restart-after-reboot-or-sign-out/desc.md) | 1 | plugin-api | open |
| 24 | [Is the missing shell copy hook (drag out of archives into Explorer) intended?](items/copy-hook-for-drag-out-of-archives/desc.md) | 3 | archives | open |
| 25 | [FTP: two uploads under different connections can stall each other while listing](items/ftp-two-uploads-under-different-connections-can-stall-each/desc.md) | 4 | ftp | open |
| 26 | [Should the settings import carry the new WSL option of the Change Drive page (374)](items/should-the-settings-import-carry-the-new-wsl-option-of-the/desc.md) | 1 | panels-ui | open |

## Person steps

| # | Item | Area | Status |
|---|---|---|---|
| 1 | [Manual checks owed before the next release](items/manual-checks-owed-before-the-next-release/desc.md) | build-release | open |
| 2 | [Measure managed install scenarios: SYSTEM context, standard user, two RDS users](items/measure-managed-install-scenarios/desc.md) | enterprise | open |
| 3 | [Find a Windows build where plug-in checkbox labels draw black in Dark](items/dark-checkbox-labels-find-windows-build/desc.md) | other-plugins | open |
| 4 | [Drag from a ZIP or SFTP panel during a quick search acts only on the dragged item](items/drag-from-a-zip-or-sftp-panel-during-a-quick-search-acts/desc.md) | data-safety | open |
| 5 | [Drag & drop and paste routes of 194, 228, 230, 240 by hand](items/drag-drop-paste-routes-194-228-230-240-by-hand/desc.md) | data-safety | open |
| 6 | [Editing long-named archive members: the rows the feature-260 probe could not drive](items/editing-long-named-archive-members-the-rows-the-feature-260/desc.md) | archives | open |
| 7 | [Registry Editor 292: elevated checks of Move through HKEY_CLASSES_ROOT](items/registry-editor-292-elevated-hkcr-checks/desc.md) | data-safety | open |
| 8 | [FTP 303 on real servers: an upload of B.txt beside b.txt asks first](items/ftp-303-on-real-servers-an-upload-of-b-txt-beside-b-txt-asks/desc.md) | ftp | open |
| 9 | [FTP 323 by hand: Send FTP Command during an open upload, then an upload asks before overwriting](items/ftp-323-by-hand-send-ftp-command-during-an-open-upload-then/desc.md) | ftp | open |
| 10 | [Check feature 334 with real NRG and CCD disc images](items/check-feature-334-with-real-nrg-and-ccd-disc-images/desc.md) | archives | open |
| 11 | [Check feature 335 with real NRG and CloneCD dumps of Video CDs and a damaged data CD](items/check-feature-335-with-real-nrg-and-clonecd-dumps-of-video/desc.md) | archives | open |
| 12 | [Check feature 339 with a Mac-made HFS+ image holding compressed files](items/check-feature-339-with-a-mac-made-hfs-image-holding/desc.md) | archives | open |
| 13 | [Registry Editor 390: elevated check of Move from HKCR into the user Classes key](items/registry-editor-390-elevated-hkcr-move-check/desc.md) | data-safety | open |
| 14 | [Paste of a case twin from an archive and SFTP twins by hand (252)](items/paste-of-a-case-twin-from-an-archive-and-sftp-twins-by-hand/desc.md) | archives | open |
| 15 | [Paste of a long name into its own folder: check the copy name and the too long question](items/paste-of-a-long-name-into-its-own-folder-check-the-copy-name/desc.md) | long-paths | open |
| 16 | [ISO plug-in: a fuzzing pass over the HFS+, ISO 9660, Joliet and Rock Ridge readers](items/iso-plug-in-a-fuzzing-pass-over-the-hfs-iso-9660-joliet-and/desc.md) | other-plugins | open |
| 17 | [Check feature 349 with a Mac-made HFS+ image holding a moved folder](items/check-feature-349-with-a-mac-made-hfs-image-holding-a-moved/desc.md) | archives | open |
| 18 | [Check feature 365 with real Nero TAO and CloneCD multi-session dumps](items/check-feature-365-with-real-nero-tao-and-clonecd-multi/desc.md) | archives | open |
| 19 | [Check network drive names and disconnected icons with a real SMB server](items/check-network-drive-names-and-disconnected-icons-with-a-real/desc.md) | panels-ui | open |
| 20 | [Judge the quick-search tint on a real screen and try Shift and Alt keys](items/judge-the-quick-search-tint-on-a-real-screen-and-try-shift/desc.md) | panels-ui | open |
| 21 | [Backlog loop: Ctrl+C in Git Bash and the first real usage limit](items/backlog-loop-person-checks/desc.md) | tooling | open |
| 22 | [Check that Change Attributes refuses to encrypt or decrypt a junction (253)](items/check-that-change-attributes-refuses-to-encrypt-or-decrypt-a/desc.md) | data-safety | open |
| 23 | [SFTP drop folder on a real upload-only service and an ACL on a replaced file (258)](items/sftp-drop-folder-on-a-real-upload-only-service-and-an-acl-on/desc.md) | sftp | open |
| 24 | [Check that Change Attributes refuses to encrypt or decrypt a file symbolic link (272)](items/check-change-attributes-refuses-encrypting-a-file-link/desc.md) | data-safety | open |
| 25 | [Confirm a network location with a long target is refused in Browse](items/confirm-a-network-location-with-a-long-target-is-refused-in/desc.md) | long-paths | open |
| 26 | [FTP 288 on real servers: names to a code-page server, mainframe listings](items/ftp-288-real-server-checks/desc.md) | ftp | open |
| 27 | [SFTP: a folder uploaded again into a real upload-only service (279)](items/sftp-a-folder-uploaded-again-into-a-real-upload-only-service/desc.md) | sftp | open |
| 28 | [User Menu from Find results in folders of 260 or more bytes driven by a person](items/user-menu-from-find-results-in-folders-of-260-or-more-bytes/desc.md) | long-paths | open |
| 29 | [Check a volume label with accented letters written by Drive Information (300)](items/check-a-volume-label-with-accented-letters-written-by-drive/desc.md) | encoding | open |
| 30 | [Check the plug-in folder picker with a long-target network location](items/check-the-plug-in-folder-picker-with-a-long-target-network/desc.md) | other-plugins | open |
| 31 | [Check a drop onto a long-target shortcut and Browse on a long network location](items/check-a-drop-onto-a-long-target-shortcut-and-browse-on-a/desc.md) | long-paths | open |
| 32 | [Check ISO Rock Ridge names in a Shift-JIS image on a Japanese-locale Windows](items/check-iso-rock-ridge-names-in-a-shift-jis-image-on-a/desc.md) | archives | open |
| 33 | [Check feature 354 with real cooked disc images (multi-session dd copy, Linux ISOs)](items/check-feature-354-with-real-cooked-disc-images-multi-session/desc.md) | archives | open |
| 34 | [Check by hand: switching back with a WSL folder in a panel no longer freezes](items/check-by-hand-switching-back-with-a-wsl-folder-in-a-panel-no/desc.md) | panels-ui | open |
| 35 | [Disk Map closing with its menu or a shell confirmation open, with a real mouse](items/diskmap-close-real-mouse-rows/desc.md) | other-plugins | open |
| 36 | [Viewer Copy to File onto a file held open, on a FAT stick or a network share](items/viewer-copy-to-file-on-fat-or-share/desc.md) | data-safety | open |
| 37 | [Check Ctrl+X ghosting and User Menu compare names with case twins](items/check-ctrl-x-ghosting-and-user-menu-compare-names-with-case/desc.md) | panels-ui | open |
| 38 | [Confirm reconnecting a remembered drive on a password-protected share (feature 264)](items/confirm-reconnecting-a-remembered-drive-on-a-password/desc.md) | encoding | open |
| 39 | [On-screen check of the Code Viewer conversion tables (feature 262)](items/on-screen-check-of-the-code-viewer-conversion-tables-feature/desc.md) | other-plugins | open |
| 40 | [Popup menu hot keys by hand: Russian layout, DBCS and UTF-8 systems, TortoiseSVN](items/popup-hot-keys-real-keyboard-256/desc.md) | panels-ui | open |
| 41 | [Registry Editor Find: confirm quoted hex letters with a UTF-8 code page](items/regedit-find-hex-utf8-code-page-check-257/desc.md) | other-plugins | open |
| 42 | [Check drive labels and folder type names outside the code page on real hardware (289)](items/check-drive-labels-and-folder-type-names-outside-the-code/desc.md) | encoding | open |
| 43 | [FTP 277 on real servers: long PWD paths, AS/400 member names, case-insensitive lock](items/ftp-277-real-server-checks/desc.md) | ftp | open |
| 44 | [Registry Editor Find: confirm a regexp finds the end of a non-ASCII text on UTF-8](items/registry-editor-find-confirm-a-regexp-finds-the-end-of-a-non/desc.md) | other-plugins | open |
| 45 | [Share list sign-in (285) by hand: the real Windows dialog on a server that refuses the list](items/share-list-sign-in-285-by-hand-the-real-windows-dialog-on-a/desc.md) | panels-ui | open |
| 46 | [Check Copy UNC Path on a subst drive with a long non-ASCII target](items/check-copy-full-path-as-unc-on-a-subst-drive-with-a-long-non/desc.md) | long-paths | open |
| 47 | [Typed check of the Find Containing and viewer Find refusals (feature 311)](items/typed-check-of-the-find-containing-and-viewer-find-refusals/desc.md) | long-paths | open |
| 48 | [Tabs 312: real keyboard in both key modes and the Tabs page in eight languages](items/tabs-312-real-keyboard-and-eight-languages/desc.md) | panels-ui | open |
| 49 | [Check the Markdown Viewer Page Width submenu on a real screen and in eight languages](items/check-the-markdown-viewer-page-width-submenu-on-a-real/desc.md) | other-plugins | open |
| 50 | [Check the Undelete same-partition warning for a target in an accented mount folder](items/check-the-undelete-same-partition-warning-for-a-target-in-an/desc.md) | other-plugins | open |
| 51 | [Check feature 332 with a Mac-made HFS+ disc image](items/check-feature-332-with-a-mac-made-hfs-disc-image/desc.md) | archives | open |
| 52 | [Check Shift+F6 rename in place with a real keyboard and an FTP/SFTP panel](items/check-shift-f6-rename-in-place-with-a-real-keyboard-and-an/desc.md) | panels-ui | open |
| 53 | [Check feature 352 with real CloneCD dumps (one and two sessions)](items/check-feature-352-with-real-clonecd-dumps-one-and-two/desc.md) | archives | open |
| 54 | [Check feature 353 with real CloneCD dumps whose .ccd is removed](items/check-feature-353-with-real-clonecd-dumps-whose-ccd-is/desc.md) | archives | open |
| 55 | [Check feature 355 with real raw .bin and .mdf disc images, one and two sessions](items/check-feature-355-with-real-raw-bin-and-mdf-disc-images-one/desc.md) | archives | open |
| 56 | [Check feature 356 with real UDF-only disc images (Blu-ray, DVD, packet-written CD-R)](items/check-feature-356-with-real-udf-only-disc-images-blu-ray-dvd/desc.md) | archives | open |
| 57 | [Check feature 357 with real ECDC, CIF, C2D, NCD and PDI disc images, one and two sessions](items/check-feature-357-with-real-ecdc-cif-c2d-ncd-and-pdi-disc/desc.md) | archives | open |
| 58 | [Check feature 366 with a real Video CD dump: the extracted video plays whole](items/check-feature-366-with-a-real-video-cd-dump-the-extracted/desc.md) | archives | open |
| 59 | [Check by hand the WSL items of the Change Drive menu and the drive bar (374)](items/check-by-hand-the-wsl-items-of-the-change-drive-menu-and-the/desc.md) | panels-ui | open |
| 60 | [Check by hand the paste commands after switching back with a busy clipboard (375)](items/check-by-hand-the-paste-commands-after-switching-back-with-a/desc.md) | panels-ui | open |
| 61 | [Confirm Ctrl+; opens a long Documents folder whole on a real keyboard](items/confirm-ctrl-opens-a-long-documents-folder-whole-on-a-real/desc.md) | long-paths | open |
| 62 | [Registry Editor View: confirm F3 shows a whole non-ASCII text value on UTF-8](items/registry-editor-view-confirm-f3-shows-a-whole-non-ascii-text/desc.md) | other-plugins | open |
| 63 | [Typed check of hex-mode quoted letters in Find and viewer Find (feature 397)](items/typed-check-of-hex-mode-quoted-letters-in-find-and-viewer/desc.md) | encoding | open |
| 64 | [Request listings in the Intune Enterprise App Catalog, Patch My PC and Scoop](items/enterprise-catalogue-listings/desc.md) | enterprise | open |
| 65 | [Email files on a tree with an unreadable deep folder, with a mail client](items/email-files-deep-folder-with-mapi-client/desc.md) | long-paths | open |
| 66 | [Plug-in messages of feature 130 not driven (SFTP, Renamer, DiskMap, ...)](items/plugin-mixed-template-rows-130/desc.md) | other-plugins | open |
| 67 | [User Menu from the Find window driven by a person](items/user-menu-find-route-person/desc.md) | panels-ui | open |
| 68 | [Real file server rows: shares, other-script names, refused list, SMB timing](items/real-file-server-person-rows/desc.md) | panels-ui | open |
| 69 | [Delete of a cloud placeholder past 780 characters (OneDrive)](items/cloud-placeholder-deep-path-onedrive/desc.md) | data-safety | open |
| 70 | [UNC "Checking path" wait window: real Esc / Close, then an immediate exit](items/unc-wait-window-esc-and-exit/desc.md) | panels-ui | open |
| 71 | [Clipboard and real-screen rows of 124 and 127 (Registry Editor, messages)](items/clipboard-and-screen-rows-124-127/desc.md) | encoding | open |
| 72 | [Real mouse double-click on a shortcut to an accented folder (GitHub #8)](items/shortcut-accented-folder-double-click/desc.md) | panels-ui | open |
| 73 | [Start the 0.1.10 build on Windows 7 SP1 / Server 2008 R2 SP1 (GitHub #6)](items/windows-7-start-of-release-build/desc.md) | build-release | open |
| 74 | [Accented archive edits and long archive paths: rows the probes could not drive](items/archive-edit-and-long-path-rows-owed-to-person/desc.md) | archives | open |
| 75 | [On-screen sweep of 084 archivers: run the ready probes, then a visual pass](items/onscreen-sweep-084-archivers/desc.md) | archives | open |
| 76 | [On-screen sweep of 068/069: F1-F8, W1-W20 in cs and hu, V-01 to V-24, G7](items/onscreen-sweep-069-encoding-w-and-v-rows/desc.md) | encoding | open |
| 77 | [On-screen pass of 075 (small hardening): scenarios S1-S5 and gate G6](items/onscreen-pass-075-small-hardening/desc.md) | viewer | open |
| 78 | [On-screen pass of the Code Viewer: 070 quickstart scenarios and 074 gutter steps](items/onscreen-pass-codeview-070-074/desc.md) | viewer | open |
| 79 | [On-screen pass of 081: Markdown Viewer on the shared WebView2 host, sections A-D](items/onscreen-pass-081-mdview-shared-host/desc.md) | webview | open |
| 80 | [Panel tabs (078) by hand on the Release build, and the 88-byte leak watch](items/panel-tabs-078-release-pass-and-leak-watch/desc.md) | panels-ui | open |
| 81 | [Privacy fixes of 085 on screen: checks G1-G6](items/privacy-085-gui-checks-g1-g6/desc.md) | privacy-security | open |
| 82 | [Encrypted ZIP and SFTP passwords by hand: AES round trip, accented passwords](items/zip-sftp-passwords-real-keyboard-086-094/desc.md) | archives | open |
| 83 | [RAR reading and 7-Zip plug-in by hand: associations, WinRAR (087, 089)](items/rar-and-7zip-checks-087-089/desc.md) | archives | open |
| 84 | [Closing for a real update: elevated installer, sign-out, open plug-in windows](items/update-close-real-installer-signout-080-088-118/desc.md) | plugin-api | open |
| 85 | [FTP against real servers: anonymous login, non-ASCII password, SOCKS 5 proxy](items/ftp-real-server-checks-090-116-121/desc.md) | ftp | open |
| 86 | [Name identity of 092 by hand: accented names that differ only in case](items/name-identity-checks-092/desc.md) | data-safety | open |
| 87 | [New texts on screen in a translation: Archive Update (153), refusals (155)](items/dialog-texts-on-screen-153-155/desc.md) | translations | open |
| 88 | [New version check (123): design, real keyboard and mouse, screen reader](items/new-version-check-123-person-steps/desc.md) | panels-ui | open |
| 89 | [Paste, drag and drop and mouse-only routes by hand (099, 101, 107, 119, 121)](items/clipboard-drag-mouse-routes-099-101-107-119-121/desc.md) | data-safety | open |
| 90 | [Clean-machine start: the installer on Windows without the Visual C++ runtime](items/clean-machine-start-077/desc.md) | build-release | open |
| 91 | [Same-file guards on macOS / Samba and case-sensitive shares, snapshots, FAT](items/shares-snapshots-fat-same-folder-guards/desc.md) | data-safety | open |
| 92 | [Undelete on a mount point with an accented name (admin) and real EFS backups](items/undelete-mount-points-and-efs-114-115/desc.md) | other-plugins | open |
| 93 | [GitHub housekeeping: real run of the Node 24 workflows, vulnerability reporting](items/github-repo-housekeeping-091-083/desc.md) | build-release | open |
| 94 | [Antivirus reputation: Avast Whitelisting registration and a FAQ page](items/antivirus-reputation-avast-faq/desc.md) | build-release | open |
| 95 | [Backlog app: a morning in the browser on the real repository](items/backlog-app-morning-on-real-repo/desc.md) | tooling | open |
| 96 | [Backlog app: the first real run with a change made during it (feature 371)](items/backlog-app-live-edit-real-run/desc.md) | tooling | open |
| 97 | [PictView: check the Exif information menu item is offered only for photos with Exif](items/pictview-check-the-exif-information-menu-item-is-offered/desc.md) | pictview | open |
| 98 | [Information line of a long-named item: check it on screen (276)](items/information-line-of-a-long-named-item-check-it-on-screen-276/desc.md) | panels-ui | open |
| 99 | [Share root way up (284) by hand: drop onto .., a real server, Esc in the wait](items/share-root-up-284-person-rows/desc.md) | panels-ui | open |
| 100 | [Quick search ignoring accents: check with a real keyboard](items/quick-search-ignoring-accents-check-with-a-real-keyboard/desc.md) | panels-ui | open |
| 101 | [Answer GitHub issue #9 (paste fails in a folder with an exclamation mark)](items/answer-github-issue-9-paste-fails-in-a-folder-with-an/desc.md) | file-ops | open |
| 102 | [Check by hand that opening a folder found by quick search shows no flash (376)](items/check-by-hand-that-opening-a-folder-found-by-quick-search/desc.md) | panels-ui | open |
| 103 | [Delete the review scratch folder rev399scratch_eB on drive E](items/delete-the-review-scratch-folder-rev399scratch-eb-on-drive-e/desc.md) | tooling | open |

## Inbox

| Item | Type | Sev | Area | Source | Created |
|---|---|---|---|---|---|
| [Feature 482 code not clang-formatted (DBF layout tests, dbflib blank line)](items/feature-482-code-not-clang-formatted/desc.md) | tech-debt | 1 | other-plugins | review:482 | 2026-12-14 |
| [Git Client trust scan leftovers of 483: difftool.guiDefault, probe case, guiDefault text](items/git-client-trust-scan-leftovers-of-483-difftool-guidefault/desc.md) | tech-debt | 1 | git-client | review:483 | 2026-12-14 |
| [Probe library fails to verify the registry restore when started from PowerShell 7](items/probe-library-fails-to-verify-the-registry-restore-when/desc.md) | tech-debt | 3 | tooling | review:475 | 2026-12-14 |
| [SFTP host-key probe drives no key-authentication rounds](items/sftp-host-key-probe-drives-no-key-authentication-rounds/desc.md) | tech-debt | 2 | tooling | review:487 | 2026-12-14 |
| [SFTP: a key changed after Connect Once is shown against a stored fingerprint](items/sftp-key-changed-after-once-shown-as-stored-fingerprint/desc.md) | bug | 2 | sftp | review:487 | 2026-12-14 |
| [SFTP test: the hostile-open regression does not check that okbad reaches the OK branch](items/sftp-test-the-hostile-open-regression-does-not-check-that/desc.md) | tech-debt | 1 | sftp | review:476 | 2026-12-14 |
| [TAR: the RPM viewer leaks its header buffers when the signature padding is cut off](items/tar-the-rpm-viewer-leaks-its-header-buffers-when-the/desc.md) | bug | 2 | archives | review:488 | 2026-12-14 |
| [UnCAB: should the next-disk label of a cabinet header be checked at all](items/uncab-should-the-next-disk-label-of-a-cabinet-header-be/desc.md) | decision | 3 | other-plugins | review:479 | 2026-12-14 |
| [ZIP probe 481: the DEL-TWIN row passes whichever of the two twins is deleted](items/zip-probe-481-the-del-twin-row-passes-whichever-of-the-two/desc.md) | tech-debt | 1 | archives | review:481 | 2026-12-14 |
| [A renderer reload during a Markdown rebuild opens the page at the top once](items/a-renderer-reload-during-a-markdown-rebuild-opens-the-page/desc.md) | bug | 2 | webview | review:497 | 2026-12-15 |
| [A self-break hangs without a report when the process list is unavailable](items/a-self-break-hangs-without-a-report-when-the-process-list-is/desc.md) | bug | 2 | privacy-security | review:495 | 2026-12-15 |
| [Git Client progress bar jumps back to 0 % when an LFS filter or a rebase follows in the same step](items/git-client-progress-bar-jumps-back-to-0-when-an-lfs-filter/desc.md) | bug | 2 | git-client | review:503 | 2026-12-15 |
| [Git Client progress window shows its first phase text only about 0.5 s](items/git-client-progress-window-shows-its-first-phase-text-only/desc.md) | bug | 1 | git-client | review:503 | 2026-12-15 |
| [IPC probe COUNTSTART does not prove the count bound; salbreak opens objects unchecked](items/ipc-probe-countstart-does-not-prove-the-count-bound-salbreak/desc.md) | tech-debt | 2 | tooling | review:495 | 2026-12-15 |
| [ISO plug-in: a damaged NRG CUEX track order is read without a mark](items/iso-plug-in-a-damaged-nrg-cuex-track-order-is-read-without-a/desc.md) | bug | 3 | archives | review:502 | 2026-12-15 |
| [ISO plug-in: no probe unpacks a well-formed DAO data NRG image with delete](items/iso-plug-in-no-probe-unpacks-a-well-formed-dao-data-nrg/desc.md) | tech-debt | 2 | archives | review:501 | 2026-12-15 |
| [ISO plug-in: which code page reads a non-UTF-8 NRG CD-Text title](items/iso-plug-in-which-code-page-reads-a-non-utf-8-nrg-cd-text/desc.md) | decision | 3 | archives | review:499 | 2026-12-15 |
| [Settings import misses a running copy from another folder, level or older version](items/settings-import-misses-a-running-copy-from-another-folder/desc.md) | bug | 3 | data-safety | review:495 | 2026-12-15 |
| [Undelete exFAT walks a whole FAT chain for every file pointing into it](items/undelete-exfat-walks-a-whole-fat-chain-for-every-file/desc.md) | bug | 3 | other-plugins | review:489 | 2026-12-15 |
| [Undelete hides a deleted folder at its real path behind rename copies](items/undelete-hides-a-deleted-folder-behind-rename-copies/desc.md) | bug | 3 | other-plugins | review:489 | 2026-12-15 |
| [Undelete sizes the NTFS MFT and bitmap by the boot sector, not the image](items/undelete-sizes-the-ntfs-mft-and-bitmap-by-the-boot-sector/desc.md) | bug | 3 | other-plugins | review:489 | 2026-12-15 |
| [Undelete: the file progress stops short of 100% when a stream is skipped](items/undelete-the-file-progress-stops-short-of-100-when-a-stream/desc.md) | bug | 1 | other-plugins | review:491 | 2026-12-15 |
| [The winget workflow's token step runs a pwsh the runner finds on PATH](items/winget-workflow-token-step-runs-pwsh-found-on-path/desc.md) | bug | 3 | build-release | review:496 | 2026-12-15 |
| [No Unreleased changelog section after a release; entries stay in closing reports](items/after-a-release-no-unreleased-changelog-section-exists/desc.md) | bug | 4 | build-release | review:243 | 2026-12-16 |
| [Git Client: history load leftovers of 508 - a failed background load, a double load](items/git-client-history-load-leftovers-of-508-a-failed-background/desc.md) | bug | 2 | other-plugins | review:508 | 2026-12-16 |
| [Git Client: push with tags - three small gaps left after feature 507](items/git-client-push-with-tags-three-small-gaps-left-after/desc.md) | improvement | 2 | other-plugins | review:507 | 2026-12-16 |
| [Git Client: should the quick-sync push also push the tags of the branch](items/git-client-should-the-quick-sync-push-also-push-the-tags-of/desc.md) | decision | 2 | other-plugins | leftover:507 | 2026-12-16 |
| [Git Client veil fade timer can keep running after a fade of length zero](items/git-client-veil-fade-timer-can-keep-running-after-a-fade-of/desc.md) | bug | 2 | git-client | review:503 | 2026-12-16 |
| [ISO plug-in: an extracted file is not checked against its listed track reader kind](items/iso-plug-in-file-not-checked-against-listed-track-reader/desc.md) | tech-debt | 2 | archives | review:505 | 2026-12-16 |
| [ISO plug-in: flat listing trusts the last session to carry earlier ISO 9660 sessions](items/iso-plug-in-flat-listing-trusts-the-last-session-to-carry/desc.md) | decision | 7 | archives | measure:509 | 2026-12-16 |
| [Undelete cannot recover deleted files whose names are not one name, not even under a number](items/undelete-cannot-recover-deleted-files-whose-names-are-not/desc.md) | improvement | 2 | other-plugins | review:506 | 2026-12-16 |
| [Code View and MD View do not follow a live theme switch until reopened](items/code-view-and-md-view-do-not-follow-a-live-theme-switch/desc.md) | bug | 3 | other-plugins | review:512 | 2026-12-17 |
| [Configuration > General: the 'Allow only one instance' checkbox label is cut](items/configuration-general-the-allow-only-one-instance-checkbox/desc.md) | bug | 2 | panels-ui | review:512 | 2026-12-17 |
| [Dark probes: the BLANK gate misses partly painted popups](items/dark-probes-the-blank-gate-misses-partly-painted-popups/desc.md) | improvement | 2 | tooling | review:512 | 2026-12-17 |
| [Dark remap of date picker and hot key pixels has no saltests rule](items/dark-remap-of-date-picker-and-hot-key-pixels-has-no-saltests/desc.md) | tech-debt | 2 | panels-ui | review:511 | 2026-12-17 |
| [Dark theme: a checkbox may show the accent glyph after a focus or Alt change](items/dark-theme-a-checkbox-may-show-the-accent-glyph-after-a/desc.md) | bug | 3 | panels-ui | review:512 | 2026-12-17 |
| [Dark theme: a disabled checkbox label is remapped pixel by pixel on every paint](items/dark-theme-a-disabled-checkbox-label-is-remapped-pixel-by/desc.md) | improvement | 2 | panels-ui | review:512 | 2026-12-17 |
| [Dark theme: a disabled combo box's text keeps coloured ClearType fringes](items/dark-theme-a-disabled-combo-box-s-text-keeps-coloured/desc.md) | bug | 1 | panels-ui | review:512 | 2026-12-17 |
| [Dark theme: a disabled date picker's spin buttons keep the enabled look](items/dark-theme-a-disabled-date-picker-s-spin-buttons-keep-the/desc.md) | bug | 1 | panels-ui | review:512 | 2026-12-17 |
| [Dark theme: a disabled hot key field keeps the enabled field colour](items/dark-theme-a-disabled-hot-key-field-keeps-the-enabled-field/desc.md) | bug | 3 | panels-ui | review:511 | 2026-12-17 |
| [Dark theme: a disabled push button's text looks brighter than disabled labels](items/dark-theme-a-disabled-push-button-s-text-looks-brighter-than/desc.md) | bug | 2 | panels-ui | review:512 | 2026-12-17 |
| [Dark theme: a PrintWindow copy of the viewer shows a light row under the menu bar](items/dark-theme-a-printwindow-copy-of-the-viewer-shows-a-light/desc.md) | bug | 1 | viewer | review:512 | 2026-12-17 |
| [Dark theme: Confirm Delete keeps the white default-button ring](items/dark-theme-confirm-delete-keeps-the-white-default-button/desc.md) | bug | 2 | panels-ui | review:512 | 2026-12-17 |
| [Dark theme: DB Viewer's First and Last menu icons are navy on the dark face](items/dark-theme-db-viewer-s-first-and-last-menu-icons-are-navy-on/desc.md) | bug | 1 | other-plugins | review:512 | 2026-12-17 |
| [Dark theme: list views and trees select with the accent colour and an accent focus frame](items/dark-theme-list-views-and-trees-select-with-the-accent/desc.md) | bug | 2 | panels-ui | review:512 | 2026-12-17 |
| [Dark theme: sunken header strips keep the dark etched edge](items/dark-theme-sunken-header-strips-keep-the-dark-etched-edge/desc.md) | bug | 1 | panels-ui | review:512 | 2026-12-17 |
| [Dark theme: the native popups of Code View, MD View and Git Client keep a light frame](items/dark-theme-the-native-popups-of-code-view-md-view-and-git/desc.md) | bug | 2 | other-plugins | review:512 | 2026-12-17 |
| [Dark theme: what should the Colors and Internal Viewer pages show as samples](items/dark-theme-what-should-the-colors-and-internal-viewer-pages/desc.md) | decision | 2 | panels-ui | review:512 | 2026-12-17 |
| [PictView Image Properties shows Compression: No error.](items/pictview-image-properties-shows-compression-no-error/desc.md) | bug | 2 | pictview | review:511 | 2026-12-17 |
| [Plug-in property sheets show Cancel and Help in the system language](items/plug-in-property-sheets-show-cancel-and-help-in-the-system/desc.md) | bug | 1 | translations | review:511 | 2026-12-17 |
| [Disk Map out-of-memory: tests cannot tell its message from the cancel text](items/disk-map-out-of-memory-tests-cannot-tell-its-message-from/desc.md) | tech-debt | 2 | other-plugins | review:514 | 2026-12-20 |
| [Dead sign-in dialog and strings left after the old network reconnect code was removed](items/dead-sign-in-dialog-and-strings-left-after-the-old-network/desc.md) | tech-debt | 1 | translations | review:519 | 2026-12-21 |
| [Recycle Bin delete reads the short form of every item before it starts](items/recycle-bin-delete-reads-the-short-form-of-every-item-before/desc.md) | improvement | 3 | long-paths | review:518 | 2026-12-21 |
| [Recycle Bin probe of 518 runs while a file operation surrogate already runs](items/recycle-bin-probe-of-518-runs-while-a-file-operation/desc.md) | tech-debt | 1 | tooling | review:518 | 2026-12-21 |
| [Run the long-path and Unicode regression suite before every release](items/run-the-long-path-and-unicode-regression-suite-before-every/desc.md) | decision | 5 | build-release | leftover:523 | 2026-12-21 |
| [The code-page call guard of the core has small gaps left by review 3](items/the-code-page-call-guard-of-the-core-has-small-gaps-left-by/desc.md) | tech-debt | 2 | encoding | review:520 | 2026-12-21 |
| [The plug-in code-page call check misses items of nested imports and a split push/pop](items/the-plug-in-code-page-call-check-misses-items-of-nested/desc.md) | tech-debt | 2 | encoding | review:521 | 2026-12-21 |
| [Translated menu captions share an Alt letter with the window hosting the menu](items/translated-menu-captions-share-an-alt-letter-with-the-window/desc.md) | bug | 2 | translations | review:517 | 2026-12-21 |
| [Translation merge: accelerator dedupe treats a whole menu as one scope](items/translation-merge-accelerator-dedupe-treats-a-whole-menu-as/desc.md) | bug | 3 | translations | review:517 | 2026-12-21 |
| [Viewer close pending on an OK box closes its system menu every tick](items/viewer-close-pending-on-an-ok-box-closes-its-system-menu/desc.md) | bug | 1 | viewer | review:515 | 2026-12-21 |
| [Viewer exit after the long-line question still scans a huge line](items/viewer-exit-after-the-long-line-question-still-scans-a-huge/desc.md) | bug | 3 | viewer | review:515 | 2026-12-21 |
| [Viewer exit presses OK on the only-copy-in-temp message unread](items/viewer-exit-presses-ok-on-the-only-copy-in-temp-message/desc.md) | bug | 3 | viewer | review:515 | 2026-12-21 |
| [Volume checks cut a path at MAX_PATH bytes before resolving reparse points](items/volume-checks-cut-a-path-at-max-path-bytes-before-resolving/desc.md) | bug | 4 | long-paths | review:519 | 2026-12-21 |
| [Roaming settings folder and folder shortcuts held in MAX_PATH bytes](items/appdata-folder-and-folder-shortcuts-in-maxpath-bytes/desc.md) | bug | 3 | long-paths | review:524 | 2026-12-22 |
| [Archiver plug-ins get an extraction target of at most 259 bytes](items/archiver-plug-ins-extract-target-in-maxpath-bytes/desc.md) | bug | 4 | long-paths | review:524 | 2026-12-22 |
| [Plug-ins' folder picker refuses a folder of more than 259 bytes](items/folder-picker-other-dialogs-refuses-over-259-bytes/desc.md) | bug | 4 | long-paths | leftover:524 | 2026-12-22 |
| [FTP: a server name longer than 255 characters arrives numbered without a name clash](items/ftp-a-server-name-longer-than-255-characters-arrives/desc.md) | bug | 2 | ftp | review:529 | 2026-12-22 |
| [Long-path hand-over to a running copy waits 5 s when the copies differ in elevation](items/long-path-hand-over-elevated-sender-waits/desc.md) | bug | 2 | long-paths | review:524 | 2026-12-22 |
| [Make File List: a file another program makes in the last moment can still be deleted](items/make-file-list-append-decides-before-opening/desc.md) | bug | 2 | panels-ui | review:525 | 2026-12-22 |
| [Measure the RAR console program at 259 and 260 units and on long paths](items/measure-rar-console-at-259-260-units/desc.md) | tech-debt | 3 | archives | leftover:524 | 2026-12-22 |
| [SFTP, FTP: a missing path thousands of folders deep is shortened by one request a folder](items/missing-deep-server-path-asks-once-per-folder/desc.md) | bug | 3 | sftp | review:528 | 2026-12-22 |
| [Pack offers a bare archive name when the other panel folder does not fit](items/pack-offers-bare-name-when-other-panel-folder-does-not-fit/desc.md) | bug | 2 | archives | review:524 | 2026-12-22 |
| [Captions, check box texts and column names of plug-ins are taken only in the code page](items/plug-in-captions-and-column-names-only-in-the-code-page/desc.md) | improvement | 3 | plugin-api | measure:527 | 2026-12-22 |
| [Operation progress line and archiver program name cut at fixed byte buffers](items/progress-line-and-archiver-program-name-cut-at-fixed-bytes/desc.md) | bug | 1 | long-paths | review:524 | 2026-12-22 |
| [Regression suite: Ctrl+C in the tree view and an end-to-end control of the needless exact-path check](items/regression-suite-ctrl-c-in-the-tree-view-and-an-end-to-end/desc.md) | tech-debt | 2 | tooling | review:523 | 2026-12-22 |
| [SFTP and Master Password: small leftovers of the second review of 531 (check record, none requests, removal text)](items/sftp-and-master-password-leftovers-of-review-531/desc.md) | bug | 3 | sftp | review:531 | 2026-12-22 |
| [The plug-in service check can overlook a call after a wide character constant or in a macro](items/the-plug-in-service-check-can-overlook-a-call-after-a-wide/desc.md) | tech-debt | 2 | build-release | review:527 | 2026-12-22 |
| [The real long-path limit is lower than 32,766 units and attribute checks misread it](items/the-real-long-path-limit-is-lower-than-32-766-units-and/desc.md) | bug | 3 | long-paths | measure:529 | 2026-12-22 |
| [Tree view refuses an expanded folder whose path below the root has 780 bytes or more](items/tree-view-limit-of-780-bytes-below-the-root/desc.md) | improvement | 3 | long-paths | review:525 | 2026-12-22 |
| [View (F3) of an FTP file with a long name is refused by the disk cache](items/view-f3-of-an-ftp-file-with-a-long-name-is-refused-by-the/desc.md) | bug | 3 | ftp | leftover:529 | 2026-12-22 |
| [Viewer: a text dragged out of a UTF-8 or UTF-16 file carries old memory behind its end](items/viewer-dragged-unicode-text-carries-old-memory/desc.md) | bug | 3 | viewer | review:530 | 2026-12-22 |
| [Viewer: scrolling up in one giant wrapped line of UTF-8 text is about ten times slower than before 530](items/viewer-slow-scroll-up-in-a-giant-wrapped-utf-8-line/desc.md) | bug | 3 | viewer | review:530 | 2026-12-22 |
| [Viewer: three small leftovers of the second review of 530 (changed file, long line question, trace)](items/viewer-small-leftovers-of-review-530/desc.md) | bug | 2 | viewer | review:530 | 2026-12-22 |
| [Email files: four small improvements after feature 544](items/email-files-small-improvements-after-544/desc.md) | improvement | 3 | file-ops | review:544 | 2026-12-23 |
| [Find window: deleting a folder together with items inside it shows a Recycle Bin error](items/find-window-deleting-a-folder-with-items-inside-it-shows-an/desc.md) | bug | 3 | file-ops | review:542 | 2026-12-23 |
| [Permanent delete: a folder replaced by a link while the delete runs is deleted through the link](items/permanent-delete-through-a-folder-replaced-by-a-link/desc.md) | bug | 4 | file-ops | review:542 | 2026-12-23 |
| [Plug-in windows on their own threads are blurry on a monitor with another scaling](items/plug-in-windows-blurry-on-another-scaling/desc.md) | improvement | 4 | other-plugins | leftover:536 | 2026-12-23 |
| [SFTP: closing a file in the middle of a send loses the session](items/sftp-closing-a-file-in-the-middle-of-a-send-loses-session/desc.md) | bug | 4 | sftp | review:538 | 2026-12-23 |
| [Small leftovers of the third review of feature 535 (release text, linear-bound check, pin check)](items/small-leftovers-of-review-535/desc.md) | tech-debt | 2 | build-release | review:535 | 2026-12-23 |
| [Small leftovers of the third review of feature 536 (display scaling)](items/small-leftovers-of-review-536/desc.md) | tech-debt | 3 | panels-ui | review:536 | 2026-12-23 |
| [PictView: 32-bit products left after feature 537, and no panel thumbnail probe](items/small-leftovers-of-review-537/desc.md) | tech-debt | 2 | pictview | review:537 | 2026-12-23 |
| [PictView Exif Copy puts another text on the clipboard than the list shows](items/pictview-exif-copy-puts-another-text-on-the-clipboard/desc.md) | bug | 3 | pictview | review:546 | 2026-12-24 |
| [Window probe of 546: the DB Viewer case has no table to open](items/window-probe-of-546-the-db-viewer-case-has-no-table/desc.md) | tech-debt | 2 | tooling | review:546 | 2026-12-24 |
| [Open Git Client forms and File Comparator colours keep the old look](items/open-git-client-forms-and-file-comparator-colours-keep-the/desc.md) | bug | 3 | git-client | review:552 | 2026-12-26 |
| [The title bar check accepts some windows that would stay light](items/the-title-bar-check-accepts-some-windows-that-would-stay/desc.md) | improvement | 2 | tooling | review:552 | 2026-12-26 |
| [Copy to a phone: messages and names in three rare ends](items/phone-upload-messages-and-names-in-rare-ends/desc.md) | bug | 2 | other-plugins | review:562 | 2026-12-28 |
| [The full build stops in the menu check when the build folder has a long path](items/the-full-build-stops-in-the-menu-check-when-the-build-folder/desc.md) | bug | 2 | build-release | measure:561 | 2026-12-28 |
| [The note about the Tree view can stay on the wrong side of a change of tabs in a place without items](items/the-tree-view-note-after-a-change-of-tabs-in-an-empty-place/desc.md) | bug | 2 | panels-ui | review:565 | 2026-12-28 |
| [Tooltips of open windows do not follow a change of the text size](items/tooltips-of-open-windows-do-not-follow-the-text-size/desc.md) | bug | 3 | panels-ui | review:570 | 2026-12-29 |
| [Backlog app: every change during a run is refused since the folder analysis/](items/backlog-app-refuses-every-change-while-a-run-is-going/desc.md) | bug | 4 | tooling | manual | 2027-01-01 |
| [Decide about the terms of MD5 by RSA, the ISZ SDK and the TWAIN header](items/decide-the-terms-of-md5-isz-sdk-and-twain-header/desc.md) | decision | 4 | build-release | measure:571 | 2027-01-01 |

## Parked

| Item | Area | Reason |
|---|---|---|
| [unchm plug-in: a member path over 259 bytes overflows a stack buffer on F3 / F4](items/unchm-plug-in-a-member-path-over-259-bytes-overflows-a-stack/desc.md) | archives | plug-in unchm not built or shipped (plugins.cfg off); fix before enabling it; auto-triage, maintainer 2026-10-21 |
| [Unpack short-name walk: process-wide root; external archiver's unpack not driven](items/unpack-root-process-wide-latent/desc.md) | archives | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [unrar plug-in: a member name over 259 bytes overflows a stack buffer on F3 / F4](items/unrar-plug-in-a-member-name-over-259-bytes-overflows-a-stack/desc.md) | archives | plug-in not built or shipped (plugins.cfg off); fix before enabling it; maintainer 2026-10-20 |
| [Unshipped resources still carry 2023 Open Salamander-only copyright notices](items/unshipped-resources-still-carry-2023-open-salamander-only/desc.md) | build-release | minor finding (severity 1) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [winget README names a publish.ps1 check that does not exist](items/winget-readme-names-a-publish-ps1-check-that-does-not-exist/desc.md) | build-release | minor finding (severity 1) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Two @GMT snapshot folders joined by a junction could hide a folder alias](items/gmt-snapshot-folders-joined-by-junction-alias/desc.md) | data-safety | reasoned in feature 107's re-check, not reproducible without snapshots (agent sessions have no admin rights to create them) |
| [Remove the dormant start-up import of older Open Salamander configurations](items/remove-the-dormant-start-up-import-of-older-open-salamander/desc.md) | data-safety | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [A history entry with invalid text hides the entries saved after it](items/a-history-entry-with-invalid-text-hides-the-entries-saved/desc.md) | encoding | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Encoding: the sites feature 069 deliberately did not convert](items/encoding-sites-069-chose-not-to-convert/desc.md) | encoding | deliberately not on the list (069 §2): each site waits for its own condition for re-opening, stated in the item (a facade migration, the copy-hook change, a shell-boundary pass, a viewer-title pass, a new string); not a rejection |
| [Hex-mode "not hex" check selects the wrong characters after non-ASCII text](items/hex-mode-not-hex-check-selects-the-wrong-characters-after/desc.md) | encoding | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Mask syntax error selects the wrong characters in a non-ASCII mask](items/mask-syntax-error-selects-the-wrong-characters-in-a-non/desc.md) | encoding | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [The User Menu page names a new submenu end in the code page, not UTF-8](items/the-user-menu-page-names-a-new-submenu-end-in-the-code-page/desc.md) | encoding | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [FTP: a listing rule assigning one column to another decodes the decoded text again](items/ftp-a-listing-rule-assigning-one-column-to-another-decodes/desc.md) | ftp | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [FTP: upload listing cache lookup remembers a slot number instead of the listing index](items/ftp-upload-listing-cache-lookup-remembers-a-slot-number/desc.md) | ftp | minor finding (severity 1) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [CLAUDE.md names a branch ai-main that does not exist](items/claude-md-names-missing-ai-main-branch/desc.md) | help-docs | minor finding (severity 1) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Help pages still carry the 2023 Open Salamander footer](items/help-pages-carry-2023-open-salamander-footer/desc.md) | help-docs | recorded in NEXT-WORK as deliberately not on the list: cosmetic, a single mechanical pass whenever it is wanted. |
| [The manual has no page for the Markdown Viewer](items/the-manual-has-no-page-for-the-markdown-viewer/desc.md) | help-docs | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [A Documents folder of 260 or more characters opens the Desktop instead](items/a-documents-folder-of-260-or-more-characters-opens-the/desc.md) | long-paths | minor finding (severity 1) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [The question whether to create a missing folder cuts a long path inside a letter](items/the-question-whether-to-create-a-missing-folder-cuts-a-long/desc.md) | long-paths | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Automation: non-ASCII texts and captions garbled, persistent value names may collide](items/automation-ole2t-captions-and-value-names/desc.md) | other-plugins | plug-in automation not built or shipped (plugins.cfg off); fix before enabling it; auto-triage, maintainer 2026-11-01 |
| [Automation: a script folder with non-ASCII letters is shown as mojibake in the configuration](items/automation-script-folder-list-code-page/desc.md) | other-plugins | plug-in not built or shipped (plugins.cfg off); fix before enabling it; maintainer 2026-10-20 |
| [CheckVer: a non-ASCII module name in the filter list is shown garbled](items/checkver-filter-names-code-page/desc.md) | other-plugins | plug-in checkver not built or shipped (plugins.cfg off); fix before enabling it; auto-triage, maintainer 2026-11-01 |
| [CheckVer: the log shows a script path with non-ASCII letters garbled](items/checkver-log-script-path-garbled/desc.md) | other-plugins | plug-in not built or shipped (plugins.cfg off); fix before enabling it; maintainer 2026-10-20 |
| [File Comparator hex recompare: error box from the released sibling view](items/file-comparator-hex-recompare-error-box-from-the-released/desc.md) | other-plugins | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [File Comparator stores an uninitialised byte in its saved configuration](items/filecomp-stores-uninitialised-configuration-byte/desc.md) | other-plugins | minor finding (severity 1) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [ISO plug-in: an HFS+ file skipped or cancelled at extraction leaks its read buffer](items/iso-plug-in-an-hfs-file-skipped-or-cancelled-at-extraction/desc.md) | other-plugins | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Multimedia Viewer plug-in: a file path over 259 bytes overflows a stack buffer](items/mmviewer-a-file-path-over-259-bytes-overflows-a-stack-buffer/desc.md) | other-plugins | the plug-in is off in plugins.cfg and not shipped; fix before it is switched on; maintainer 2026-12-20 |
| [Multimedia Viewer: the "cannot open" message shows a non-ASCII file name as mojibake](items/mmviewer-open-error-name-mojibake/desc.md) | other-plugins | plug-in not built or shipped (plugins.cfg off); fix before enabling it; maintainer 2026-10-20 |
| [Network plug-in follows a network shortcut to a cut target of 260 or more units](items/network-plug-in-follows-a-network-shortcut-to-a-cut-target/desc.md) | other-plugins | plug-in nethood not built or shipped (plugins.cfg off); fix before enabling it; auto-triage, maintainer 2026-10-22 |
| [Off archive plug-ins (unchm, unrar, unmime, unole) skip the 087 name rule](items/off-archive-plug-ins-skip-the-087-name-rule/desc.md) | other-plugins | plug-ins unrar, unchm, unmime, unole not built or shipped (plugins.cfg off); fix before enabling them; maintainer 2026-12-13 |
| [Registry Editor Find: Whole words ignores punctuation that the help names](items/regedit-find-whole-words-punctuation/desc.md) | other-plugins | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [UnMIME: the extraction progress title shows a non-ASCII mail file name as mojibake](items/unmime-progress-title-name-mojibake/desc.md) | other-plugins | plug-in not built or shipped (plugins.cfg off); fix before enabling it; maintainer 2026-10-20 |
| [UnMIME: an attachment name with an unpaired surrogate is read in the code page](items/unmime-wtf8-name-read-in-code-page/desc.md) | other-plugins | plug-in unmime not built or shipped (plugins.cfg off); fix before enabling it; auto-triage, maintainer 2026-11-01 |
| [A program started from the panel fails, from Explorer works (not reproduced)](items/command-shell-environment-not-reproduced/desc.md) | panels-ui | parked as not reproduced (decision of 2026-08-31, `specs/073-fix-cmdshell-env/spec.md` Clarifications); no product change until `evidence/capture.cmd` captures a live occurrence. |
| [Ctrl+X ghosts a name in the other panel that shows a case twin folder](items/ctrl-x-ghosts-a-name-in-the-other-panel-that-shows-a-case/desc.md) | panels-ui | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Leaving a folder by other ways during quick search briefly shows the whole folder](items/leaving-a-folder-by-other-ways-during-quick-search-briefly/desc.md) | panels-ui | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Shell extensions in the panel background menu and the Find window never answer typed hot keys](items/menuchar-owner-routing/desc.md) | panels-ui | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Share list: a list a server never finishes (more data without an end) is shown as if it were whole](items/share-list-a-list-a-server-never-finishes-more-data-without/desc.md) | panels-ui | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [The stored main window icon index is checked against the count, not the last index](items/the-stored-main-window-icon-index-is-checked-against-the/desc.md) | panels-ui | minor finding (severity 1) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [User Menu through a shell: a UNC panel folder runs the command in C:\\Windows](items/user-menu-unc-folder-pushd/desc.md) | panels-ui | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [SDK: state that GetErrorText returns UTF-8 (B-3 contract half)](items/geterrortext-utf8-contract/desc.md) | plugin-api | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Plug-in interface does not say that column names are code-page text](items/plug-in-interface-does-not-say-that-column-names-are-code/desc.md) | plugin-api | minor finding (severity 1) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Registry facade: deleting a value and opening keys use the ANSI API with UTF-8 names](items/registry-wide-deletevalue-and-key-names/desc.md) | plugin-api | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [SFTP: a folder uploaded again whose files are all there ends with a misleading folder box](items/sftp-a-folder-uploaded-again-whose-files-are-all-there-ends/desc.md) | sftp | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [SFTP: questions and reasons are untranslated English literals](items/sftp-english-literal-messages/desc.md) | sftp | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [SFTP: a stopped listing shows as the directory; an empty NAME ends it](items/sftp-listing-end-ambiguities/desc.md) | sftp | Kept by feature 133: a listing stopped by the user is shown as the directory (old behaviour, kept); an empty name or NAME packet cannot be told apart from the end through `libssh2_sftp_readdir_ex`. |
| [The encoding guard does not read header files; plug-in headers convert names leniently](items/check-encoding-skips-header-files/desc.md) | tooling | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Loop tool tests leave a temporary git folder behind on every test](items/loop-tool-tests-leave-a-temporary-git-folder-behind-on-every/desc.md) | tooling | minor finding (severity 1) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [Probe 251 opens the Tabs-shifted page for its Viewers rows (page index 19)](items/probe-251-opens-the-tabs-shifted-page-for-its-viewers-rows/desc.md) | tooling | minor finding (severity 2) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |
| [The 081 Markdown Viewer probe takes a window with an empty title for the viewer](items/the-081-markdown-viewer-probe-takes-a-window-with-an-empty/desc.md) | tooling | minor finding (severity 1) parked in the one-time cleanup of Next; reopen when it bothers a user or the area is worked on; maintainer 2026-11-06 |

## Rejected

| Item | Area | Reason |
|---|---|---|
| [7-Zip: an archive that mixes the two password forms stays mixed](items/7zip-mixed-password-forms-stay-mixed/desc.md) | archives | feature 093, listed under NEXT-WORK §C Decided - not to do: the plug-in cannot re-encrypt, so an archive holding items under both password forms stays mixed. |
| [ISO plug-in: HFS+ names with an unpaired surrogate are changed to U+FFFD](items/uniso-hfs-names-lossy-surrogates/desc.md) | archives | merged into plugin-encoding-scan-strict-in-build, which fixes it before it switches the strict scan on; maintainer 2026-12-20 |
| [ISO plug-in: a Joliet file name with an unpaired surrogate is garbled, other letters too](items/uniso-joliet-file-names-wtf8-garbled/desc.md) | archives | merged into plugin-encoding-scan-strict-in-build, which fixes it before it switches the strict scan on; maintainer 2026-12-20 |
| [Unpacking to a network server that stops answering hangs the main window](items/unpack-to-a-server-that-stops-answering-hangs-the-window/desc.md) | archives | merged into unpack-repeated-after-cancel-leaves-or-deletes-an-empty, which holds its whole text; maintainer 2026-12-27 |
| [ZIP: the archive comment and the self-extractor stay code page](items/zip-comment-and-sfx-stay-code-page/desc.md) | archives | features 094 (2026-10-02) and 104/121, listed under NEXT-WORK §C Decided - not to do: the ZIP comment is code page by format; the self-extractor routes and the SFX password prompt stay code page because no SFX package is shipped (the routes are unreachable). |
| [ZIP: a code-page .set file that looks like UTF-8 is misread on import](items/zip-set-import-and-favourites-wide/desc.md) | archives | covered by the decision recorded in zip-comment-and-sfx-stay-code-page: no SFX package is shipped, the self-extractor routes (import of .set files, favourites) are unreachable and stay code page; re-open together with that item if an SFX package ships; maintainer 2026-10-23 |
| [Copying a folder into itself or its own subfolder makes a snapshot copy](items/folder-copy-into-itself-makes-snapshot/desc.md) | data-safety | feature 107, 2026-10-04: recorded under Decisions recorded (spec.md) in specs/107-folder-alias-move/fix-log.md L142-145 and listed under NEXT-WORK §C Decided - not to do: a folder COPY into itself or its own subfolder stays a snapshot copy (by name and through an alias alike, as before); nothing is lost, the script is built before anything is written - only Move into itself is refused. |
| [Same-file checks on file systems without file ids stay approximate](items/identity-limits-without-file-ids/desc.md) | data-safety | features 103 (2026-10-03) and 107 (2026-10-04), listed under NEXT-WORK §C Decided - not to do: where the file system gives no ids, identity is judged by size and times; each limit is recorded with its reason (e.g. a local folder vs. its WebDAV path kept as two file systems to avoid refusing uploads to WebDAV). |
| [B-2: panel sort, archive listings and plug-in services keep the old comparison](items/b2-systemic-name-comparison-not-implemented/desc.md) | encoding | maintainer 2026-10-04: the remaining B-2 systemic work is not implemented - it changes what users see (panel order, archive and plug-in listings) or what plug-ins get, with the highest regression risk for a mostly theoretical gain; every identity decision that could lose data was converted (092) and the losses found since were fixed one by one (103, 107-110, 112, 113, 115, 117, 119). Re-open only with a concrete wrong-file or lost-data scenario. |
| [Bug report's module line from an install folder outside the code page](items/bug-report-module-line-install-path/desc.md) | encoding | merged into moving-with-permissions-reads-them-by-a-code-page-call to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Command line: a COMSPEC path outside ASCII is read through the code page](items/command-line-comspec-read-wide/desc.md) | encoding | merged into lossy-code-page-fallbacks-for-icons-shares-and-streams to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Drive Information turns a volume label outside the code page into question marks](items/drive-information-turns-a-volume-label-outside-the-code-page/desc.md) | encoding | not repoduced |
| [GetSHObjectName converts through CP_ACP and cuts at MAX_PATH (server links)](items/getshobjectname-code-page-cut-server-links/desc.md) | encoding | merged into lossy-code-page-fallbacks-for-icons-shares-and-streams to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Logging in to an inaccessible UNC path with a non-ASCII share name uses code-page APIs](items/logging-in-to-an-inaccessible-unc-path-with-a-non-ascii/desc.md) | encoding | merged into moving-with-permissions-reads-them-by-a-code-page-call to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Paste and drop of our own files keep a code-page fallback for a name on low memory](items/paste-and-drop-of-our-own-files-keep-a-code-page-fallback/desc.md) | encoding | merged into drop-onto-user-menu-bar-command-line-or-viewer-long-names to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Sort the remaining code-page conversions into names and real code-page data](items/sort-the-remaining-code-page-conversions/desc.md) | encoding | merged into lossy-code-page-fallbacks-for-icons-shares-and-streams to save runs - one run does the work of both; maintainer 2026-12-20 |
| [The core reads volume names with the code-page API on UTF-8 paths](items/the-core-reads-volume-names-with-the-code-page-api-on-utf-8/desc.md) | encoding | merged into moving-with-permissions-reads-them-by-a-code-page-call to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Add CET shadow-stack and Spectre mitigations; give fcremote GS and CFG](items/binary-hardening-flags-cetcompat-qspectre/desc.md) | enterprise | merged into dll-search-order-hardening to save runs - one run does the work of all its parts; maintainer 2026-12-25 |
| [Plan the signing-certificate renewal so installed copies keep updating](items/code-signing-certificate-renewal-plan/desc.md) | enterprise | merged into ci-builds-only-debug-and-runs-none-of-the-build-checks to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Group Policy: ADMX/ADML templates generated from one policy catalog](items/policy-admx-adml-templates/desc.md) | enterprise | merged into policy-update-check-and-install to save runs - one run does the work of all its parts; maintainer 2026-12-25 |
| [Group Policy: credentials, configuration export/import and command execution](items/policy-credentials-config-and-execution-controls/desc.md) | enterprise | merged into plugin-governance-enforcement to save runs - one run does the work of all its parts; maintainer 2026-12-25 |
| [Group Policy: show managed settings and a Managed policies diagnostics dialog](items/policy-managed-settings-ui-and-diagnostics/desc.md) | enterprise | merged into policy-update-check-and-install to save runs - one run does the work of all its parts; maintainer 2026-12-25 |
| [Release provenance: pinned CI actions, published hashes, build attestations](items/release-provenance-and-pinned-ci-actions/desc.md) | enterprise | merged into ci-builds-only-debug-and-runs-none-of-the-build-checks to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Saved FTP and SFTP passwords: DPAPI by default and a stronger key derivation](items/saved-passwords-dpapi-and-stronger-kdf/desc.md) | enterprise | merged into sftp-login-with-a-one-time-code to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Generate an SBOM per release and check vendored versions for known CVEs](items/sbom-and-vendored-cve-check-per-release/desc.md) | enterprise | merged into dll-search-order-hardening to save runs - one run does the work of all its parts; maintainer 2026-12-25 |
| [Copy and permanent delete refuse a file whose name ends with a dot or a space](items/copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space/desc.md) | file-ops | merged into drag-and-drop-and-the-shell-context-menu-act-on-twin-when to save runs - one run does the work of both; maintainer 2026-12-23 |
| [Delete to the Recycle Bin leaves what the Recycle Bin refuses although the user chose to delete it permanently](items/delete-to-the-recycle-bin-leaves-what-the-recycle-bin/desc.md) | file-ops | merged into drag-and-drop-and-the-shell-context-menu-act-on-twin-when to save runs - one run does the work of both; maintainer 2026-12-23 |
| [Occupied space of compressed or sparse files fails for accented names](items/occupied-space-of-a-compressed-file-fails-for-accented-names/desc.md) | file-ops | merged into moving-with-permissions-reads-them-by-a-code-page-call to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Deleting to the Recycle Bin can end half done without any message](items/recycle-bin-delete-that-ends-half-done-is-not-reported/desc.md) | file-ops | merged into one-path-length-rule-and-the-recycle-bin-limit to save runs - one run does the work of both; maintainer 2026-12-20 |
| [FTP: user name, address and initial path keep their buffers (refused, never cut)](items/ftp-user-address-path-not-widened/desc.md) | ftp | feature 116, 2026-10-05 (listed under NEXT-WORK §C Decided - not to do): user name, address and initial path are not widened - they are parts of the plug-in's paths; 104's refusal ("too long", the dialog stays open, the stored value stays) remains, nothing is cut. |
| [Git Client: own themed dialog for passwords and SSH passphrases](items/git-client-own-themed-dialog-for-passwords-and-ssh/desc.md) | git-client | neni treba |
| [Archive Update: Copy Selected To refuses an edited member whose target path is over 259 units](items/archive-update-copy-selected-to-refuses-long-targets/desc.md) | long-paths | merged into 259-byte-limits-kept to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Changing to a plug-in path cuts the name to focus at 259 bytes and may focus another item](items/changing-to-a-plug-in-path-cuts-the-name-to-focus-at-259/desc.md) | long-paths | merged into plug-in-interface-for-long-paths to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Compare Directories stops at paths over 259 bytes](items/compare-directories-refuses-paths-over-259-bytes/desc.md) | long-paths | merged into 259-byte-limits-kept to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Registry Editor shows up to five too-long boxes on each Enter below a 259-byte key](items/registry-editor-shows-up-to-five-too-long-boxes-on-each/desc.md) | long-paths | merged into plug-in-interface-for-long-paths to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Relative path under a deep plug-in file-system path is refused: the core buffer for GetFullFSPath is MAX_PATH](items/relative-path-under-a-deep-plug-in-file-system-path-is/desc.md) | long-paths | merged into plug-in-interface-for-long-paths to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Renamer: a new name is capped at 259 bytes; a subfolder item refused at 260](items/renamer-long-new-name-limits/desc.md) | long-paths | merged into ftp-local-long-paths to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Renamer: the New name field holds only 519 bytes of a typed pattern](items/renamer-the-new-name-field-holds-only-519-bytes-of-a-typed/desc.md) | long-paths | merged into ftp-local-long-paths to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Rescue path goes to the Windows drive root when Documents needs more than 259 bytes](items/rescue-path-goes-to-the-windows-drive-root-when-documents/desc.md) | long-paths | merged into 259-byte-limits-kept to save runs - one run does the work of both; maintainer 2026-12-20 |
| [The archiver auto-configuration folder list shows a 259-byte path cut and stores it cut](items/the-archiver-auto-configuration-folder-list-shows-a-259-byte/desc.md) | long-paths | merged into 259-byte-limits-kept to save runs - one run does the work of both; maintainer 2026-12-20 |
| [User Menu list commands refused when the first selected item does not fit 259 bytes](items/user-menu-list-commands-refused-when-the-first-selected-item/desc.md) | long-paths | merged into 259-byte-limits-kept to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Checksum: an OEM-encoded list's accented names stay "missing"](items/checksum-oem-lists-not-guessed/desc.md) | other-plugins | feature 117 (research E2), listed under NEXT-WORK §C Decided - not to do: OEM is never guessed - no signal tells an OEM list from a code-page list, so a guess would mis-read correct lists. |
| [DB Viewer: Find misses letters outside the system code page](items/db-viewer-find-misses-letters-outside-the-code-page/desc.md) | other-plugins | merged into internal-viewer-shows-utf-16-text-as-garbage to save runs - one run does the work of both; maintainer 2026-12-20 |
| [DB Viewer: a field length of 1000 or more shows a broken thousands separator](items/dbviewer-field-length-separator/desc.md) | other-plugins | merged into plugin-encoding-scan-strict-in-build, which fixes it before it switches the strict scan on; maintainer 2026-12-20 |
| [Renamer: the preview shows a name with an unpaired surrogate as mojibake](items/renamer-wtf8-names-shown-as-mojibake/desc.md) | other-plugins | merged into plugin-encoding-scan-strict-in-build, which fixes it before it switches the strict scan on; maintainer 2026-12-20 |
| [A plug-in's Save dialog may open the program's last folder, not the panel's](items/save-dialogs-initial-folder-left-to-windows/desc.md) | other-plugins | feature 121, 2026-10-06 (listed under NEXT-WORK §C Decided - not to do): measured as Windows' per-program first-folder rule, by design; putting the folder into `lpstrFile` did not change it; only `IFileDialog::SetFolder` would - a change of API, a feature of its own if wanted. The 121 change was reverted. |
| [Undelete can write a damaged file after Retry on a write error](items/undelete-retry-after-a-write-error-damages-the-file/desc.md) | other-plugins | merged into unpack-repeated-after-cancel-leaves-or-deletes-an-empty, which holds its whole text; maintainer 2026-12-27 |
| [Find Files misses text in UTF-16 files and accented letters in other case](items/find-files-content-search-misses-utf-16-and-letter-case/desc.md) | panels-ui | merged into internal-viewer-shows-utf-16-text-as-garbage to save runs - one run does the work of both; maintainer 2026-12-20 |
| [PictView: the GIF comment stays ASCII or UTF-8](items/pictview-gif-comment-stays-ascii-or-utf8/desc.md) | pictview | feature 120, 2026-10-06 (listed under NEXT-WORK §C Decided - not to do): GIF89a defines the comment extension as 7-bit ASCII and has no Unicode alternative; the comment stays ASCII or UTF-8. |
| [Closing for an update: four limitations accepted by feature 080](items/update-close-accepted-limitations-of-080/desc.md) | plugin-api | Accepted as known limitations by feature 080 (REMAINING-WORK.md P3, 2026-09-20): each needs an extreme case (a plug-in `Release()` hanging for half a minute), is what a forced close asks for, concerns only the first update from 0.1.7, or is the single `WM_CLOSE` the Restart Manager itself sends. Re-open only with a new reason. |
| [Installer update close: some plug-in windows and every dialog still decline](items/update-close-declining-windows-kept/desc.md) | plugin-api | features 118 and 121, 2026-10-06 (listed under NEXT-WORK §C Decided - not to do): a window that holds something the user would lose declines - the Batch Renamer always (masks, Undo), a Checksum Calculate window until every calculated type is saved; dialogs and message boxes always decline, including FTP's Logs / Welcome *Save* dialogs. |
| [SFTP: a password typed in sftp:user:password@host is not split off](items/sftp-address-password-not-split/desc.md) | sftp | feature 085 (research R1), listed under NEXT-WORK §C Decided - not to do: recorded, not changed - unreachable in practice, because the server rejects such a user name, the session never lists and the path is never recorded; the typed text itself is covered by the history sinks 085 fixed. |
| [SFTP: a hostile server makes the program read past a reply when it resolves a link](items/sftp-link-length-of-the-reply-is-not-checked/desc.md) | sftp | merged into sftp-libssh2-security-fixes-made-after-1-11-1 to save runs - one run does the work of both; maintainer 2026-12-23 |
| [SFTP: post-quantum key exchange (mlkem768x25519-sha256)](items/sftp-post-quantum-key-exchange/desc.md) | sftp | replaced by sftp-replace-libssh2-with-libssh-and-post-quantum-exchange, which brings the post-quantum exchange with libssh; maintainer 2027-01-01 |
| [Two stray files are tracked in the repository root](items/two-stray-files-are-tracked-in-the-repository-root/desc.md) | tooling | merged into ci-builds-only-debug-and-runs-none-of-the-build-checks to save runs - one run does the work of both; maintainer 2026-12-20 |
| [Translation merge keys by bundle ordinal; removing a bundle needs a re-key](items/translate-merge-bundle-rekey/desc.md) | translations | merged into translated-menus-show-the-last-caption-on-every-popup to save runs - one run does the work of both; maintainer 2026-12-20 |

## Legend

The first column of each table is the allowed value; the tool reads the
vocabularies from here. Adding a value = adding a row.

### Types

| Value | Meaning |
|---|---|
| `bug` | the program does something wrong |
| `feature` | a new capability |
| `improvement` | an existing capability made better |
| `tech-debt` | internal work with no direct user-visible change |
| `decision` | a question only the maintainer can answer |
| `person-step` | a check or action that needs a person (real keyboard, clipboard, hardware, a server, a release step) |

### Statuses

| Value | Meaning | Section |
|---|---|---|
| `new` | recorded, not triaged | Inbox |
| `open` | triaged, waiting for work | Next / Decisions / Person steps |
| `blocked` | triaged, cannot proceed now — `reason` says why | Next / Decisions / Person steps |
| `in-progress` | a feature is being implemented — `feature` says which | In progress |
| `parked` | deliberately not now — `reason` says why | Parked |
| `rejected` | decided not to do — re-open only with a new reason | Rejected |

A finished item is removed (git, `specs/FEATURE-HISTORY.md` and the
feature's spec keep the record); there is no `done` status.

### Severity

| Value | Meaning |
|---|---|
| `9`–`10` | data loss or a crash in a common scenario |
| `7`–`8` | data loss in a narrow scenario, or a crash in an unusual one |
| `4`–`6` | a function does not work; a workaround exists |
| `1`–`3` | cosmetic or wording |
| `0` | trivial |

For features and improvements the number expresses importance on the same
scale.

### Areas

| Value | Meaning |
|---|---|
| `build-release` | build, signing, installer, winget, CI, releases |
| `translations` | translation pipeline, language files, layout of translated dialogs |
| `encoding` | UTF-8 / WTF-8 contracts, code-page residue, text in controls and titles |
| `long-paths` | long paths and names, buffers, refusals instead of cuts |
| `file-ops` | copy, move, delete, rename, attributes in the core |
| `data-safety` | same-file guards, safe replace, links — anything that can lose data |
| `panels-ui` | panels, menus, dialogs, keyboard, command line of the core |
| `viewer` | the built-in viewer and the Code / Markdown viewers' core side |
| `archives` | archives in the core, the disk cache, external archivers, ZIP and 7-Zip plug-ins |
| `plugin-api` | the plug-in interface, loading, closing for an update |
| `webview` | the shared WebView2 host |
| `privacy-security` | network communication, credentials, `PRIVACY.md` claims |
| `ftp` | the FTP plug-in |
| `sftp` | the SFTP plug-in |
| `pictview` | the PictView plug-in |
| `git-client` | the Git Client plug-in (feature 449) |
| `enterprise` | corporate deployment and management: MSI, Group Policy / ADMX, managed updates, plug-in governance, security review, multi-session hosts (`architecture/13-enterprise-readiness.md`) |
| `other-plugins` | every other plug-in (Registry Editor, Renamer, Undelete, Disk Map, Checksum, …) |
| `help-docs` | the manual, README, architecture and project documents |
| `tooling` | probes, checkers, scripts, the backlog itself |

### Sources

| Value | Meaning |
|---|---|
| `manual` | added by hand |
| `github#N` | GitHub issue N (`issue.md` holds its text) |
| `review:NNN` | found by a review of feature NNN |
| `leftover:NNN` | left open by feature NNN |
| `measure:NNN` | found by measuring during feature NNN |
| `probe:NNN` | found by a probe of feature NNN |
| `next-work` | migrated from `specs/NEXT-WORK.md` with no identifiable origin |
| `analysis:YYYY_MM_DD` | a finding of the security analyses in `analysis/YYYY_MM_DD/` (`analysis/README.md`); the first line of *Evidence* is `Analysis:` with links to the reports and the finding ids |

### Who

| Value | Meaning |
|---|---|
| `agent` | an agent can do it alone |
| `person` | needs a person |
| `both` | an agent does most of it; a person finishes or checks |

### Effort

| Value | Meaning |
|---|---|
| `S` | hours |
| `M` | about a day |
| `L` | several days or a feature series |
| `?` | unknown |
