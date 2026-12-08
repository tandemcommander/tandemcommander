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
        size_t e = text.find_first_of("\r\n", p);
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

//*****************************************************************************
//
// URLs as Git's credential code sees them
//

struct CSalGitCredUrl
{
    std::string Scheme; // lower case
    std::string User;   // percent-decoding is not done (Git compares the raw text too)
    std::string Host;   // lower case, without the port
    std::string Port;   // "" = the scheme's default
    std::string Path;   // without the leading '/', "" = none
    bool Ok = false;
};

// "scheme://[user[:password]@]host[:port][/path]"; the password is dropped
// (security round 2, S2-1: a URL with a C0 control character or DEL is no URL - a line break in a
// remote's URL would put a second "host=" into a request to Git's helpers)
// Git's own reading (credential_from_url): the host ends at the first '/', '?' or '#', and the user
// part at the first '@' before it - "https://evil.example?@github.com/x" is evil.example (security
// round 3, note: the last '@' named github.com)
inline CSalGitCredUrl SalGitParseCredUrl(const std::string& url)
{
    CSalGitCredUrl u;
    for (char c : url)
        if ((unsigned char)c < 0x20 || (unsigned char)c == 0x7f)
            return u;
    size_t s = url.find("://");
    if (s == std::string::npos || s == 0)
        return u;
    u.Scheme = SalGitLower(url.substr(0, s));
    size_t hs = s + 3;
    size_t slash = url.find_first_of("/?#", hs);
    std::string auth = url.substr(hs, slash == std::string::npos ? std::string::npos : slash - hs);
    if (slash != std::string::npos && url[slash] == '/')
        u.Path = url.substr(slash + 1);
    size_t at = auth.find('@');
    if (at != std::string::npos)
    {
        std::string ui = auth.substr(0, at);
        size_t colon = ui.find(':');
        u.User = colon == std::string::npos ? ui : ui.substr(0, colon);
        auth = auth.substr(at + 1);
    }
    if (!auth.empty() && auth[0] == '[') // [IPv6]:port
    {
        size_t close = auth.find(']');
        if (close == std::string::npos)
            return u;
        u.Host = SalGitLower(auth.substr(0, close + 1));
        if (close + 1 < auth.size() && auth[close + 1] == ':')
            u.Port = auth.substr(close + 2);
    }
    else
    {
        size_t colon = auth.rfind(':');
        u.Host = SalGitLower(colon == std::string::npos ? auth : auth.substr(0, colon));
        if (colon != std::string::npos)
            u.Port = auth.substr(colon + 1);
    }
    if ((u.Scheme == "https" && u.Port == "443") || (u.Scheme == "http" && u.Port == "80"))
        u.Port.clear();
    u.Ok = !u.Host.empty();
    return u;
}

// the "host" value Git's credential protocol uses: the host with ":port" when not the default
inline std::string SalGitCredHostOf(const CSalGitCredUrl& u)
{
    return u.Port.empty() ? u.Host : u.Host + ":" + u.Port;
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

// Git's urlmatch for credential.<pattern>.*: the same scheme, the host (with "*." labels), the
// port, the user when the pattern names one, the pattern's path as a prefix at a '/' boundary
inline bool SalGitCredUrlMatch(const std::string& pattern, const std::string& url)
{
    CSalGitCredUrl p = SalGitParseCredUrl(pattern), u = SalGitParseCredUrl(url);
    if (!p.Ok || !u.Ok)
        return false;
    if (p.Scheme != u.Scheme || p.Port != u.Port || !SalGitCredHostMatch(p.Host, u.Host))
        return false;
    if (!p.User.empty() && p.User != u.User)
        return false;
    std::string pp = p.Path;
    while (!pp.empty() && pp.back() == '/')
        pp.pop_back();
    if (pp.empty())
        return true;
    std::string up = u.Path;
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
            r.Url = u.Scheme + "://" + r.Host + (u.Path.empty() ? "" : "/" + u.Path);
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
            r.Url = u.Scheme + "://" + r.Host + (u.Path.empty() ? "" : "/" + u.Path);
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
        r.push_back(e);
    }
    return r;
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
    std::string v = value;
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

// the entry for a request: the same protocol, host (case-insensitive), path and user; an entry
// without a user also answers a request without one; -1 = none
inline int SalGitCredFind(const std::vector<CSalGitCredRecord>& recs, const std::string& protocol, const std::string& host,
                          const std::string& path, const std::string& user)
{
    for (size_t i = 0; i < recs.size(); i++)
    {
        const CSalGitCredRecord& e = recs[i];
        if (SalGitLower(e.Protocol) == SalGitLower(protocol) && SalGitLower(e.Host) == SalGitLower(host) && e.Path == path &&
            e.User == user)
            return (int)i;
    }
    return -1;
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
        return hasEntry && same && !refused ? gcaTouch : gcaNone;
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
inline bool SalGitPromptNames(const std::string& quoted, const std::string& protocol, const std::string& host,
                              const std::string& path, const std::string& user)
{
    if (protocol.empty() || host.empty())
        return false;
    std::string raw = protocol + "://" + (user.empty() ? std::string() : user + "@") + host + (path.empty() ? std::string() : "/" + path);
    std::string enc = protocol + "://" + (user.empty() ? std::string() : SalGitPromptEncode(user, true, false) + "@") +
                      SalGitPromptEncode(host, false, true) + (path.empty() ? std::string() : "/" + SalGitPromptEncode(path, false, false));
    return quoted == raw || quoted == enc;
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

// the run's own hosts (F4): 'host' (with a port that is not the default) is one of them
inline bool SalGitCredHostAllowed(const std::vector<std::string>& allowed, const std::string& protocol, const std::string& host)
{
    std::string key = SalGitLower(protocol) + "://" + SalGitLower(host);
    for (const std::string& a : allowed)
        if (SalGitLower(a) == key)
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

// the last use is written at most once a day per entry (clarification Q5)
inline bool SalGitCredTouchDue(unsigned long long lastUsed, unsigned long long now)
{
    const unsigned long long day = 864000000000ULL; // 24 h in 100 ns
    return now < lastUsed || now - lastUsed >= day;
}
