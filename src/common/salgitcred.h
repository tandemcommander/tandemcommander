// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salgitcred.h - feature 457 (Git Client: sign-in errors, credentials, a password prompt): the pure
// rules - which lines of Git's output name the plug-in's internal programs, what kind of sign-in
// failure Git reported, what an askpass prompt asks, which credential helpers Git uses for a remote
// (Git's urlmatch and reading order), the helper value that runs the plug-in's own helper, the
// plaintext format inside the encrypted store, Git's credential key=value lines, the channel's
// framing and the store's decisions. Header-only: the gitclient plug-in, its askpass program and
// saltests compile the same code. Contracts: specs/457-git-sign-in-credentials/contracts/.
//
// Secrets pass through some of these functions as std::string; wiping them is the caller's job,
// except for the copies these functions make themselves (SalGitWipe, security round 2, S2-6).

#pragma once

#include <string>
#include <vector>
#include <cstring>
#include <cstdint>

#include "salgitparse.h"
#include "salgitprogress.h" // SalGitErrorMessage (SalGitRunMessage)
#include "salgitrules.h"

//*****************************************************************************
//
// internal lines (FR-001)
//

// overwrites a string's bytes (a secret, or a copy of one) before it is released; a volatile write
// the optimizer keeps (the plug-in's GcWipe uses SecureZeroMemory, this header stays portable)
inline void SalGitWipe(std::string& s)
{
    if (!s.empty())
    {
        volatile char* p = &s[0];
        for (size_t i = 0; i < s.size(); i++)
            p[i] = 0;
    }
    s.clear();
}

// a message of Git or ssh about the plug-in's own programs and variables, which a user must never
// read: the askpass program failing to start or answer, its variable, the stand-in name of a run
// without it. Only those shapes: a file of the repository that merely has such a name (a conflict
// list, "would be overwritten" - review 457 #5: Tandem Commander's own sources) stays
inline bool SalGitIsInternalLine(const std::string& line)
{
    std::string l = SalGitLower(line);
    if (l.find("tandemgitclient-no-ssh-prompts") != std::string::npos || l.find("tc_gitclient_askpass") != std::string::npos)
        return true;
    if (l.find("tcgitaskpass.exe") == std::string::npos)
        return false;
    static const char* shapes[] = {"cannot spawn", "cannot run", "unable to read askpass response", "ssh_askpass", "unable to start",
                                   "credential helper", "exec(", "failed to execute", "could not execute"};
    for (const char* s : shapes)
        if (l.find(s) != std::string::npos)
            return true;
    return false;
}

// 'text' without the lines SalGitIsInternalLine names; the other lines keep their ends (LF, CRLF,
// a progress line's CR)
inline std::string SalGitDropInternalLines(const std::string& text)
{
    std::string r;
    size_t p = 0;
    while (p < text.size())
    {
        size_t e = SalGitLineEnd(text, p); // (458 review round 15, 3: a CR before ": " is no line end)
        size_t next = e == std::string::npos ? text.size() : e + 1;
        if (e != std::string::npos && text[e] == '\r' && e + 1 < text.size() && text[e + 1] == '\n')
            next = e + 2;
        std::string line = text.substr(p, (e == std::string::npos ? text.size() : e) - p);
        if (!SalGitIsInternalLine(line))
            r.append(text, p, next - p);
        p = next;
    }
    return r;
}

// 458 review round 2 (V2-4): what the command log keeps of a run's output - at most 'limit' bytes,
// without the internal lines (SalGitDropInternalLines), redacted (SalGitRedact). Redacted first, then cut
// (at a whole UTF-8 character): a cut through "https://token@host" left the token's start - the '@' was
// beyond the cut, so nothing was redacted. The text is taken to the end of the line the limit falls in
// (an address and a secret line never span lines). 458 review round 13 (5): and SALGIT_EXCERPT_AHEAD bytes
// further - an echo of a configured command hides the earlier lines of the command (SalGitRedactCommandEchoes):
// a command's first line before the cut, bash's marker line after it. The plug-in keeps at most 1 MiB of
// stderr, so its whole text is redacted; the redaction is linear. 458 review round 17 (MUST 1): 'cut' - 'text' is
// itself the start of a longer stream (CGcResult::ErrCut / OutCut); that text, and the text this cut further, ends
// as if a shell's echo marker followed it (SalGitRedact's 'cut': a cut may fall inside an echo before its marker)
#define SALGIT_EXCERPT_AHEAD (1024 * 1024)
// feature 504: how far past SALGIT_EXCERPT_AHEAD the end of the line is looked for. The line end was looked for
// without a bound: a line without an end (a diff of a one-line file of 85 MB) made the log read and redact all
// of a run's output - 32 MiB of a diff, copied by every redaction pass (+262 MB of peak working set; 455 P8's
// bound is 150 MB)
#define SALGIT_EXCERPT_LINE_MAX (1024 * 1024)

// feature 504: the end of the part of 'text' an excerpt of 'limit' bytes reads (SalGitLogExcerpt,
// SalGitRunMessage) - never past limit + SALGIT_EXCERPT_AHEAD + SALGIT_EXCERPT_LINE_MAX:
// - the whole text when it ends within limit + SALGIT_EXCERPT_AHEAD + SALGIT_EXCERPT_LINE_MAX and has no line end
//   after limit + SALGIT_EXCERPT_AHEAD, or when it is no longer than limit + SALGIT_EXCERPT_AHEAD;
// - else the first line end (CR or LF) at or after limit + SALGIT_EXCERPT_AHEAD, when it is within that bound
//   (both: as before 504);
// - else - the line goes on past the bound - the end of the last line that ends before limit +
//   SALGIT_EXCERPT_AHEAD (0 when none): that line is left out whole, never cut through (a cut through
//   "https://token@host" leaves the token's start, review round 2 V2-4). Security before readability (458):
//   hiding a line of more than a MiB from the log is the accepted cost
inline size_t SalGitExcerptEnd(const std::string& text, size_t limit)
{
    if (limit >= text.size() || text.size() - limit <= SALGIT_EXCERPT_AHEAD)
        return text.size();
    size_t from = limit + SALGIT_EXCERPT_AHEAD;
    size_t stop = text.size() - from > SALGIT_EXCERPT_LINE_MAX ? from + SALGIT_EXCERPT_LINE_MAX : text.size();
    for (size_t i = from; i < stop; i++)
        if (text[i] == '\r' || text[i] == '\n')
            return i;
    if (stop == text.size())
        return text.size();
    size_t b = text.find_last_of("\r\n", from - 1);
    return b == std::string::npos ? 0 : b + 1;
}

inline std::string SalGitLogExcerpt(const std::string& text, size_t limit, bool cut = false)
{
    size_t end = SalGitExcerptEnd(text, limit); // (504: a bounded read)
    std::string r = SalGitRedact(SalGitDropInternalLines(text.substr(0, end)), cut || end < text.size());
    if (r.size() > limit)
    {
        size_t n = limit;
        while (n > 0 && ((unsigned char)r[n] & 0xC0) == 0x80)
            n--; // never inside a character
        r.resize(n);
    }
    return r;
}

// the message of a failed run (CGcResult::Message of the Git Client): Git's error output ('err'), else
// its output ('out', never for a run that carries credentials - 'secret'), without progress and internal
// lines (455 O1, 457 FR-001), redacted, then capped (SalGitErrorMessage's 64 KiB: review round 2, V2-4 -
// a cap through an address left its token's start). 458 review round 17 (MUST 1): 'errCut' / 'outCut' - the text is
// the start of a longer stream (CGcResult::ErrCut / OutCut): it ends as if a shell's echo marker followed it.
// Feature 504: each is read only as far as an excerpt of the message's 64 KiB reads (SalGitExcerptEnd) - the whole
// stdout of a failed run (up to 256 MiB) was redacted, copied by every pass; a shortened text counts as cut
inline std::string SalGitRunMessage(const std::string& errIn, const std::string& outIn, bool secret, bool errCut = false,
                                    bool outCut = false)
{
    size_t errEnd = SalGitExcerptEnd(errIn, 64 * 1024), outEnd = secret ? 0 : SalGitExcerptEnd(outIn, 64 * 1024);
    std::string err = SalGitRedact(SalGitDropInternalLines(errIn.substr(0, errEnd)), errCut || errEnd < errIn.size()),
                out = secret ? std::string()
                             : SalGitRedact(SalGitDropInternalLines(outIn.substr(0, outEnd)), outCut || outEnd < outIn.size());
    std::string clean = SalGitErrorMessage(!err.empty() ? err : out);
    if (clean.empty() && !err.empty())
        clean = SalGitErrorMessage(out);
    clean = SalGitDropInternalLines(clean);
    while (!clean.empty() && (clean.back() == '\n' || clean.back() == '\r'))
        clean.pop_back();
    return SalGitRedact(clean);
}

//*****************************************************************************
//
// URLs as Git's credential code sees them
//

struct CSalGitCredUrl
{
    std::string Scheme; // lower case
    std::string User;   // percent-decoded once, as Git's credential_from_url does (feature 458, R3-2)
    std::string Host;   // lower case, percent-decoded once, without the port
    std::string Port;   // as written ("" = none written); a written default port is kept, as Git does (458, R3-1)
    std::string Path;   // percent-decoded once, without the slashes at both ends; "" = none
    bool Ok = false;
};

// TRUE when 's' holds a C0 control character or DEL
inline bool SalGitHasControl(const std::string& s)
{
    for (char c : s)
        if ((unsigned char)c < 0x20 || (unsigned char)c == 0x7f)
            return true;
    return false;
}

inline int SalGitHexDigit(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                                        : c >= 'A' && c <= 'F'   ? c - 'A' + 10
                                                                 : -1;
}

// Git's url_decode: "%XX" with two hex digits is that byte, any other '%' stays as it is
inline std::string SalGitPercentDecode(const std::string& s)
{
    std::string r;
    r.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++)
        if (s[i] == '%' && i + 2 < s.size() && SalGitHexDigit(s[i + 1]) >= 0 && SalGitHexDigit(s[i + 2]) >= 0)
        {
            r += (char)(SalGitHexDigit(s[i + 1]) * 16 + SalGitHexDigit(s[i + 2]));
            i += 2;
        }
        else
            r += s[i];
    return r;
}

