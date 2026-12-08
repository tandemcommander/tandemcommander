// R5 harness: how SalGitParsePrompt classifies OpenSSH's askpass prompts (OpenSSH 9.x / 10.x texts)
// and server-controlled keyboard-interactive prompts.
#include <windows.h>
#include <cstdio>
#include <string>
#include "salgitcred.h"

static const char* K(CSalGitPromptKind k)
{
    switch (k)
    {
    case gapOther: return "Other";
    case gapUsername: return "Username";
    case gapPassword: return "Password";
    case gapSshPassphrase: return "SshPassphrase";
    case gapSshPassword: return "SshPassword";
    case gapSshHostKey: return "SshHostKey";
    }
    return "?";
}

int main()
{
    const char* prompts[] = {
        // ssh's own
        "alice@127.0.0.1's password: ",
        "Enter passphrase for key '/c/Users/a/.ssh/id_ed25519': ",
        "Enter passphrase for /c/Users/a/.ssh/id_rsa: ",
        "The authenticity of host '[git.example]:2222 ([10.0.0.1]:2222)' can't be established.\nED25519 key fingerprint is SHA256:abc.\nThis key is not known by any other names.\nAre you sure you want to continue connecting (yes/no/[fingerprint])? ",
        "The authenticity of host 'git.example (10.0.0.1)' can't be established.\nED25519 key fingerprint is SHA256:abc.\nAre you sure you want to continue connecting (yes/no/[fingerprint])? ",
        "Warning: the ED25519 host key for 'git.example' differs from the key for the IP address '10.0.0.9'\nOffending key for IP in /c/Users/a/.ssh/known_hosts:3\nMatching host key in /c/Users/a/.ssh/known_hosts:2\nAre you sure you want to continue connecting (yes/no)? ",
        "Enter alice@git.example's old password: ",
        "Enter alice@git.example's new password: ",
        "Confirm user presence for key ED25519-SK SHA256:abc",
        "Enter PIN for ED25519-SK key /c/Users/a/.ssh/id_ed25519_sk: ",
        "Allow shared connection to git.example? ",
        "Accept updated hostkeys? (yes/no): ",
        "Password: ",
        // server-controlled keyboard-interactive prompt (a user-chosen ssh command keeps kbd-int on)
        "git@corp-git.example's password: ",
        "The authenticity of host 'corp-git.example' can't be established. Are you sure you want to continue connecting (yes/no)? ",
    };
    for (const char* p : prompts)
    {
        CSalGitPrompt r = SalGitParsePrompt(p);
        std::string one = p;
        for (char& c : one)
            if (c == '\n')
                c = '|';
        printf("%-14s host=[%s] user=[%s] key=[%s]  <- %.90s\n", K(r.Kind), r.Host.c_str(), r.User.c_str(), r.KeyFile.c_str(), one.c_str());
    }
    // the SSH hosts the session compares with (GcSessionAllowed): ssh:// URLs as parsed
    const char* urls[] = {"ssh://git@Git.Example:2222/x.git", "ssh://git@Git.Example/x.git", "git@Git.Example:x.git"};
    for (const char* u : urls)
    {
        CSalGitCredUrl p = SalGitParseCredUrl(u);
        printf("url %-36s ok=%d scheme=%s host=[%s]\n", u, p.Ok, p.Scheme.c_str(), p.Host.c_str());
    }
    return 0;
}
