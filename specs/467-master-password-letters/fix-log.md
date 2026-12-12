# Fix log - 467 Every letter of a new Master Password counts

Backlog item `a-master-password-with-letters-outside-the-system-code-page` (severity 6, source
leftover:465). The item has no `## Decisions`.

## Measurement before (HEAD0 5703dc8d, on `main`)

- `.\build.cmd` -> `BUILD SUCCEEDED` (Debug x64, up to date).
- `powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc467measure\before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\465-window-text-reads\probe\wt_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Only limit-mp-cyr -Label measure-at-HEAD ..."`
  (probe ACP 1250):
  - `limit-mp-cyr SET INFO typed 7 units / 13 UTF-8 bytes; OK enabled True; dialog stayed False; asked: [#32770 'Password Change Succeeded'] Master Password successfully changed.`
  - `limit-mp-cyr RUN INFO removal with '??????1': accepted True; asked: ... You have deleted your Master Password.`
  - Registry restored, identical (SHA-256 D14024A5... before and after).
- Defect present: `Пароль1` and `??????1` are the same Master Password.
- Caller chain: Configuration > Security > *Use Master Password* (or *Change Master Password*) ->
  `CChangeMasterPassword::Validate` / `Transfer` -> `ReadMasterPasswordField` (`src/pwdmngr.cpp`) ->
  `SalGetDlgItemTextCp` -> `SalWToCpBuf(CP_ACP, ...)` (`WideCharToMultiByte(CP_ACP, 0, ...)`, default
  character and best fit) -> `CPasswordManager::SetMasterPassword` -> `CreateMasterPasswordVerifier`
  (AES key from the code-page bytes). Default configuration, reachable.
- Seen in the code too: `CChangeMasterPassword::EnableControls` compares the code-page forms of the new
  and retyped password (`strcmp`), so `Пароль1` / `Парель1` "match".

## Design (spec *Clarifications*)

Refuse a new password whose text does not survive the round trip to the code page and back; keep the
bytes of a kept password, the stored verifier and every entry read unchanged. A new UTF-8 scheme with a
verifier version would change what is stored and how credentials are protected (maintainer-owned,
stop-rules §1 *Stored data*); *Expected* names the refusal as an accepted outcome.

Consumers enumerated (fix protocol): `ReadMasterPasswordField` is called by
`CChangeMasterPassword::Validate` (current, new), `Transfer` (old, new), `EnableControls` (new,
retyped), `CEnterMasterPassword::Validate` / `Transfer`, `CRemoveMasterPassword::Validate` / `Transfer`.
Other master password reads: `src/cfgimpdlg.cpp` (the old program's master password typed in the
settings import: `SalGetDlgItemTextCp`; the automation seam `tcmasterpassword`) - entered passwords, left
unchanged. `CPasswordManager::SetMasterPassword` is called only from `CChangeMasterPassword::Transfer`
and with NULL from the Security page.

## Work

- T002 `src/common/salmasterpwd.h` (new, header-only): `SalWTextKeptInCp(cp, w, wLen)` - the text
  converted with `WideCharToMultiByte(cp, 0, ...)` and back with `MultiByteToWideChar(cp, 0, ...)` is
  the typed text unit for unit (catches the default `?` and best fit in one rule; UTF-8: a lone
  surrogate becomes U+FFFD and is refused; no memory = refused); temporary copies wiped.
  `SalNewMasterPasswordCp(cp, w, wLen, buf, bufSize)` - NOTKEPT first, then TOOLONG, else the bytes
  of `SalWToCpBuf` (identical to every entry read of the same text).
- T003 `src/saltests/mp467_tests.inc` (+ include and call in `saltests.cpp`): 1250 / 1251 / 1253 /
  UTF-8 / 932 round trips, the OK bytes equal `SalWToCpBuf`, nothing written past `bufSize`, refusals
  leave the buffer empty, 127 / 128 bytes, the letter check before the length check, the entry read
  of the Cyrillic text still gives `??????1`.
- T004 `IDS_MASTERPASSWORD_NOTKEPT` = 13912 (free slot of bundle 869, next to
  `IDS_MASTERPASSWORD_TOOLONG`), English text in `src/lang/texts.rc2`.
- T005 `src/pwdmngr.cpp`: `ReadNewMasterPasswordField` (wide read -> `SalNewMasterPasswordCp(CP_ACP,
  ..., SAL_AES_MAX_PWD_LENGTH)`) in `CChangeMasterPassword::Validate`: NOTKEPT -> the new message,
  TOOLONG -> the 465 message, `ti.ErrorOn(IDC_CHMP_NEWPWD)`. `Transfer` unchanged (same bytes).