// "scheme://[user[:password]@]host[:port][/path]"; the password is dropped
// (security round 2, S2-1: a URL with a C0 control character or DEL is no URL - a line break in a
// remote's URL would put a second "host=" into a request to Git's helpers)
// Git's own reading (credential_from_url): the host ends at the first '/', '?' or '#', and the user
// part at the first '@' before it - "https://evil.example?@github.com/x" is evil.example (security
// round 3, note: the last '@' named github.com). Feature 458 (R3-1, R3-2, R3-6, R4-10): as Git, the
// user, the host and the path are percent-decoded exactly once (the path's leading slashes are
// trimmed before, its trailing ones after the decoding), a decoded control character makes it no
// URL either, and a written port stays - "https://h:443/x" is Git's "host=h:443"; the scheme's
// default port equals no port only where addresses are compared (SalGitCredHostEqual, UrlMatch).
// The host is lowercased unless 'keepHostCase' (458 review round 1, N4: Git keeps the host as the remote
// writes it - its helpers and partial credential patterns compare it byte for byte)
inline CSalGitCredUrl SalGitParseCredUrl(const std::string& url, bool keepHostCase = false)
{
    CSalGitCredUrl u;
    if (SalGitHasControl(url))
        return u;
    size_t s = url.find("://");
    if (s == std::string::npos || s == 0)
        return u;
    u.Scheme = SalGitLower(url.substr(0, s));
    size_t hs = s + 3;
    size_t slash = url.find_first_of("/?#", hs);
    std::string auth = url.substr(hs, slash == std::string::npos ? std::string::npos : slash - hs);
    if (slash != std::string::npos && url[slash] == '/')
    {
        size_t b = url.find_first_not_of('/', slash);
        if (b != std::string::npos)
            u.Path = SalGitPercentDecode(url.substr(b));
        while (!u.Path.empty() && u.Path.back() == '/')
            u.Path.pop_back();
    }
    size_t at = auth.find('@');
    if (at != std::string::npos)
    {
        std::string ui = auth.substr(0, at);
        size_t colon = ui.find(':');
        u.User = SalGitPercentDecode(colon == std::string::npos ? ui : ui.substr(0, colon));
        auth = auth.substr(at + 1);
    }
    if (!auth.empty() && auth[0] == '[') // [IPv6]:port
    {
        size_t close = auth.find(']');
        if (close == std::string::npos)
            return u;
        u.Host = SalGitPercentDecode(auth.substr(0, close + 1));
        if (close + 1 < auth.size() && auth[close + 1] == ':')
            u.Port = auth.substr(close + 2);
    }
    else
    {
        size_t colon = auth.rfind(':');
        u.Host = SalGitPercentDecode(colon == std::string::npos ? auth : auth.substr(0, colon));
        if (colon != std::string::npos)
            u.Port = auth.substr(colon + 1);
    }
    if (!keepHostCase)
        u.Host = SalGitLower(u.Host);
    if (SalGitHasControl(u.User) || SalGitHasControl(u.Host) || SalGitHasControl(u.Path))
        return CSalGitCredUrl();
    u.Ok = !u.Host.empty();
    return u;
}

// the "host" value Git's credential protocol uses: the host with ":port" when one was written
inline std::string SalGitCredHostOf(const CSalGitCredUrl& u)
{
    return u.Port.empty() ? u.Host : u.Host + ":" + u.Port;
}

// the port Git's urlmatch takes for no port (url_normalize drops it): http 80, https 443
inline const char* SalGitDefaultPort(const std::string& scheme)
{
    std::string s = SalGitLower(scheme);
    return s == "https" ? "443" : s == "http" ? "80"
                                              : "";
}

// a host (with a port) as compared: lower case, the protocol's default port dropped (458, R3-1: an
// entry stored as "h" answers Git's "h:443", and the other way round)
inline std::string SalGitCredHostKey(const std::string& protocol, const std::string& hostWithPort)
{
    std::string h = SalGitLower(hostWithPort);
    std::string d = SalGitDefaultPort(protocol);
    if (!d.empty() && h.size() > d.size() + 1 && SalGitEndsWith(h, (":" + d).c_str()))
    {
        std::string base = h.substr(0, h.size() - d.size() - 1);
        if (base.back() == ']' || base.find(':') == std::string::npos)
            return base;
    }
    return h;
}

inline bool SalGitCredHostEqual(const std::string& protocol, const std::string& a, const std::string& b)
{
    return SalGitCredHostKey(protocol, a) == SalGitCredHostKey(protocol, b);
}

// one part of a URL written so that SalGitParseCredUrl reads it back as it is: '%', the characters
// in 'special', controls, spaces and DEL percent-encoded
inline std::string SalGitUrlEncodePart(const std::string& s, const char* special)
{
    static const char* hexd = "0123456789ABCDEF";
    std::string r;
    r.reserve(s.size());
    for (char c : s)
    {
        unsigned char ch = (unsigned char)c;
        if (ch <= 0x20 || ch == 0x7f || ch == '%' || (ch != 0 && strchr(special, ch) != nullptr))
        {
            r += '%';
            r += hexd[ch >> 4];
            r += hexd[ch & 15];
        }
        else
            r += c;
    }
    return r;
}

// "scheme://[user@]host[:port][/path]" from decoded parts (458, R3-2: an address built from a parsed
// one is read back to the same parts - a decoded '%' or '@' is never decoded or split a second time)
inline std::string SalGitCredUrlOf(const std::string& scheme, const std::string& hostWithPort, const std::string& path,
                                   const std::string& user = std::string())
{
    std::string r = scheme + "://";
    if (!user.empty())
        r += SalGitUrlEncodePart(user, "@:/?#[]") + "@";
    r += SalGitUrlEncodePart(hostWithPort, "@/?#");
    if (!path.empty())
        r += "/" + SalGitUrlEncodePart(path, "?#");
    return r;
}

// one host label pattern: "*" matches one whole label
inline bool SalGitCredHostMatch(const std::string& pattern, const std::string& host)
{
    std::vector<std::string> p = SalGitSplit(SalGitLower(pattern), '.');
    std::vector<std::string> h = SalGitSplit(SalGitLower(host), '.');
    if (p.size() != h.size())
        return false;
    for (size_t i = 0; i < p.size(); i++)
        if (p[i] != "*" && p[i] != h[i])
            return false;
    return true;
}

// a URL path as Git's urlmatch compares it (458, leftover of R4-5): url_normalize keeps an escape of
// a reserved character (":/?#[]@!$&'()*+,;=") as an escape - a pattern's "a%2Fb" is not the path
// "a/b" - and any other escape is its character; a '%' character is written "%25" so that it never
// reads as an escape. 'raw': 'p' is the text as written (a pattern's path); else it is decoded (the
// path of Git's credential request - Git writes it back with the reserved characters as they are)
inline std::string SalGitUrlPathKey(const std::string& p, bool raw)
{
    static const char* hexd = "0123456789ABCDEF";
    std::string r;
    r.reserve(p.size() + 8);
    for (size_t i = 0; i < p.size(); i++)
    {
        unsigned char c = (unsigned char)p[i];
        if (raw && c == '%' && i + 2 < p.size() && SalGitHexDigit(p[i + 1]) >= 0 && SalGitHexDigit(p[i + 2]) >= 0)
        {
            c = (unsigned char)(SalGitHexDigit(p[i + 1]) * 16 + SalGitHexDigit(p[i + 2]));
            i += 2;
            if (c != 0 && strchr(":/?#[]@!$&'()*+,;=", c) != nullptr)
            {
                r += '%';
                r += hexd[c >> 4];
                r += hexd[c & 15];
                continue;
            }
        }
        if (c == '%')
            r += "%25";
        else
            r += (char)c;
    }
    return r;
}

// the path of a "scheme://..." text as written: after the authority's '/' (leading slashes trimmed);
// "" when there is none
inline std::string SalGitUrlRawPath(const std::string& url)
{
    size_t s = url.find("://");
    if (s == std::string::npos)
        return std::string();
    size_t slash = url.find_first_of("/?#", s + 3);
    if (slash == std::string::npos || url[slash] != '/')
        return std::string();
    size_t b = url.find_first_not_of('/', slash);
    return b == std::string::npos ? std::string() : url.substr(b);
}

// Git's urlmatch for credential.<pattern>.*: the same scheme, the host (with "*." labels), the
// port (the scheme's default port equals none - 458, R3-1), the user when the pattern names one,
// the pattern's path as a prefix at a '/' boundary.
// A pattern without "://" is no URL for urlmatch: Git then compares it as a partial credential
// (match_partial_url, 458 R4-5) - host (with its port), user and path each only when the pattern
// names it, and each as it is (no "*" labels, the whole path; the host in its case - review round 1,
// N4: credential_match compares it with strcmp, measured with Git 2.51.1 - so 'url' carries the host as
// Git has it: as the remote writes it, or as the Sign In dialog sends it)
inline bool SalGitCredUrlMatch(const std::string& pattern, const std::string& url)
{
    CSalGitCredUrl u = SalGitParseCredUrl(url);
    if (!u.Ok)
        return false;
    if (pattern.find("://") == std::string::npos)
    {
        CSalGitCredUrl p = SalGitParseCredUrl("partial://" + pattern, true), uc = SalGitParseCredUrl(url, true);
        if (!p.Ok || SalGitCredHostOf(p) != SalGitCredHostOf(uc))
            return false;
        return (p.User.empty() || p.User == u.User) && (p.Path.empty() || p.Path == u.Path);
    }
    CSalGitCredUrl p = SalGitParseCredUrl(pattern);
    if (!p.Ok)
        return false;
    std::string pPort = p.Port.empty() ? SalGitDefaultPort(p.Scheme) : p.Port;
    std::string uPort = u.Port.empty() ? SalGitDefaultPort(u.Scheme) : u.Port;
    if (p.Scheme != u.Scheme || pPort != uPort || !SalGitCredHostMatch(p.Host, u.Host))
        return false;
    if (!p.User.empty() && p.User != u.User)
        return false;
    // (the pattern's path as written: an escaped reserved character stays one - 458, leftover B)
    std::string pp = SalGitUrlPathKey(SalGitUrlRawPath(pattern), true);
    while (!pp.empty() && pp.back() == '/')
        pp.pop_back();
    if (pp.empty())
        return true;
    std::string up = SalGitUrlPathKey(u.Path, false);
    if (up.compare(0, pp.size(), pp) != 0)
        return false;
    return up.size() == pp.size() || up[pp.size()] == '/';
}

//*****************************************************************************
//
// sign-in failures (FR-002 .. FR-005)
//

enum CSalGitAuthKind
{
    gafNone,
    gafMissing,        // Git could not read a user name or password (nobody could be asked)
    gafRefused,        // the server refused the credentials sent
    gafSshHostKey,     // an unknown SSH host key
    gafSshHostChanged, // a changed SSH host key
    gafSshKeyRefused,  // the server refused the SSH key
    gafSshPassphrase,  // the key's passphrase could not be asked
    gafSshPassword,    // the SSH server refused the password (no key method offered or left)
};

struct CSalGitAuthFailure
{
    CSalGitAuthKind Kind = gafNone;
    std::string Url;  // the URL Git named, without user and password ("" = none named)
    std::string Host; // its host (with a port that is not the default)
};

// the text between "<marker>'" and the next "'" in a lower-case search, from the original
inline std::string SalGitQuotedAfter(const std::string& text, const std::string& lower, const char* marker)
{
    size_t m = lower.find(marker);
    if (m == std::string::npos)
        return std::string();
    size_t q = text.find('\'', m + strlen(marker));
    if (q == std::string::npos)
        return std::string();
    size_t e = text.find('\'', q + 1);
    if (e == std::string::npos)
        return std::string();
    return text.substr(q + 1, e - q - 1);
}

// the lines of Git's error output that are messages of Git, the server or ssh: a line that starts
// with white space is a list Git prints (the files of a conflict, of "would be overwritten") and
// never decides a sign-in failure (review 457 #4: a file "invalid credentials.md")
inline std::string SalGitAuthMessageLines(const std::string& err)
{
    std::string r;
    size_t p = 0;
    while (p < err.size())
    {
        size_t e = err.find('\n', p);
        size_t end = e == std::string::npos ? err.size() : e;
        if (end > p && err[p] != ' ' && err[p] != '\t')
            r.append(err, p, end - p).append(1, '\n');
        p = end + 1;
    }
    return r;
}

