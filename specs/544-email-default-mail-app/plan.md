# Implementation Plan: Files > Email opens the message in the default mail app

**Branch**: `544-email-default-mail-app` | **Date**: 2026-12-23 | **Spec**: [spec.md](spec.md)

## Summary

The command finds the default mail app of Windows. An app that is a Simple MAPI client gets the files through its own interface, with wide names; any other app gets
an unsent message file opened by that app itself. Every failure is reported. The subject text becomes a checked pure function.

Maintainer decisions followed: the profile error is solved together with the overrun; the default mail app is used, never classic Outlook as such; one feature, not split.

## Technical Context

**Language/Version**: C++20 (MSVC v143), WinAPI only
**Primary Dependencies**: system only (shlwapi, shell32, COM); no new vendored code
**Storage**: temporary message files in `%TEMP%\TandemCommanderMail`; no registry change
**Testing**: `saltests` (pure rules), probe in Windows Sandbox with stand-in apps, page heap
**Target Platform**: Windows 11+
**Constraints**: UTF-8 / WTF-8 names, no fixed path buffers, no code-page file calls; nothing of the maintainer's mail set-up is touched

## Constitution Check

- I Build reproducibility: no new dependency. PASS
- II Backward compatibility: a default app that is the MAPI client works as before; another client is no longer started, by the maintainer's decision. PASS
- III, IV, V: WinAPI only, no plug-in interface change. PASS
- VI UI consistency: the program's own message boxes and wait window; strings in all languages. PASS

## Project Structure

```text
src/common/salmaildraft.h      pure rules: subject, MIME text, draft names and age, command -> program, route
src/mapi.h, src/mapi.cpp       default app, clients, both routes, clean-up
src/fileswn8.cpp               CFilesWindow::EmailFiles
src/mainwnd3.cpp, consts.h     failure message, clean-up timer
src/salamdr1.cpp               clean-up at start and exit
src/lang/texts.rc2, texts.rh2  strings; translations/*/salamand.slt
src/saltests/saltests.cpp      checks
PRIVACY.md, CHANGELOG.md, help/src/hh/salamand/advwork_email.htm
specs/544-email-default-mail-app/probe/   stand-ins, sandbox probe
```