- T007 `MasterPasswordFieldsSame`: `EnableControls` compares the wide texts of the new and retyped
  fields (wiped and freed); "empty" from the new field's unit count.
- T008 unchanged by reading: `CEnterMasterPassword` / `CRemoveMasterPassword` Validate + Transfer and
  the current-password field still use `ReadMasterPasswordField`; `cfgimpdlg.cpp` (old program's
  password, automation seam) untouched. Probe row mp-old-cyr confirms an earlier version's Cyrillic
  password (stored bytes `??????1`) still opens with the Cyrillic text.
- T009 manual `help/src/hh/salamand/dlgboxes_masterpwd_change.htm`: which new passwords are refused
  (a letter the code page cannot hold, more than 127 bytes) and that an earlier password keeps working.
- clang-format applied to the new files; `pwdmngr.cpp` only the three include comments aligned (the
  file's other pre-existing format differences left as they are).

## Translations (stop-rules §2.13)

- Step 0: `git diff $(git merge-base main HEAD) -- src/lang/texts.rc2 src/texts.rh2` - one new id
  `IDS_MASTERPASSWORD_NOTKEPT` (STRINGTABLE, key `STRINGTABLE:146:13912`); no changed ids (step 2 not
  needed). Leftover `english_fallback` rows in `salamand.origin`: 0 in every enabled language.
- Step 1: `.\build.cmd` -> BUILD SUCCEEDED; `src\vcxproj\build_langs.cmd --export-templates --module
  salamand` -> `templates exported: 1/1` (row 13912 present in the template).
- Step 3 dry run: 1 unique gap, ~300 chars, for each of cs, de, fr, nl, hu, ro, sk, es.
- Step 4: `--budget 6800` -> `DeepL characters sent this run: 2,512`, validation failures 0.
- Step 5 read-back: cs, sk, de, fr, nl, es keep the module's terms and the formal register (de *Sie*,
  fr *vous*, nl *alstublieft*, es *elija*). Pinned in `translations/ui-overrides.json` (salamand,
  note `_feature_467`): hu `IDS_MASTERPASSWORD_NOTKEPT` - 'mester jelszó' (DeepL gave 'fő jelszó'), ro
  - 'Parola Master' (DeepL gave 'Parola principală'), as 465 pinned `IDS_MASTERPASSWORD_TOOLONG`.
  First pin attempt wrote a real line break (the file keeps `\\n` escapes); fixed, merge rerun: the
  .slt rows are one line each. Merge with the pins: 0 gaps, 0 DeepL characters.
- Step 6: `python -m translate.slt --verify` -> `round-trip byte-exact for every file` (306 files).
- Step 7: `.\build.cmd full` -> BUILD SUCCEEDED.
- Layout drift: none - the merge changed only the row 13912 and its `.origin` key in each language
  (16 files, one line each) and the pins.