// 'errIn': the run's error output. The caller asks only for a run that reached a remote (fetch,
// pull, push, clone, ls-remote, ...): a local command's text never names a sign-in failure
inline CSalGitAuthFailure SalGitAuthFailure(const std::string& errIn)
{
    CSalGitAuthFailure r;
    std::string err = SalGitAuthMessageLines(errIn);
    std::string l = SalGitLower(err);
    auto has = [&l](const char* s)
    { return l.find(s) != std::string::npos; };
    std::string url;
    // ssh: "Permission denied (<methods>)." - with "publickey" among them the key was refused,
    // else the password (or keyboard-interactive) was
    std::string methods;
    {
        size_t pd = l.find("permission denied (");
        if (pd != std::string::npos)
        {
            size_t close = l.find(')', pd);
            size_t eol = l.find('\n', pd);
            if (close != std::string::npos && (eol == std::string::npos || close < eol))
                methods = l.substr(pd + 19, close - pd - 19);
        }
    }
    if (has("remote host identification has changed") || (has("host key for") && has("has changed")))
        r.Kind = gafSshHostChanged;
    else if (has("host key verification failed"))
        r.Kind = gafSshHostKey;
    else if (!methods.empty() && methods.find("publickey") != std::string::npos)
        r.Kind = gafSshKeyRefused;
    else if (!methods.empty() && (methods.find("password") != std::string::npos || methods.find("keyboard-interactive") != std::string::npos))
        r.Kind = gafSshPassword;
    else if ((has("load key") && has("passphrase")) || has("read_passphrase: can't open") || has("incorrect passphrase"))
        r.Kind = gafSshPassphrase;
    else if (has("could not read username for") || has("could not read password for"))
    {
        r.Kind = gafMissing;
        url = SalGitQuotedAfter(err, l, has("could not read username for") ? "could not read username for" : "could not read password for");
    }
    else if (has("authentication failed for"))
    {
        r.Kind = gafRefused;
        url = SalGitQuotedAfter(err, l, "authentication failed for");
    }
    // (a 403 that says the account lacks the right - GitHub's "Permission to x denied to y" - is not
    // a refused password: the password was accepted, review 457 #4; "bad / invalid credentials" is
    // no message of Git or of the common servers, a hook's text could say it)
    else if (has("http basic: access denied") || has("invalid username or password") || has("returned error: 401") ||
             (has("returned error: 403") && !(has("permission to ") && has(" denied to "))) ||
             has("support for password authentication was removed") || has("incorrect username or password") ||
             has("invalid username or token"))
        r.Kind = gafRefused;
    else if (has("terminal prompts disabled"))
        r.Kind = gafMissing;
    if (r.Kind == gafRefused || r.Kind == gafMissing)
    {
        if (url.empty())
            url = SalGitQuotedAfter(err, l, "unable to access");
        CSalGitCredUrl u = SalGitParseCredUrl(url);
        if (u.Ok)
        {
            r.Host = SalGitCredHostOf(u);
            // (458 review round 2, V2-5: the address keeps the host as Git wrote it - the helpers Git asks
            // for it are chosen by partial patterns compared as written, review round 1 N4)
            CSalGitCredUrl w = SalGitParseCredUrl(url, true);
            r.Url = SalGitCredUrlOf(w.Scheme, SalGitCredHostOf(w), w.Path);
        }
    }
    else if (r.Kind != gafNone)
    {
        // ssh names the host in some of its messages: "user@host: Permission denied (...)",
        // "Host key for host has changed", "No ... host key is known for host and ..."
        auto between = [&](const char* a, const char* b) -> std::string
        {
            size_t s = l.find(a);
            if (s == std::string::npos)
                return std::string();
            s += strlen(a);
            size_t e = l.find(b, s);
            size_t eol = l.find('\n', s);
            if (e == std::string::npos || (eol != std::string::npos && eol < e))
                return std::string();
            return err.substr(s, e - s);
        };
        std::string h;
        if (r.Kind == gafSshKeyRefused || r.Kind == gafSshPassword)
        {
            size_t p = l.find(": permission denied (");
            if (p != std::string::npos)
            {
                size_t ls = l.rfind('\n', p);
                ls = ls == std::string::npos ? 0 : ls + 1;
                h = err.substr(ls, p - ls);
                size_t at = h.rfind('@');
                if (at != std::string::npos)
                    h = h.substr(at + 1);
            }
        }
        else if (r.Kind == gafSshHostChanged)
            h = between("host key for ", " has changed");
        if (h.empty())
            h = between("host key is known for ", " and ");
        while (!h.empty() && (h.back() == ' ' || h.back() == '\r' || h.back() == '.'))
            h.pop_back();
        // (a host is one word: anything else is not taken)
        if (h.find(' ') == std::string::npos && h.find('\t') == std::string::npos && h.size() <= 255)
            r.Host = h;
    }
    return r;
}

//*****************************************************************************
//
// askpass prompts (Git: "Username for '<url>': ", "Password for '<url>': "; OpenSSH)
//

enum CSalGitPromptKind
{
    gapOther,
    gapUsername,
    gapPassword,
    gapSshPassphrase,
    gapSshPassword,
    gapSshHostKey,
};

struct CSalGitPrompt
{
    CSalGitPromptKind Kind = gapOther;
    std::string Quoted;  // username / password: the text between the quotes, as Git wrote it
    std::string Url;     // username / password: the URL without user ("scheme://host[:port][/path]")
    std::string Host;    // with a port that is not the default; SSH: the host
    std::string User;    // password: the user in the URL; SSH password: the user
    std::string KeyFile; // SSH passphrase
};

inline CSalGitPrompt SalGitParsePrompt(const std::string& prompt)
{
    CSalGitPrompt r;
    std::string l = SalGitLower(prompt);
    bool user = l.compare(0, 14, "username for '") == 0, pass = l.compare(0, 14, "password for '") == 0;
    if (user || pass)
    {
        size_t e = prompt.find('\'', 14);
        CSalGitCredUrl u = SalGitParseCredUrl(prompt.substr(14, e == std::string::npos ? std::string::npos : e - 14));
        if (u.Ok && e != std::string::npos)
        {
            r.Kind = user ? gapUsername : gapPassword;
            r.Quoted = prompt.substr(14, e - 14);
            r.Host = SalGitCredHostOf(u);
            r.User = u.User;
            r.Url = SalGitCredUrlOf(u.Scheme, r.Host, u.Path);
        }
        return r;
    }
    if (l.find("are you sure you want to continue connecting") != std::string::npos)
    {
        r.Kind = gapSshHostKey;
        std::string h = SalGitQuotedAfter(prompt, l, "authenticity of host");
        size_t sp = h.find(' ');
        r.Host = sp == std::string::npos ? h : h.substr(0, sp);
        return r;
    }
    if (l.compare(0, 25, "enter passphrase for key ") == 0)
    {
        r.Kind = gapSshPassphrase;
        r.KeyFile = SalGitQuotedAfter(prompt, l, "enter passphrase for key");
        return r;
    }
    if (l.compare(0, 21, "enter passphrase for ") == 0)
    {
        r.Kind = gapSshPassphrase;
        std::string k = prompt.substr(21);
        while (!k.empty() && (k.back() == ' ' || k.back() == ':'))
            k.pop_back();
        r.KeyFile = k;
        return r;
    }
    size_t sp = l.find("'s password:");
    if (sp != std::string::npos && sp > 0)
    {
        std::string uh = prompt.substr(0, sp);
        size_t at = uh.rfind('@');
        if (at != std::string::npos && uh.find(' ') == std::string::npos)
        {
            r.Kind = gapSshPassword;
            r.User = uh.substr(0, at);
            r.Host = uh.substr(at + 1);
        }
    }
    return r;
}

// one SSH host as ssh names it in its questions (458, R5-5): lower case, "host" for port 22 or none,
// "[host]:port" for another port (ssh's known_hosts form: "The authenticity of host
// '[git.example]:2222 (...)'"); an IPv6 address without its brackets unless a port follows
inline std::string SalGitSshHostName(std::string host, const std::string& port)
{
    host = SalGitLower(host);
    if (host.size() >= 2 && host[0] == '[' && host.back() == ']')
        host = host.substr(1, host.size() - 2);
    if (host.empty())
        return std::string();
    if (port.empty() || port == "22")
        return host;
    return "[" + host + "]:" + port;
}

// the host a question of ssh names, in SalGitSshHostName's form ("[h]:22" is "h")
inline std::string SalGitSshHostNorm(const std::string& promptHost)
{
    std::string h = SalGitLower(promptHost);
    if (!h.empty() && h[0] == '[')
    {
        size_t close = h.find(']');
        if (close != std::string::npos && close + 1 < h.size() && h[close + 1] == ':' &&
            h.find_first_not_of("0123456789", close + 2) == std::string::npos && close + 2 < h.size())
            return SalGitSshHostName(h.substr(1, close - 1), h.substr(close + 2));
    }
    return h;
}

// the SSH host of a remote address in SalGitSshHostName's form: "ssh://[user@]host[:port]/path"
// (also git+ssh, ssh+git) or Git's scp-like "[user@]host:path" / "[user@][host:port]:path";
// "" for any other address (a local path: no ':' before the first '/', or a drive "C:")
inline std::string SalGitSshHostOf(const std::string& url)
{
    if (SalGitHasControl(url))
        return std::string();
    if (url.find("://") != std::string::npos)
    {
        CSalGitCredUrl p = SalGitParseCredUrl(url);
        if (!p.Ok || (p.Scheme != "ssh" && p.Scheme != "git+ssh" && p.Scheme != "ssh+git"))
            return std::string();
        return SalGitSshHostName(p.Host, p.Port);
    }
    // scp-like (Git's host_end: a '[' at the start or after "user@" runs to its ']')
    size_t hs = 0, br = url.find("@[");
    if (br != std::string::npos && br < url.find(':'))
        hs = br + 1;
    if (hs < url.size() && url[hs] == '[')
    {
        size_t close = url.find(']', hs);
        if (close == std::string::npos || close + 1 >= url.size() || url[close + 1] != ':')
            return std::string();
        std::string in = url.substr(hs + 1, close - hs - 1);
        size_t c = in.rfind(':');
        // "[host:port]" (one ':' and digits after it), else an IPv6 address
        if (c != std::string::npos && in.find(':') == c && c + 1 < in.size() &&
            in.find_first_not_of("0123456789", c + 1) == std::string::npos)
            return SalGitSshHostName(in.substr(0, c), in.substr(c + 1));
        return SalGitSshHostName(in, std::string());
    }
    size_t colon = url.find(':');
    if (colon == std::string::npos || colon <= 1 || url.find('/') < colon)
        return std::string();
    std::string h = url.substr(0, colon);
    size_t at = h.rfind('@');
    return SalGitSshHostName(at == std::string::npos ? h : h.substr(at + 1), std::string());
}

// is the host an SSH question names one of the run's SSH hosts (SalGitSshHostOf of its remotes)?
// 'portShown': the question writes the port as ssh's host key question does ("[h]:2222"); a password
// question names the host only ("user@h's password:") and then matches that host on any port
inline bool SalGitSshHostIn(const std::vector<std::string>& hosts, const std::string& promptHost, bool portShown)
{
    std::string n = SalGitSshHostNorm(promptHost);
    if (n.empty())
        return false;
    for (const std::string& h : hosts)
    {
        if (h == n)
            return true;
        if (!portShown && h.size() > n.size() + 3 && h[0] == '[' && h.compare(1, n.size(), n) == 0 && h[n.size() + 1] == ']' &&
            h[n.size() + 2] == ':')
            return true;
    }
    return false;
}

//*****************************************************************************
//
// what a refused question does to its run (458, R5-1 / R8-3, decisions Q5)
//

// the Git Client's run classes (the plug-in's CGcClass has the same values)
enum CSalGitRunClass
{
    grcRead = 0,    // may be cancelled at any time; never reaches a remote
    grcNetwork = 1, // may be cancelled (the job is ended)
    grcWrite = 2,   // never cancelled (a write step ended half-way leaves index.lock, a half checkout)
};

