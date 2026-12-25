---
title: Machine default UI language for first starts (policy) before the Windows language
type: improvement
status: open
severity: 4
area: enterprise
source: leftover:472
who: agent
created: 2026-12-13
updated: 2026-12-25
verified: -
effort: S
feature: -
related: [machine-wide-defaults-for-new-profiles]
depends-on: [policy-layer-foundation]
reason: -
---

# Machine default UI language for first starts (policy) before the Windows language

## Problem

An administrator cannot choose the language a first start uses. Since feature 472 a start with no stored language picks it silently (the Windows UI language when a module of it is installed, else English), but nothing an administrator controls is read before that choice: the program reads no policy of its own, and `config.reg` is imported only after the language module is loaded (its import shows localized messages). On mandatory or non-persistent profiles of a non-English site whose Windows language is not shipped (or differs from the wanted one) every logon starts in English.

## Evidence

Feature 472 (`specs/472-first-start-language/fix-log.md`, *Scope decisions*; spec *Clarifications*): the part "a machine default language (policy or HKLM preference) is read before the user's locale" of backlog item `first-start-language-dialog-blocks-managed-profiles` was left out by stop-rules §2.14 - the policy root is the maintainer's open decision (`enterprise-decide-policy-root-and-semantics`; `architecture/13-enterprise-readiness.md` §5.1, §13 decision 3) and a new HKLM location is registry layout.

Sites at 472: `WinMainBody` (`src/salamdr1.cpp`, label `FIND_NEW_SLG_FILE`: the early read of `Configuration\Language`, then `CLanguageSelectorDialog::GetPreferredLanguageIndex(NULL, FALSE)`); the rule `src/common/salslgpick.h` (`SalSlgPickIndex`); the `config.reg` import `ImportConfiguration` later in `WinMainBody`.

## Expected

A machine default language from the policy layer (a recommended `Language` policy, read by the reader of `policy-layer-foundation` before the early language read) is used when the user's configuration names no language, before the Windows UI language; a module the policy names that is not installed falls back to the 472 order; a probe drives it through the policy seam (Debug).

## Notes

- Option to weigh in the same feature: read the `Language` value of `config.reg` (the documented admin channel, imported at every start) before the choice, so that its language applies at all. By reading (review of 472, not measured): the early read of `Configuration\Language` runs before the import at every start, `LoadConfig` does not read `Language` (`mainwnd2.cpp`, commented out), and the first start's `SaveConfig` writes the automatic choice over the imported value - so a `Language` in `config.reg` seems to take effect only when nothing saves the configuration between starts; measure it first. It needs a parse of the file into a memory registry before the language module is loaded (no localized messages possible there).
- Related to `machine-wide-defaults-for-new-profiles` (recommended policies for fresh profiles in general); this item is only the language, which must be known before anything else is shown.

## Log

- 2026-12-13 — created (source leftover:472)
- 2026-12-13 — moved to Next
- 2026-12-25 — related item enterprise-decide-policy-root-and-semantics closed: SOFTWARE\Policies\Tandem Commander in HKLM and HKCU, HKLM wins; Recommended subkey; malformed values ignored and shown, unreadable allow lists deny; read at start with a restart note; the portable edition honours policies; the Mark of the Web is propagated always, without a policy