## Checks

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd full` -> BUILD SUCCEEDED; `.\build.cmd` after the last edit -> BUILD SUCCEEDED.
- `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: 657848 checks, 0 failed`.
- Probe `specs\467-master-password-letters\probe\mp467_probe.ps1` on the hidden desktop:
  - after, plain program (ACP 1250), `result_after_plain.txt`: PASS 14, FAIL 0 - mp-ascii / mp-cz
    set and removed with the same text, mp-cyr and mp-bestfit refused with "cannot be kept" and nothing
    set, mp-retype-cyr / mp-case OK disabled, mp-old-cyr (`??????1` set, removed by typing the
    Cyrillic text) accepted. Registry restored identical.
  - after, UTF-8 manifest copy, `result_after_utf8.txt`: PASS 10, FAIL 0 - mp-cyr-utf8 set and
    removed with the same text, mp-cyr-q-utf8 removal with `??????1` refused as a wrong password,
    mp-retype-cyr-utf8 OK disabled.
  - negative control (`src/pwdmngr.cpp` of `main` built in this tree, then restored and rebuilt),
    `result_negative_control_plain.txt`: PASS 11, FAIL 3 - exactly mp-cyr and mp-bestfit (set True) and
    mp-retype-cyr (OK enabled True).
- The item's measurement repeated: the 465 probe row (`Пароль1` set, removed with `??????1`) can no
  longer be driven - setting `Пароль1` is refused (mp-cyr); the old-version case is mp-old-cyr.

## Review

### Review 1 (independent agent, refute-first)

No MUST finding.

- SHOULD 1 (severity 5): the owner of an existing Master Password with lost letters is never told that
  it is weaker than it looks. Fixed in the feature (stop-rules rule 11): `CEnterMasterPassword::Validate`
  warns once per run (`static BOOL warnedWeak`) after a correct entry whose typed text is not kept in
  the system code page (`MasterPasswordFieldKept`, round trip; without memory it does not warn).
  New string `IDS_MASTERPASSWORD_WEAKOLD` 13913 (bundle 869), title `IDS_WARNINGTITLE`. Spec FR-009,
  Clarifications, tasks T013.
- NOTE 2: probe gaps - the change path with a Master Password already set, and the Enter Master Password
  dialog. Added rows mp-change-cyr (set `abc1`, change to the Cyrillic text: refused, `abc1` still
  opens) and mp-enter-old-cyr / mp-enter-old-q (old `??????1` password, an FTP bookmark with a scrambled
  password, the Enter dialog shown by the FTP plug-in at exit: typed Cyrillic -> warning once; typed
  `??????1` -> no warning). "Nothing set" judged by the message, not by the registry - accepted: the
  removal row after it proves nothing was set.
- NOTE 3: the help page claimed an earlier password keeps working without the code-page condition -
  fixed (help says "as long as the system code page has not changed" and mentions the warning).
- NOTE 4: CHANGELOG wording for the UTF-8 setting - fixed ("refused only for its length (or for broken
  text pasted in)") and the warning added.
- NOTE 5: `ReadNewMasterPasswordField` without memory shows the "cannot be kept" message - accepted:
  it fails safe (nothing is set) and an allocation of a 128-unit text failing is not a realistic case.
- NOTE 6: the negative control was built in the run's tree (then restored and rebuilt) - accepted as
  recorded; the tree was restored identical (`git diff` of `src/pwdmngr.cpp` against the fixed copy
  empty) and rebuilt before every later check.

Work after review 1:

- Translations of 13913 (stop-rules §2.13 again): template exported, 1 gap/language ~261 chars,
  `DeepL characters sent this run: 2,224`, validation failures 0; hu / ro pinned like 13912
  ('mester jelszó', formal register; 'Parola Master'); merge with pins 0 gaps; `translate.slt --verify`
  byte-exact; rows one line each.
- `.\build.cmd full` -> BUILD SUCCEEDED; `saltests: 657848 checks, 0 failed`;
  `check_encoding.py --strict` TOTAL: 0.
- Probe after, plain: `result_after_plain.txt` PASS 21, FAIL 0; UTF-8: `result_after_utf8.txt`
  PASS 10, FAIL 0; negative control (main's `pwdmngr.cpp`), `result_negative_control_plain.txt`:
  PASS 15, FAIL 6 - mp-cyr, mp-bestfit, mp-retype-cyr, mp-change-cyr (change accepted, old password
  no longer opens), mp-enter-old-cyr (no warning). After restoring the fixed file and rebuilding:
  saltests 0 failed, `-Only mp-enter,mp-change,mp-cyr` PASS 9, FAIL 0. Registry restored identical.

### Review 2 (independent agent, refute-first, after commit 4e7776be)

No MUST and no SHOULD finding. The reviewer re-ran saltests (657848 checks, 0 failed), the encoding
guard (TOTAL 0) and the probe `-Only mp-cyr,mp-bestfit,mp-retype,mp-old,mp-change,mp-enter` on the
hidden desktop (PASS 15, FAIL 0, registry restored identical); it enumerated the callers
(`SetMasterPassword` only from `CChangeMasterPassword::Transfer` and for removal; about a dozen
`AskForMasterPassword` calls in FTP, SFTP and DemoPlug) and the translations of 13912 / 13913.

Five NOTEs, all severity 1-2 - by the maintainer's rule (a round with only severity 1-3 findings:
no more fixing, Inbox and close) recorded in one Inbox item
`the-enter-master-password-help-page-does-not-mention-the` (source `review:467`):
1. the help page of the Enter Master Password dialog does not mention the warning;
2. "once per run" is not probed;
3. a best-fit match (`Heslo-ā1` for `Heslo-a1`) is accepted as before and then warned about with
   slightly off wording;
4. the Change / Remove dialogs do not warn about the old weak password typed as the current one;
5. when FTP asks at exit, the warning's advice cannot be followed in that session.