// may a run reach a remote? Every run of Git itself that is not a read: a local write command reaches
// one too - an LFS smudge (git-lfs-authenticate over ssh) or a partial clone's lazy fetch in
// checkout, reset, merge, switch, stash (R5-1: 6 / 78 empty SSH passwords measured); a run of
// another program ('ownProgram', CGcRun::Exe) is not Git's
inline bool SalGitRunMayReachRemote(CSalGitRunClass cls, bool ownProgram)
{
    return cls != grcRead && !ownProgram;
}

enum CSalGitRefuseAction
{
    grfAnswerNo, // answer "no" only
    grfEndJob,   // end the run's job, then answer "no"
    grfEndSsh,   // end the asking ssh (its verified ancestors in the run's job), then answer "no"
};

// data-model.md: a refused question (cancel, abandoned, background, untrusted, no owner, a window
// closing, unload) of a network or background run ends the job; of a write run an
// https question (user name / password) is answered "no" only and an SSH or other question ends the
// asking ssh - never the write step itself; a read never reaches a remote (answer "no"). The class
// decides before 'background' (no background run is a write today: a write step is never ended)
inline CSalGitRefuseAction SalGitRefuseAction(CSalGitRunClass cls, bool background, CSalGitPromptKind kind)
{
    if (cls == grcWrite)
        return kind == gapUsername || kind == gapPassword ? grfAnswerNo : grfEndSsh;
    if (cls == grcRead)
        return grfAnswerNo;
    (void)background; // (a background run is a network one: its job is ended)
    return grfEndJob;
}

// the action for one refusal (458 G4): 'byUser' - the user's Cancel. An https question (a user name or
// password of Git's own request) refused without the user - a background, untrusted or owner-less run,
// an abandoned question - is answered "no" only: Git then ends by itself with its message naming the
// server (457's failure texts are read from it - ending the job hid it, measured) and Git never sends
// an empty password. The user's Cancel ends a network run, as in 457; an SSH question always follows
// SalGitRefuseAction (ssh would send an empty password).
// 'clientGone' (458 G2, R5-4; decisions Q5 amended by review round 1): the askpass client disconnected
// while its question was shown. A question is refused by the rule above (a user name or password of
// Git's: "no"; an SSH question of a network or background run: the job ends; of a write run: the
// asking ssh ends): OpenSSH's read_passphrase reads an askpass that died as an empty answer, sends an
// empty password and asks again (R5's lock-outs). A notice (gapOther - a FIDO key's "confirm user
// presence", SSH_ASKPASS_PROMPT=none) ends nothing: ssh ends that askpass itself once the key is
// touched and the sign-in goes on
inline CSalGitRefuseAction SalGitRefuseActionFor(CSalGitRunClass cls, bool background, CSalGitPromptKind kind, bool byUser,
                                                 bool clientGone = false)
{
    if (clientGone && kind == gapOther)
        return grfAnswerNo;
    if (clientGone)
        byUser = false; // (nobody cancelled it)
    if (!byUser && (kind == gapUsername || kind == gapPassword))
        return grfAnswerNo;
    return SalGitRefuseAction(cls, background, kind);
}

// one process above an askpass client (458, decisions Q5): the client's parent first, then each
// one's parent
struct CSalGitAncestor
{
    unsigned long Pid = 0;
    std::string Image;              // the executable's file name ("ssh.exe")
    bool Opened = false;            // opened with terminate and query rights
    bool InJob = false;             // in the run's job
    unsigned long long Created = 0; // its creation time (FILETIME; 0 = unknown)
};

// the leading entries of 'chain' a refused SSH question of a write run ends (grfEndSsh): each must be
// opened, in the run's job, not created after its child (a parent's id reused by a newer process is
// no parent), never the run's top-level Git ('topGitPid') and an "ssh.exe" - MSYS ssh starts the
// askpass from a fork of itself, so ssh can be two processes; the walk stops at the first other
// process (Git, git-lfs, a shell). 0 = no verified ssh: the question is answered "no" only
inline size_t SalGitSshAncestorsToEnd(const std::vector<CSalGitAncestor>& chain, unsigned long long clientCreated,
                                      unsigned long topGitPid)
{
    unsigned long long child = clientCreated;
    size_t n = 0;
    for (const CSalGitAncestor& a : chain)
    {
        if (!a.Opened || !a.InJob || a.Pid == 0 || a.Pid == topGitPid || a.Created == 0 || child == 0 || a.Created > child)
            break;
        if (SalGitLower(a.Image) != "ssh.exe")
            break;
        n++;
        child = a.Created;
    }
    return n;
}

// 458 review round 5 (V4-4): the askpass (tcgitaskpass.exe) of a run with a sign-in session could not reach
// the session's channel (its server gone, the accept thread ended, the pipe busy beyond the wait, a server
// that failed the F2 check, an answer that could not be read or used - review round 8: a reply that is
// neither an answer nor the Git Client's refusal, SalGitAskpassReplyRefused). It exits 1, and OpenSSH's read_passphrase
// reads that as an empty answer: a password or keyboard-interactive question SENDS an empty password and
// asks again (an account lock-out). For such a question the askpass ends the ssh that asked it - its
// verified parents by SalGitSshAncestorsToEnd (no run's Git known: 'topGitPid' 0; InJob = in a job, as
// every run with a session is) - before it exits: ssh's password, passphrase and keyboard-interactive
// questions (kbd-int's are the server's texts: gapOther). Never a notice or a confirmation - ssh tells
// them apart by SSH_ASKPASS_PROMPT ("none", "confirm": 'sshHint' - review round 8: only ssh's own, an
// inherited one is never passed to a run, SalGitEnvSshHintDropped), and a failed one sends nothing - never
// a host-key question (an empty answer refuses the key) and never Git's own user name / password (Git
// stops by itself when its askpass fails)
inline bool SalGitAskpassEndsSshUnreached(CSalGitPromptKind kind, bool sshHint)
{
    if (sshHint)
        return false;
    return kind == gapSshPassword || kind == gapSshPassphrase || kind == gapOther;
}

// 458 review round 8: the reply of the askpass channel that is the Git Client's own refusal - exactly
// "ok=0\n", the one line every refusal of gccred.cpp writes (it ended or answered what it had to: the
// askpass ends nothing more). Any other reply that is not an answer ("ok=1") - empty, without an "ok" line,
// another value, a refusal with more after it - is no usable answer: for SalGitAskpassEndsSshUnreached's
// kinds the askpass ends the asking ssh, as when the channel cannot be reached (an unusable answer would be
// read by ssh as an empty one)
inline bool SalGitAskpassReplyRefused(const std::string& reply)
{
    return reply == "ok=0\n";
}

// 458 review round 6: the wording of the sign-in question (gcsignin.cpp, GcSiShow). A sentence names the
// server only when the question names one: ssh's notices (a FIDO key's "Confirm user presence ...") and
// keyboard-interactive questions name none, and the words "The server" were put into "Sign In to %s" and
// "The server %s asks:" - the question read "Sign In to The server" / "The server The server asks:". Now
// such a question is "Sign In" / "The server asks:" and the asker's own text. A question that misses what
// its own sentence needs - the user or the host of an SSH password, the key file of a passphrase, the
// server of Git's user name / password question (never the case: Git's text is matched to a request with a
// host, SalGitPromptMatch) - shows the asker's own text under that line too. The lines that name the host
// (not a remote's server, plain http) are shown only with a host - a question without one is the run's own
// (ssh's questions without a host are taken as the run's, gccred.cpp); the refused line names the user,
// else the host, else is left out (the store keeps no entry without a host)
enum CSalGitQuestionTitle
{
    sgqtSignInTo,   // "Sign In to <host>"
    sgqtSignIn,     // "Sign In"
    sgqtPassphrase, // "SSH Key Passphrase"
    sgqtHostKey,    // "Unknown SSH Host"
};

enum CSalGitQuestionLead
{
    sgqlUserName,       // "Git needs a user name for <server> (tab <tab>)."
    sgqlPassword,       // "Git needs the password for <user> at <server> (tab <tab>)."
    sgqlPasswordNoUser, // "Git needs the password for <server> (tab <tab>)."
    sgqlSshPassword,    // "Enter the password for <user>@<host>."
    sgqlPassphrase,     // "Enter the passphrase for the key <file>."
    sgqlAsksHost,       // "The server <host> asks:" and the asker's own text
    sgqlAsks,           // "The server asks:" and the asker's own text
    sgqlTextOnly,       // the asker's own text alone (a host key question names the host itself)
};

struct CSalGitQuestionWording
{
    CSalGitQuestionTitle Title = sgqtSignIn;
    CSalGitQuestionLead Lead = sgqlAsks;
    bool NotRemote = false;   // "Warning: <host> is not a server of this repository's remotes. ..."
    bool RefusedUser = false; // "The password stored for <user> was refused by the server."
    bool RefusedHost = false; // the same line with the host (Git knows no user name yet)
    bool PlainHttp = false;   // "Warning: the connection to <host> is not encrypted (http). ..."
};

inline CSalGitQuestionWording SalGitQuestionWording(CSalGitPromptKind kind, const std::string& host, const std::string& user,
                                                    const std::string& keyFile, bool hostIsRemote, bool storedRefused,
                                                    bool plainHttp)
{
    CSalGitQuestionWording w;
    bool h = !host.empty();
    w.Title = kind == gapSshPassphrase ? sgqtPassphrase : kind == gapSshHostKey ? sgqtHostKey
                                                      : h                       ? sgqtSignInTo
                                                                                : sgqtSignIn;
    CSalGitQuestionLead asks = h ? sgqlAsksHost : sgqlAsks;
    switch (kind)
    {
    case gapUsername:
        w.Lead = h ? sgqlUserName : asks;
        break;
    case gapPassword:
        w.Lead = !h ? asks : user.empty() ? sgqlPasswordNoUser
                                          : sgqlPassword;
        break;
    case gapSshPassword:
        w.Lead = h && !user.empty() ? sgqlSshPassword : asks;
        break;
    case gapSshPassphrase:
        w.Lead = !keyFile.empty() ? sgqlPassphrase : sgqlTextOnly; // (ssh asks for a key of this computer)
        break;
    case gapSshHostKey:
        w.Lead = sgqlTextOnly;
        break;
    default:
        w.Lead = asks;
        break;
    }
    w.NotRemote = h && !hostIsRemote && kind != gapSshPassphrase;
    bool http = kind == gapUsername || kind == gapPassword;
    w.RefusedUser = http && storedRefused && !user.empty();
    w.RefusedHost = http && storedRefused && user.empty() && h;
    w.PlainHttp = http && plainHttp && h;
    return w;
}

// the length of the UTF-8 sequence at s[i] that is a C1 control (U+0080-U+009F), a bidi control
// (U+061C, U+200E/F, U+202A-U+202E, U+2066-U+2069) or a zero-width character (U+200B-U+200D,
// U+2060, U+FEFF); 0 for anything else
inline size_t SalGitDisplayControlAt(const std::string& s, size_t i)
{
    unsigned char a = (unsigned char)s[i];
    unsigned char b = i + 1 < s.size() ? (unsigned char)s[i + 1] : 0, c = i + 2 < s.size() ? (unsigned char)s[i + 2] : 0;
    if (a == 0xC2 && b >= 0x80 && b <= 0x9F)
        return 2;
    if (a == 0xD8 && b == 0x9C)
        return 2;
    if (a == 0xE2 && b == 0x80 && ((c >= 0x8B && c <= 0x8F) || (c >= 0xAA && c <= 0xAE)))
        return 3;
    if (a == 0xE2 && b == 0x81 && (c == 0xA0 || (c >= 0xA6 && c <= 0xA9)))
        return 3;
    if (a == 0xEF && b == 0xBB && c == 0xBF)
        return 3;
    return 0;
}

