# Security policy

This policy covers Tandem Commander: the program, its installer, the portable
edition and the plugins they contain.

## Supported versions

Versions are numbered `MAJOR.MINOR.PATCH`. A fix comes in a new version;
versions already published are not changed. For the previous MINOR version it is
a new PATCH version.

| Version | Security fixes |
|---------|----------------|
| The latest MINOR version | yes |
| The previous MINOR version | serious security defects only, for 30 days after the newer MINOR version was released |
| Any other version | no |

There is no long-term support version. The versions and their dates are listed
in [CHANGELOG.md](CHANGELOG.md) and on the
[releases page](https://github.com/tandemcommander/tandemcommander/releases).

Example: 0.6.0 was released on 2026-12-12, so 0.5 gets fixes of serious
security defects until 2027-01-11.

The project decides case by case whether a defect is serious. Typical examples
are a file or a server that can run code on your computer, write files outside
the folder you chose, or obtain your saved passwords.

The program's own check for a new version offers only the newest version. A fix
for the previous MINOR version has to be downloaded from the releases page.

## Reporting a vulnerability

**Please do not describe a vulnerability in a public issue, pull request or
discussion.** Report it privately on GitHub:

1. Open the [private report form](https://github.com/tandemcommander/tandemcommander/security/advisories/new),
   or choose **Report a vulnerability** in the repository's security tab. You
   need to be signed in to GitHub.
2. Describe the problem. Helpful are:
   - the version (**Help → About**) and whether it is the installed or the
     portable edition;
   - the steps, and a sample file or server settings if they are needed to
     reproduce it;
   - what an attacker can achieve;
   - whether the problem is already known to others, and how you would like to
     be credited.

If the form is not available, open a
[public issue](https://github.com/tandemcommander/tandemcommander/issues) that
only asks for a private way to report a vulnerability. Leave out every detail,
also which part of the program is affected.

Please do not send real passwords, keys or private files. Crash reports can
contain file paths and parts of memory, so read them before you attach them.

## What happens after a report

1. The report is visible only to you and to the people who maintain the
   project. Questions and answers stay in it.
2. The problem is reproduced. You are told whether it is accepted as a
   vulnerability and, if it is not, why.
3. A fix is prepared and released for the supported versions it affects.
4. The advisory is published together with the fix or after it.

Tandem Commander is maintained by one person, so no response or fix times are
guaranteed. Please keep the details private until a fix is
released. If you plan to publish them on a certain date, say so in the report.

If the problem is in a bundled library, report it to that library's project as
well. The bundled libraries are listed in
[doc/third_party.txt](doc/third_party.txt). There is no bug bounty.

## Published advisories

Vulnerabilities reported under this policy and confirmed are published as
[security advisories](https://github.com/tandemcommander/tandemcommander/security/advisories)
of this repository. An advisory names the affected versions, the version with
the fix, and the person who reported the problem if they wish. A CVE number may be
requested for it. The fix is also described in
[CHANGELOG.md](CHANGELOG.md) and in the notes of the release that contains it. Security fixes made before this
policy are described only there.

Questions about privacy belong to [PRIVACY.md](PRIVACY.md). Bugs that are not a
security problem belong to the public
[issue tracker](https://github.com/tandemcommander/tandemcommander/issues).