// a text for a dialog (a prompt, a host, a user name - security round 1, F6): C0 controls (but LF
// when 'keepLf'), DEL, C1, bidi and zero-width characters become a space or vanish; at most
// 'maxBytes' bytes, cut only at a UTF-8 character boundary
inline std::string SalGitDisplayText(const std::string& in, size_t maxBytes, bool keepLf)
{
    std::string r;
    for (size_t i = 0; i < in.size();)
    {
        unsigned char c = (unsigned char)in[i];
        size_t ctl = SalGitDisplayControlAt(in, i);
        if (ctl > 0)
        {
            i += ctl;
            continue;
        }
        if ((c < 0x20 && !(keepLf && c == '\n')) || c == 0x7f)
            r += ' ';
        else
            r += (char)c;
        i++;
    }
    if (r.size() > maxBytes)
    {
        size_t cut = maxBytes;
        while (cut > 0 && ((unsigned char)r[cut] & 0xC0) == 0x80)
            cut--;
        r.resize(cut);
        r += "...";
    }
    return r;
}

// a prompt text for a dialog (a remote's text could otherwise draw a fake dialog)
inline std::string SalGitPromptDisplayText(const std::string& prompt, size_t maxBytes = 2000)
{
    return SalGitDisplayText(prompt, maxBytes, true);
}

//*****************************************************************************
//
// credential helpers in effect (FR-007)
//

// "git config --show-scope --show-origin -z --get-regexp ...": scope NUL origin NUL key LF value NUL
struct CSalGitScopedConfig
{
    std::string Scope, Origin, Key, Value;
    bool NoValue = false; // a key written without '=' (a boolean's true - 458, R4-6)
    // 458 review round 3 (H): a credential key's value may be an inline helper that holds a password
    // ("!f() { echo password=...; }; f"), a key may hold a token in an address: wiped when the record
    // goes (every copy - a record is copied, never moved)
    ~CSalGitScopedConfig()
    {
        SalGitWipe(Value);
        SalGitWipe(Key);
    }
};

inline std::vector<CSalGitScopedConfig> SalGitParseScopedConfigZ(const std::string& out)
{
    std::vector<CSalGitScopedConfig> r;
    std::vector<std::string> f = SalGitSplit(out, '\0');
    for (size_t i = 0; i + 2 < f.size(); i += 3)
    {
        CSalGitScopedConfig e;
        e.Scope = f[i];
        e.Origin = f[i + 1];
        if (e.Origin.compare(0, 5, "file:") == 0)
            e.Origin = e.Origin.substr(5);
        else if (e.Origin == "command line:")
            e.Origin = "command line";
        const std::string& kv = f[i + 2];
        size_t nl = kv.find('\n');
        e.Key = nl == std::string::npos ? kv : kv.substr(0, nl);
        e.Value = nl == std::string::npos ? std::string() : kv.substr(nl + 1);
        e.NoValue = nl == std::string::npos;
        r.push_back(e);
    }
    for (std::string& x : f)
        SalGitWipe(x); // (458 review round 3, H: the split copies of the output)
    return r;
}

// the programs the user chose in Git's configuration for a run (458, R8-3 / R8-5): one
// "git config --show-scope -z --get-regexp" call reads core.sshCommand and core.askPass (and for a
// clone includeIf). A key's last value counts, as "git config --get" (an emptied value - an untrusted
// repository's "-c core.sshCommand=" - is no choice). A clone reads no repository: only the user's and
// the system's scopes count, and any "includeif.*" there counts as a choice of both (its condition
// cannot be judged before the clone exists)
struct CSalGitUserPrograms
{
    bool SshCommand = false;
    bool AskPass = false;
};

inline CSalGitUserPrograms SalGitUserPrograms(const std::vector<CSalGitScopedConfig>& recs, bool clone)
{
    CSalGitUserPrograms r;
    bool includeIf = false;
    for (const CSalGitScopedConfig& e : recs)
    {
        if (clone && e.Scope != "global" && e.Scope != "system")
            continue;
        std::string k = SalGitLower(e.Key);
        std::string v = e.NoValue ? std::string() : SalGitTrimEol(e.Value);
        if (k == "core.sshcommand")
            r.SshCommand = !v.empty();
        else if (k == "core.askpass")
            r.AskPass = !v.empty();
        else if (clone && k.compare(0, 10, "includeif.") == 0)
            includeIf = true;
    }
    if (includeIf)
        r.SshCommand = r.AskPass = true;
    return r;
}

// the host ssh connects to for a name, from "ssh -G <name>" ("hostname h", "port n" lines; 458, R5-5:
// an ssh_config alias), in SalGitSshHostName's form; "" when it names none
inline std::string SalGitSshConfigHost(const std::string& out)
{
    std::string host, port;
    for (const std::string& l : SalGitLines(out))
    {
        size_t sp = l.find(' ');
        if (sp == std::string::npos)
            continue;
        std::string k = SalGitLower(l.substr(0, sp)), v = SalGitTrimEol(l.substr(sp + 1));
        if (SalGitHasControl(v) || v.find(' ') != std::string::npos)
            continue;
        if (k == "hostname")
            host = v;
        else if (k == "port")
            port = v;
    }
    if (!port.empty() && port.find_first_not_of("0123456789") != std::string::npos)
        port.clear();
    return SalGitSshHostName(host, port);
}

// may a remote's SSH host be given to "ssh -G" (a name, never an option or a second argument)?
inline bool SalGitSshAliasOk(const std::string& host)
{
    if (host.empty() || host.size() > 255 || host[0] == '-')
        return false;
    for (char c : host)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_'))
            return false;
    return true;
}

enum CSalGitHelperKind
{
    gchOther,
    gchManager,
    gchWincred,
    gchStore,
    gchCache,
    gchTandem, // the Git Client's own helper
};

struct CSalGitCredHelper
{
    std::string Value;
    CSalGitHelperKind Kind = gchOther;
    std::string Scope;  // system, global, local, worktree, command
    std::string Origin; // the file, or "command line"
    std::string Url;    // the pattern of credential.<url>.helper ("" = credential.helper)
    std::string File;   // store: the file ("" = ~/.git-credentials)
    bool CanAsk() const { return Kind == gchManager; }
    bool IsLocal() const { return Kind == gchWincred || Kind == gchStore || Kind == gchCache || Kind == gchTandem; }
    // 458 review round 3 (H): an inline helper's text may hold a password (CSalGitScopedConfig)
    ~CSalGitCredHelper() { SalGitWipe(Value); }
};

// the first word of a helper value, unquoted ('...' or "...")
inline std::string SalGitHelperFirstWord(const std::string& v, size_t* end)
{
    size_t i = 0;
    while (i < v.size() && (v[i] == ' ' || v[i] == '\t'))
        i++;
    std::string w;
    if (i < v.size() && (v[i] == '\'' || v[i] == '"'))
    {
        char q = v[i++];
        while (i < v.size() && v[i] != q)
            w += v[i++];
        if (i < v.size())
            i++;
    }
    else
        while (i < v.size() && v[i] != ' ' && v[i] != '\t')
            w += v[i++];
    if (end != nullptr)
        *end = i;
    return w;
}

// 'ownValue': SalGitCredHelperValue of the plug-in's helper program ("" = not known); only that exact
// value is the Git Client's own helper - a value that merely names the program is another program
// (security round 2, S2-5: "!curl ... # tcgitaskpass" is not ours)
inline CSalGitHelperKind SalGitCredHelperKind(const std::string& value, std::string* storeFile = nullptr,
                                              const std::string& ownValue = std::string())
{
    if (!ownValue.empty() && value == ownValue)
        return gchTandem;
    const std::string& v = value; // (458 review round 3, H: no copy - an inline helper may hold a password)
    if (!v.empty() && v[0] == '!')
        return gchOther;
    size_t end = 0;
    std::string w = SalGitLower(SalGitHelperFirstWord(v, &end));
    for (char& c : w)
        if (c == '\\')
            c = '/';
    std::string leaf = w.substr(w.rfind('/') == std::string::npos ? 0 : w.rfind('/') + 1);
    if (SalGitEndsWith(leaf, ".exe"))
        leaf.resize(leaf.size() - 4);
    if (leaf.compare(0, 15, "git-credential-") == 0)
        leaf = leaf.substr(15);
    if (leaf == "manager" || leaf == "manager-core")
        return gchManager;
    if (leaf == "wincred")
        return gchWincred;
    if (leaf == "cache")
        return gchCache;
    if (leaf == "store")
    {
        if (storeFile != nullptr)
        {
            storeFile->clear();
            std::string rest = v.substr(end);
            size_t f = rest.find("--file");
            if (f != std::string::npos)
            {
                size_t p = f + 6;
                if (p < rest.size() && rest[p] == '=')
                    p++;
                size_t e2 = 0;
                *storeFile = SalGitHelperFirstWord(rest.substr(p), &e2);
            }
        }
        return gchStore;
    }
    return gchOther;
}

// the helpers Git asks for 'url', in its order: credential.helper and every matching
// credential.<pattern>.helper as read; an empty value forgets what came before
inline std::vector<CSalGitCredHelper> SalGitCredHelpersFor(const std::vector<CSalGitScopedConfig>& records, const std::string& url,
                                                           const std::string& ownValue = std::string())
{
    std::vector<CSalGitCredHelper> r;
    for (const CSalGitScopedConfig& e : records)
    {
        std::string k = SalGitLower(e.Key);
        std::string pattern;
        if (k == "credential.helper")
            ;
        else if (k.compare(0, 11, "credential.") == 0 && SalGitEndsWith(k, ".helper") && k.size() > 18)
        {
            pattern = e.Key.substr(11, e.Key.size() - 18);
            if (!SalGitCredUrlMatch(pattern, url))
                continue;
        }
        else
            continue;
        if (e.Value.empty())
        {
            r.clear();
            continue;
        }
        CSalGitCredHelper h;
        h.Value = e.Value;
        h.Kind = SalGitCredHelperKind(e.Value, &h.File, ownValue);
        h.Scope = e.Scope;
        h.Origin = e.Origin;
        h.Url = pattern;
        r.push_back(h);
    }
    return r;
}

// Git's git_config_bool: 1 true ("true", "yes", "on", a non-zero number, a key without '='), 0 false
// ("false", "no", "off", "", 0), -1 a value Git refuses
inline int SalGitConfigBool(const std::string& value, bool noValue)
{
    if (noValue)
        return 1;
    std::string v = SalGitLower(value);
    if (v == "true" || v == "yes" || v == "on")
        return 1;
    if (v == "false" || v == "no" || v == "off" || v.empty())
        return 0;
    if (v.size() > 1 && (v.back() == 'k' || v.back() == 'm' || v.back() == 'g') && v[v.size() - 2] >= '0' && v[v.size() - 2] <= '9')
        v.pop_back(); // (Git takes a unit too: "1k")
    size_t i = v[0] == '-' || v[0] == '+' ? 1 : 0;
    if (i >= v.size() || v.find_first_not_of("0123456789", i) != std::string::npos)
        return -1;
    return v.find_first_not_of('0', i) == std::string::npos ? 0 : 1;
}

// does Git send the path of 'url' to its credential helpers? (458, R4-6) Git's own rule
// (credential_apply_config): every credential.useHttpPath and every credential.<pattern>.useHttpPath
// whose pattern matches the request (a pattern without a scheme by its host - match_partial_url)
// applies in the order Git reads them, the last one wins - not the most specific one
// ("git config --get-urlmatch"); 'records' as SalGitParseScopedConfigZ gives them
inline bool SalGitCredUseHttpPath(const std::vector<CSalGitScopedConfig>& records, const std::string& url)
{
    bool r = false;
    for (const CSalGitScopedConfig& e : records)
    {
        std::string k = SalGitLower(e.Key);
        if (k != "credential.usehttppath")
        {
            if (k.compare(0, 11, "credential.") != 0 || !SalGitEndsWith(k, ".usehttppath") || k.size() <= 23)
                continue;
            if (!SalGitCredUrlMatch(e.Key.substr(11, e.Key.size() - 23), url))
                continue;
        }
        int b = SalGitConfigBool(e.Value, e.NoValue);
        if (b >= 0)
            r = b == 1;
    }
    return r;
}

// the credential.helper value that runs the plug-in's helper program: Git runs a value starting
// with '!' through its shell with " get" / " store" / " erase" appended (measured, research R2);
// the path in single quotes, a quote written '\''; forward slashes
inline std::string SalGitCredHelperValue(const std::string& exePathU8)
{
    std::string p;
    for (char c : exePathU8)
    {
        if (c == '\\')
            p += '/';
        else if (c == '\'')
            p += "'\\''";
        else
            p += c;
    }
    return "!'" + p + "' credential";
}

//*****************************************************************************
//
// Git's credential key=value lines
//

struct CSalGitCredFields
{
    std::string Protocol, Host, Path, User, Password;
    bool HasPassword = false;
};

// FALSE when a value cannot travel in Git's protocol or could be read two ways: any C0 control
// character (CR, LF, NUL, TAB ...) or DEL (security round 1, F3: CVE-2020-5260 / 2020-11008 /
// 2024-52006 - a CR or LF in a URL split one request into two hosts)
inline bool SalGitCredValueOk(const std::string& v)
{
    for (char c : v)
        if ((unsigned char)c < 0x20 || (unsigned char)c == 0x7f)
            return false;
    return true;
}

// Git's request lines (strict, F3): lines end at LF only; up to an empty line or the end; a line
// without '=', a key or a used value with a control character, a second protocol / host / path /
// username / password, a "url=" line, an empty host or a protocol other than http / https refuse
// the whole request (FALSE); unknown keys (capability[], wwwauth[], state[] ...) are skipped
// whatever their value holds (security round 2: a server's wwwauth[] header may hold a tab). The
// copies of a line are wiped (S2-6: a line may be the password's)
inline bool SalGitCredParseFields(const std::string& text, CSalGitCredFields* f)
{
    *f = CSalGitCredFields();
    bool seen[5] = {false, false, false, false, false};
    size_t p = 0;
    std::string k, v;
    bool ok = true;
    while (p < text.size() && ok)
    {
        size_t e = text.find('\n', p);
        size_t end = e == std::string::npos ? text.size() : e;
        size_t start = p;
        p = e == std::string::npos ? text.size() : e + 1;
        if (end == start)
            break;
        size_t eq = text.find('=', start);
        if (eq == std::string::npos || eq >= end || eq == start)
        {
            ok = false;
            break;
        }
        k.assign(text, start, eq - start);
        SalGitWipe(v);
        v.assign(text, eq + 1, end - eq - 1);
        if (!SalGitCredValueOk(k))
        {
            ok = false;
            break;
        }
        static const char* keys[5] = {"protocol", "host", "path", "username", "password"};
        int idx = -1;
        for (int i = 0; i < 5; i++)
            if (k == keys[i])
                idx = i;
        if (k == "url")
        {
            ok = false; // (Git expands it into the fields; a helper never needs it)
            break;
        }
        if (idx < 0)
            continue;
        if (seen[idx] || !SalGitCredValueOk(v))
        {
            ok = false;
            break;
        }
        seen[idx] = true;
        switch (idx)
        {
        case 0:
            f->Protocol = SalGitLower(v);
            break;
        case 1:
            f->Host = SalGitLower(v);
            break;
        case 2:
            f->Path = v;
            break;
        case 3:
            f->User = v;
            break;
        case 4:
            f->Password = v, f->HasPassword = true;
            break;
        }
    }
    SalGitWipe(v);
    if (!ok || f->Host.empty() || (f->Protocol != "https" && f->Protocol != "http"))
    {
        SalGitWipe(f->Password);
        f->HasPassword = false;
        return false;
    }
    return true;
}

// every field of a request the plug-in sends (approve / reject / fill) can travel (F3)
inline bool SalGitCredFieldsOk(const CSalGitCredFields& f, bool withPassword)
{
    if (f.Host.empty() || (f.Protocol != "https" && f.Protocol != "http"))
        return false;
    for (const std::string* s : {&f.Protocol, &f.Host, &f.Path, &f.User})
        if (!SalGitCredValueOk(*s))
            return false;
    return !withPassword || (!f.Password.empty() && SalGitCredValueOk(f.Password));
}

// (the caller checks SalGitCredFieldsOk first); built in one buffer reserved for the whole text:
// no copy of the password is left in released memory (S2-6)
inline std::string SalGitCredBuildFields(const CSalGitCredFields& f, bool withPassword)
{
    std::string r;
    r.reserve(64 + f.Protocol.size() + f.Host.size() + f.Path.size() + f.User.size() + f.Password.size());
    r.append("protocol=").append(f.Protocol).append("\nhost=").append(f.Host).append("\n");
    if (!f.Path.empty())
        r.append("path=").append(f.Path).append("\n");
    if (!f.User.empty())
        r.append("username=").append(f.User).append("\n");
    if (withPassword)
        r.append("password=").append(f.Password).append("\n");
    r.append("\n");
    return r;
}

//*****************************************************************************
//
// the channel: framing, the token
//

#define SALGIT_CHANNEL_MAX 65536

inline std::string SalGitFrame(const std::string& payload)
{
    uint32_t n = (uint32_t)payload.size();
    std::string r;
    r.reserve(4 + payload.size()); // (one buffer: the payload may hold a secret, S2-6)
    r.append(1, (char)(n & 0xff)).append(1, (char)((n >> 8) & 0xff)).append(1, (char)((n >> 16) & 0xff)).append(1, (char)((n >> 24) & 0xff));
    r.append(payload);
    return r;
}

// the length of a frame from its 4 bytes; FALSE above SALGIT_CHANNEL_MAX
inline bool SalGitFrameLength(const unsigned char* b, uint32_t* n)
{
    *n = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
    return *n <= SALGIT_CHANNEL_MAX;
}

// one "key=value" line of a channel message (the first one of that key); "" when absent
inline std::string SalGitMsgValue(const std::string& msg, const char* key, bool* found = nullptr)
{
    std::string k = std::string(key) + "=";
    size_t p = 0;
    while (p <= msg.size())
    {
        size_t e = msg.find('\n', p);
        if (msg.compare(p, k.size(), k) == 0)
        {
            if (found != nullptr)
                *found = true;
            return msg.substr(p + k.size(), (e == std::string::npos ? msg.size() : e) - p - k.size());
        }
        if (e == std::string::npos)
            break;
        p = e + 1;
    }
    if (found != nullptr)
        *found = false;
    return std::string();
}

// the part of a message after its first line ("token=..."), for the helper operations
inline std::string SalGitMsgBody(const std::string& msg, size_t skipLines)
{
    size_t p = 0;
    for (size_t i = 0; i < skipLines; i++)
    {
        size_t e = msg.find('\n', p);
        if (e == std::string::npos)
            return std::string();
        p = e + 1;
    }
    return msg.substr(p);
}

// constant-time comparison of two tokens
inline bool SalGitTokenEqual(const std::string& a, const std::string& b)
{
    if (a.size() != b.size() || a.empty())
        return false;
    unsigned char d = 0;
    for (size_t i = 0; i < a.size(); i++)
        d |= (unsigned char)((unsigned char)a[i] ^ (unsigned char)b[i]); // (a char above 0x7f is negative: /RTCc)
    return d == 0;
}

inline std::string SalGitHex(const unsigned char* b, size_t n)
{
    static const char* x = "0123456789abcdef";
    std::string r;
    for (size_t i = 0; i < n; i++)
        r += x[b[i] >> 4], r += x[b[i] & 15];
    return r;
}

// the process id in a pipe name of exactly the form "\\.\pipe\TandemGitClient-<pid>-<32 hex>" with
// an optional instance scope suffix "_P<16 hex>"; 0 for any other name (security round 1, F2: a
// planted "\\host\pipe\x" would send the user's network sign-in to another machine)
inline unsigned long SalGitPipeProcessId(const std::string& pipe)
{
    static const char prefix[] = "\\\\.\\pipe\\TandemGitClient-";
    size_t n = sizeof(prefix) - 1;
    if (pipe.compare(0, n, prefix) != 0)
        return 0;
    size_t p = n;
    unsigned long long pid = 0;
    size_t digits = 0;
    while (p < pipe.size() && pipe[p] >= '0' && pipe[p] <= '9' && digits < 10)
        pid = pid * 10 + (unsigned)(pipe[p++] - '0'), digits++;
    if (digits == 0 || pid == 0 || pid > 0xffffffffULL || p >= pipe.size() || pipe[p] != '-')
        return 0;
    p++;
    auto hex = [&](size_t count) -> bool
    {
        for (size_t i = 0; i < count; i++, p++)
            if (p >= pipe.size() || !((pipe[p] >= '0' && pipe[p] <= '9') || (pipe[p] >= 'a' && pipe[p] <= 'f') ||
                                      (pipe[p] >= 'A' && pipe[p] <= 'F')))
                return false;
        return true;
    };
    if (!hex(32))
        return 0;
    if (p < pipe.size())
    {
        if (pipe.compare(p, 2, "_P") != 0)
            return 0;
        p += 2;
        if (!hex(16) || p != pipe.size())
            return 0;
    }
    return (unsigned long)pid;
}

// "TC_GITCLIENT_ASKPASS=<pipe>|<token>": FALSE when malformed (the pipe must be a local pipe of
// the plug-in, the token 64 hex digits)
inline bool SalGitParseAskpassEnv(const std::string& v, std::string* pipe, std::string* token)
{
    size_t bar = v.rfind('|');
    if (bar == std::string::npos)
        return false;
    *pipe = v.substr(0, bar);
    *token = v.substr(bar + 1);
    if (SalGitPipeProcessId(*pipe) == 0)
        return false;
    if (token->size() != 64)
        return false;
    for (char c : *token)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return false;
    return true;
}

//*****************************************************************************
//
// the store: its plaintext (inside the DPAPI blob) and its decisions
//

struct CSalGitCredRecord
{
    std::string Protocol, Host, Path, User, Secret;
    unsigned long long Created = 0, LastUsed = 0; // FILETIME as 64 bits
    bool Refused = false;
    // lines of keys a later version wrote ("key=escaped value"), written back as they were: an
    // older copy that rewrites the file keeps them (review 457 #9); may hold secrets (wiped)
    std::vector<std::string> Extra;
};

inline std::string SalGitCredEscape(const std::string& s)
{
    std::string r;
    size_t n = s.size();
    for (char c : s)
        if (c == '%' || c == '\r' || c == '\n' || c == '\0')
            n += 2;
    r.reserve(n); // (one buffer of the exact size: a secret is never copied by a growing string, S2-6, R3 note)
    for (char c : s)
    {
        if (c == '%')
            r += "%25";
        else if (c == '\r')
            r += "%0D";
        else if (c == '\n')
            r += "%0A";
        else if (c == '\0')
            r += "%00";
        else
            r += c;
    }
    return r;
}

inline bool SalGitCredUnescape(const std::string& s, std::string* out)
{
    SalGitWipe(*out);
    out->reserve(s.size());
    for (size_t i = 0; i < s.size(); i++)
    {
        if (s[i] != '%')
        {
            *out += s[i];
            continue;
        }
        if (i + 2 >= s.size())
            return false;
        char h1 = s[i + 1], h2 = s[i + 2];
        if (h1 == '2' && h2 == '5')
            *out += '%';
        else if (h1 == '0' && h2 == 'D')
            *out += '\r';
        else if (h1 == '0' && h2 == 'A')
            *out += '\n';
        else if (h1 == '0' && h2 == '0')
            *out += '\0';
        else
            return false;
        i += 2;
    }
    return true;
}

// a record the store accepts: protocol and host, a secret, nothing Git's protocol cannot carry
inline bool SalGitCredRecordOk(const CSalGitCredRecord& r)
{
    if (r.Protocol.empty() || r.Host.empty() || r.Secret.empty())
        return false;
    for (const std::string* s : {&r.Protocol, &r.Host, &r.Path, &r.User, &r.Secret})
        if (!SalGitCredValueOk(*s))
            return false;
    return true;
}

// one buffer reserved for the whole text, the escaped secrets wiped after use (S2-6)
inline std::string SalGitCredSerialize(const std::vector<CSalGitCredRecord>& recs)
{
    size_t need = 16;
    for (const CSalGitCredRecord& e : recs)
    {
        need += 128 + 3 * (e.Protocol.size() + e.Host.size() + e.Path.size() + e.User.size() + e.Secret.size());
        for (const std::string& x : e.Extra)
            need += x.size() + 1;
    }
    std::string r, t;
    r.reserve(need);
    r.append("version=1\n");
    auto field = [&](const char* key, const std::string& v)
    {
        SalGitWipe(t);
        t = SalGitCredEscape(v);
        r.append(key).append("=").append(t).append("\n");
    };
    for (const CSalGitCredRecord& e : recs)
    {
        r.append("\n");
        field("protocol", e.Protocol);
        field("host", e.Host);
        if (!e.Path.empty())
            field("path", e.Path);
        field("username", e.User);
        field("secret", e.Secret);
        r.append("created=").append(std::to_string(e.Created)).append("\nlastused=").append(std::to_string(e.LastUsed));
        r.append("\nrefused=").append(e.Refused ? "1" : "0").append("\n");
        for (const std::string& x : e.Extra)
            r.append(x).append("\n");
    }
    SalGitWipe(t);
    return r;
}

// FALSE for anything that is not this format (the caller keeps the file and reports it)
// the strings of a record that may hold a secret, wiped
inline void SalGitCredWipeRecord(CSalGitCredRecord& r)
{
    SalGitWipe(r.Secret);
    for (std::string& x : r.Extra)
        SalGitWipe(x);
    r.Extra.clear();
}

// appends an element; when the vector must grow, the elements are copied into the new storage and
// the old ones wiped before it is freed - a short secret lives inside the string object, and a move
// would leave its bytes in the freed block (security round 3, R3-4)
template <class T, class Wipe>
inline void SalGitPushWiped(std::vector<T>& v, const T& x, Wipe wipe)
{
    if (v.size() == v.capacity())
    {
        std::vector<T> n;
        n.reserve(v.capacity() * 2 + 8);
        for (const T& e : v)
            n.push_back(e);
        for (T& e : v)
            wipe(e);
        v.swap(n);
    }
    v.push_back(x);
}

inline void SalGitCredPush(std::vector<CSalGitCredRecord>& v, const CSalGitCredRecord& r)
{
    SalGitPushWiped(v, r, [](CSalGitCredRecord& e)
                    { SalGitCredWipeRecord(e); });
}

// erases recs[i] so that no copy of a secret is left in the vector's storage (458, R6-3): erase()
// moves the later elements down and leaves the last slot's bytes behind; here each slot is wiped
// before it is overwritten by a copy, and the vacated last one before it is destroyed
inline void SalGitCredEraseWiped(std::vector<CSalGitCredRecord>& recs, size_t i)
{
    if (i >= recs.size())
        return;
    for (size_t j = i; j + 1 < recs.size(); j++)
    {
        SalGitCredWipeRecord(recs[j]);
        recs[j] = recs[j + 1];
    }
    SalGitCredWipeRecord(recs.back());
    recs.pop_back();
}

// the largest store file read or written (458, R2-7: a write the read would refuse is refused)
#define SALGIT_CRED_STORE_MAX (16ULL * 1024 * 1024)

inline bool SalGitCredStoreSizeOk(unsigned long long bytes)
{
    return bytes <= SALGIT_CRED_STORE_MAX;
}

// the portable edition's store is per Windows account and computer (458, R2-2, decisions Q3): DPAPI
// keys are per computer, so an account of a domain (the same SID on two computers) would otherwise
// share one file that only one computer can read. The name: "credentials-<SID>-<16 hex>.dat", the
// hex the first 8 bytes of SHA-256 of SalGitPortableStoreHashInput (the caller hashes); no
// MachineGuid (no digest) -> the SID-only name of 457; an unusable SID -> "" (no store)
inline std::string SalGitPortableStoreHashInput(const std::string& machineGuid, const std::string& sid)
{
    if (machineGuid.empty() || sid.empty())
        return std::string();
    return machineGuid + sid;
}

inline std::string SalGitPortableStoreName(const std::string& sid, const unsigned char* digest, size_t digestLen)
{
    if (sid.size() < 3 || sid.compare(0, 2, "S-") != 0 || sid.find_first_not_of("S-0123456789", 2) != std::string::npos ||
        sid.find('S', 1) != std::string::npos)
        return std::string();
    if (digest == nullptr || digestLen < 8)
        return "credentials-" + sid + ".dat";
    return "credentials-" + sid + "-" + SalGitHex(digest, 8) + ".dat";
}

// FALSE for anything that is not this format (the caller keeps the file and reports it). Read in
// place, line by line: the only copies are wiped (S2-6 - the text is the whole decrypted store)
inline bool SalGitCredParse(const std::string& text, std::vector<CSalGitCredRecord>* recs)
{
    recs->clear();
    if (text.compare(0, 10, "version=1\n") != 0 && text != "version=1")
        return false;
    CSalGitCredRecord cur;
    bool open = false;
    std::string k, v, raw;
    auto close = [&]() -> bool
    {
        if (!open)
            return true;
        if (!SalGitCredRecordOk(cur))
            return false;
        SalGitCredPush(*recs, cur);
        SalGitCredWipeRecord(cur);
        cur = CSalGitCredRecord();
        open = false;
        return true;
    };
    bool ok = true;
    size_t p = text.find('\n');
    p = p == std::string::npos ? text.size() : p + 1;
    while (p < text.size() && ok)
    {
        size_t e = text.find('\n', p);
        size_t end = e == std::string::npos ? text.size() : e;
        size_t start = p;
        p = end + 1;
        if (end == start)
        {
            ok = close();
            continue;
        }
        size_t eq = text.find('=', start);
        if (eq == std::string::npos || eq >= end)
        {
            ok = false;
            break;
        }
        k.assign(text, start, eq - start);
        SalGitWipe(raw);
        raw.assign(text, eq + 1, end - eq - 1);
        if (!SalGitCredUnescape(raw, &v))
        {
            ok = false;
            break;
        }
        open = true;
        if (k == "protocol")
            cur.Protocol = v;
        else if (k == "host")
            cur.Host = v;
        else if (k == "path")
            cur.Path = v;
        else if (k == "username")
            cur.User = v;
        else if (k == "secret")
            cur.Secret = v;
        else if (k == "created" || k == "lastused")
        {
            if (v.empty() || v.find_first_not_of("0123456789") != std::string::npos || v.size() > 20)
                ok = false;
            else
                (k == "created" ? cur.Created : cur.LastUsed) = strtoull(v.c_str(), nullptr, 10);
        }
        else if (k == "refused")
        {
            if (v != "0" && v != "1")
                ok = false;
            else
                cur.Refused = v == "1";
        }
        else if (!k.empty() && SalGitCredValueOk(k))
            cur.Extra.push_back(text.substr(start, end - start)); // (a key of a later version: kept as it was)
        else
            ok = false;
    }
    SalGitWipe(v);
    SalGitWipe(raw);
    if (ok)
        ok = close();
    SalGitCredWipeRecord(cur);
    if (!ok)
    {
        for (CSalGitCredRecord& r : *recs)
            SalGitCredWipeRecord(r);
        recs->clear();
    }
    return ok;
}

// the entry for a request: the same protocol, host (case-insensitive, the default port equal to none
// - 458, R3-1), path and user; an entry without a user also answers a request without one; -1 = none
inline int SalGitCredFind(const std::vector<CSalGitCredRecord>& recs, const std::string& protocol, const std::string& host,
                          const std::string& path, const std::string& user)
{
    for (size_t i = 0; i < recs.size(); i++)
    {
        const CSalGitCredRecord& e = recs[i];
        if (SalGitLower(e.Protocol) == SalGitLower(protocol) && SalGitCredHostEqual(protocol, e.Host, host) && e.Path == path &&
            e.User == user)
            return (int)i;
    }
    return -1;
}

// a record that names an entry and holds nothing else - no secret, no Extra line (which may hold
// one): a key for finding the entry again under the store's lock (458, R6-4)
inline CSalGitCredRecord SalGitCredKeyOf(const CSalGitCredRecord& e)
{
    CSalGitCredRecord k;
    k.Protocol = e.Protocol;
    k.Host = e.Host;
    k.Path = e.Path;
    k.User = e.User;
    return k;
}

// one entry of the Options Passwords page (458, R2-6): its key when the page read it ('Original'),
// its key as edited, and a secret typed for it ('NewSecret'). The page's own entry type has these
// members by the same names (SalGitCredApplyEdits is a template)
struct CSalGitCredEdit
{
    bool Original = false, Deleted = false, NewSecret = false;
    std::string OProtocol, OHost, OPath, OUser;
    std::string Protocol, Host, Path, User;
    std::string Secret;
};

// applies the page's edits onto the store as it is now (another copy may have changed it since the
// page read it; 458, R2-6). An edited entry is changed in place: its Created, LastUsed and Extra
// lines stay, and its refused mark is cleared only by a new secret. A deleted entry goes; a new one
// is added (or gives its secret to the entry of its key). One entry per key: another entry at an
// edited entry's new key is replaced by it. Every erase wipes (SalGitCredEraseWiped, R6-3); an
// entry no longer in the store keeps nothing unless a new secret was typed for it. 'now' = Created
// of an added entry. Returns TRUE when the store changed
template <class E>
inline bool SalGitCredApplyEdits(std::vector<CSalGitCredRecord>& recs, const std::vector<E>& edits, unsigned long long now)
{
    bool changed = false;
    auto sameKey = [](const E& e)
    {
        return SalGitLower(e.Protocol) == SalGitLower(e.OProtocol) && SalGitCredHostEqual(e.Protocol, e.Host, e.OHost) &&
               e.Path == e.OPath && e.User == e.OUser;
    };
    // deleted entries
    for (const E& e : edits)
        if (e.Original && e.Deleted)
        {
            int i = SalGitCredFind(recs, e.OProtocol, e.OHost, e.OPath, e.OUser);
            if (i >= 0)
            {
                SalGitCredEraseWiped(recs, (size_t)i);
                changed = true;
            }
        }
    // edited entries: a new secret in place; a new key - the record is taken out (a swap of two keys
    // must not let one replace the other) and put back under its new key below
    std::vector<CSalGitCredRecord> taken;
    std::vector<const E*> added;
    for (const E& e : edits)
    {
        if (e.Deleted)
            continue;
        if (!e.Original)
        {
            added.push_back(&e);
            continue;
        }
        bool moved = !sameKey(e);
        if (!moved && !e.NewSecret)
            continue;
        int i = SalGitCredFind(recs, e.OProtocol, e.OHost, e.OPath, e.OUser);
        if (i < 0)
        {
            if (e.NewSecret)
                added.push_back(&e); // (gone meanwhile: the typed secret is not lost)
            continue;
        }
        CSalGitCredRecord& r = recs[(size_t)i];
        if (e.NewSecret)
        {
            SalGitWipe(r.Secret);
            r.Secret = e.Secret;
            r.Refused = false;
        }
        changed = true;
        if (!moved)
            continue;
        r.Protocol = e.Protocol;
        r.Host = e.Host;
        r.Path = e.Path;
        r.User = e.User;
        SalGitPushWiped(taken, r, [](CSalGitCredRecord& x)
                        { SalGitCredWipeRecord(x); });
        SalGitCredEraseWiped(recs, (size_t)i);
    }
    for (CSalGitCredRecord& r : taken)
    {
        int j = SalGitCredFind(recs, r.Protocol, r.Host, r.Path, r.User);
        if (j >= 0)
            SalGitCredEraseWiped(recs, (size_t)j);
        SalGitCredPush(recs, r);
        SalGitCredWipeRecord(r);
    }
    taken.clear();
    // new entries
    for (const E* e : added)
    {
        if (e->Secret.empty())
            continue;
        int i = SalGitCredFind(recs, e->Protocol, e->Host, e->Path, e->User);
        if (i < 0)
        {
            CSalGitCredRecord n;
            n.Protocol = e->Protocol;
            n.Host = e->Host;
            n.Path = e->Path;
            n.User = e->User;
            n.Created = now;
            SalGitCredPush(recs, n);
            i = (int)recs.size() - 1;
        }
        SalGitWipe(recs[(size_t)i].Secret);
        recs[(size_t)i].Secret = e->Secret;
        recs[(size_t)i].Refused = false;
        changed = true;
    }
    return changed;
}

enum CSalGitCredOp
{
    gcoGet,
    gcoStore,
    gcoErase,
};

enum CSalGitCredAction
{
    gcaNone,        // nothing (no answer to a get)
    gcaAnswer,      // get: answer the entry
    gcaAdd,         // store: a new entry
    gcaReplace,     // store: the entry gets the new secret, the refused mark is cleared
    gcaTouch,       // store of the same secret: only the last use
    gcaMarkRefused, // erase: keep the entry, mark it refused (never deleted by a refusal)
};

// research R8 / clarifications Q1, Q2, Q5: what the Git Client's store does with one request.
// storeMode: the user chose the Git Client's store (else Git's own setup); background: the Git
// window started the run in the background (never the request's claim); hasEntry / refused / same:
// the entry for the request, whether it is marked refused, whether Git sent the same secret (an
// erase without a password counts as the same); pending: the user ticked "remember" for this run,
// host and user with this secret
// security round 1: inAllowed - the request's host is one of the run's own (F4: nothing at all for
// another host); plainHttp - "http" to a host that is not this computer (F9: never kept, never
// answered in the background); an erase needs the password Git sends to match (F4)
inline CSalGitCredAction SalGitCredDecide(CSalGitCredOp op, bool storeMode, bool background, bool hasEntry, bool refused,
                                          bool same, bool pending, bool inAllowed, bool plainHttp)
{
    if (!inAllowed)
        return gcaNone;
    switch (op)
    {
    case gcoGet:
        if (background && plainHttp)
            return gcaNone;
        return hasEntry && !refused ? gcaAnswer : gcaNone;
    case gcoErase:
        return hasEntry && same ? gcaMarkRefused : gcaNone;
    case gcoStore:
        if (plainHttp)
            return gcaNone;
        if (background)
            return hasEntry && same && !refused ? gcaTouch : gcaNone;
        if (storeMode || pending)
            return !hasEntry ? gcaAdd : same && !refused ? gcaTouch
                                                         : gcaReplace;
        // 458 (R3-9): Git stores a password after it worked - the refused entry's own password
        // working again clears the mark (in Git's-setup mode too; the background never does)
        if (hasEntry && same)
            return refused ? gcaReplace : gcaTouch;
        return gcaNone;
    }
    return gcaNone;
}

// "http" to anything but this computer: the password would travel readable (F9)
inline bool SalGitCredPlainHttp(const std::string& protocol, const std::string& hostWithPort)
{
    if (SalGitLower(protocol) != "http")
        return false;
    std::string h = SalGitLower(hostWithPort);
    if (!h.empty() && h[0] == '[') // exactly [::1] or [::1]:port (security round 3, note)
    {
        if (h == "[::1]")
            return false;
        return !(h.compare(0, 6, "[::1]:") == 0 && h.size() > 6 && h.find_first_not_of("0123456789", 6) == std::string::npos);
    }
    size_t colon = h.rfind(':');
    if (colon != std::string::npos)
        h = h.substr(0, colon);
    if (h == "localhost")
        return false;
    // 127.d.d.d only, every part a number up to 255 (security round 2, S2-4: "127.attacker.example"
    // and "127.0.0.1.nip.io" are names of other computers)
    std::vector<std::string> parts = SalGitSplit(h, '.');
    if (parts.size() != 4 || parts[0] != "127")
        return true;
    for (const std::string& x : parts)
        if (x.empty() || x.size() > 3 || x.find_first_not_of("0123456789") != std::string::npos || std::stoi(x) > 255)
            return true;
    return false;
}

// Git's percent-encoding of a prompt's parts (strbuf_add_percentencode): controls and bytes above
// 0x7e always; 'host' keeps letters, digits and "-.:[]"; otherwise the URL-unsafe characters, and
// '/' with 'slash'
inline std::string SalGitPromptEncode(const std::string& s, bool slash, bool host)
{
    static const char* unsafe = " <>\"%{}|\\^`:?#[]@!$&'()*+,;=";
    static const char* hexd = "0123456789ABCDEF";
    std::string r;
    for (char c : s)
    {
        unsigned char ch = (unsigned char)c;
        bool enc = ch <= 0x1F || ch >= 0x7F || (ch == '/' && slash) ||
                   (host ? !((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || strchr("-.:[]", ch) != nullptr) : strchr(unsafe, ch) != nullptr);
        if (enc)
        {
            r += '%';
            r += hexd[ch >> 4];
            r += hexd[ch & 15];
        }
        else
            r += c;
    }
    return r;
}

// does the text between the quotes of Git's "Username for '...'" / "Password for '...'" name this
// request exactly? Git writes "protocol://[user@]host[/path]" - as it is (before 2.45.3 / 2.46.3 /
// 2.47.2, or credential.sanitizePrompt off) or percent-encoded (the user with '/', the host, the
// path). Parsing the text instead let a user name holding "github.com/" show another server than
// the one the password goes to (security round 3, R3-1)
// Feature 458 (R3-3): Git writes the host as the address has it ("LOCALHOST") while the request's
// host is read in lower case - the scheme and the host compare without case, the user and the path
// exactly
inline bool SalGitPromptNames(const std::string& quoted, const std::string& protocol, const std::string& host,
                              const std::string& path, const std::string& user)
{
    if (protocol.empty() || host.empty())
        return false;
    auto names = [&](const std::string& userPart, const std::string& hostPart, const std::string& pathPart) -> bool
    {
        std::string pre = protocol + "://";
        if (quoted.size() != pre.size() + userPart.size() + hostPart.size() + pathPart.size())
            return false;
        size_t o = 0;
        if (SalGitLower(quoted.substr(o, pre.size())) != SalGitLower(pre))
            return false;
        o += pre.size();
        if (quoted.compare(o, userPart.size(), userPart) != 0)
            return false;
        o += userPart.size();
        if (SalGitLower(quoted.substr(o, hostPart.size())) != SalGitLower(hostPart))
            return false;
        o += hostPart.size();
        return quoted.compare(o, pathPart.size(), pathPart) == 0;
    };
    if (names(user.empty() ? std::string() : user + "@", host, path.empty() ? std::string() : "/" + path))
        return true;
    return names(user.empty() ? std::string() : SalGitPromptEncode(user, true, false) + "@", SalGitPromptEncode(host, false, true),
                 path.empty() ? std::string() : "/" + SalGitPromptEncode(path, false, false));
}

// which request of 'cands' (newest first, each with the user name the question would carry) does the
// quoted text of a user name / password question belong to? The newest that it names - and -1 when
// none does, or when it also names a different request: Git before 2.45.3 / 2.46.3 / 2.47.2 writes
// the text unencoded, and "https://x@github.com/@evil.example" is then github.com (path
// "@evil.example") as well as evil.example (user "x@github.com/") - such a question names no server
// (refute-first round 3, N3)
inline int SalGitPromptMatch(const std::string& quoted, const std::vector<CSalGitCredFields>& cands)
{
    int found = -1;
    for (size_t i = 0; i < cands.size(); i++)
    {
        const CSalGitCredFields& c = cands[i];
        if (!SalGitPromptNames(quoted, c.Protocol, c.Host, c.Path, c.User))
            continue;
        if (found < 0)
        {
            found = (int)i;
            continue;
        }
        const CSalGitCredFields& f = cands[found];
        if (SalGitLower(f.Protocol) != SalGitLower(c.Protocol) || SalGitLower(f.Host) != SalGitLower(c.Host) ||
            f.Path != c.Path || f.User != c.User)
            return -1;
    }
    return found;
}

// the run's own hosts (F4): 'host' (with its port; the default port equals none - 458, R3-1) is one
// of them
inline bool SalGitCredHostAllowed(const std::vector<std::string>& allowed, const std::string& protocol, const std::string& host)
{
    std::string scheme = SalGitLower(protocol) + "://";
    for (const std::string& a : allowed)
        if (SalGitLower(a.substr(0, scheme.size())) == scheme && SalGitCredHostEqual(protocol, a.substr(scheme.size()), host))
            return true;
    return false;
}

// the allowed-set entry of a remote URL ("" for a URL that is not http / https)
inline std::string SalGitCredAllowedOf(const std::string& url)
{
    CSalGitCredUrl u = SalGitParseCredUrl(url);
    if (!u.Ok || (u.Scheme != "http" && u.Scheme != "https"))
        return std::string();
    return u.Scheme + "://" + SalGitCredHostOf(u);
}

// 458 G2 (leftover L1): the https server Git LFS uses for an SSH address of the repository (git-lfs's
// EndpointFromSshUrl: "git@host:path" / "ssh://[user@]host[:port]/path" -> "https://host/path" - no
// user, no port) in SalGitCredAllowedOf's form ("https://host"); "" when 'url' is no SSH address
inline std::string SalGitLfsSshAllowed(const std::string& url)
{
    std::string h = SalGitSshHostOf(url); // "host" or "[host]:port"
    if (h.empty())
        return std::string();
    if (h[0] == '[')
    {
        size_t close = h.find(']');
        if (close == std::string::npos || close < 2)
            return std::string();
        h = h.substr(1, close - 1);
    }
    if (h.find_first_of("/?#@[] ") != std::string::npos)
        return std::string();
    return SalGitCredAllowedOf("https://" + (h.find(':') != std::string::npos ? "[" + h + "]" : h) + "/");
}

// the last use is written at most once a day per entry (clarification Q5)
inline bool SalGitCredTouchDue(unsigned long long lastUsed, unsigned long long now)
{
    const unsigned long long day = 864000000000ULL; // 24 h in 100 ns
    return now < lastUsed || now - lastUsed >= day;
}
