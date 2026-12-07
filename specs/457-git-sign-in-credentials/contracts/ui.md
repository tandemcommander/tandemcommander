# Contract - what the user sees (457)

All texts come from the Git Client's string table (`lang/lang.rc2`) and are translated for every
enabled language. In the examples below `<host>` is the host and port Git named, and `<storage>`
is one of the storage names listed at the end. A secret is never part of a text.

## Failure texts (the progress window's note and the Git window's error box)

| Kind | First sentence | Then |
|---|---|---|
| missing, foreground, no helper | `Git has no password for <host>, and no credential manager is set up that could ask for one.` | `Choose Sign in... to enter it; the Git Client can also remember it.` |
| missing, helper that cannot ask | `Git has no password for <host> in <storage>.` | `Choose Sign in... to enter it.` |
| missing, background | `The background fetch could not sign in to <host>: no password is stored.` | `Fetch once from the toolbar to enter it.` |
| refused | `<host> refused the user name and password Git sent (from <storage>).` | `The password may have changed or expired, or a token is needed instead of the password. Choose Sign in... to replace it.` |
| cancelled | `The sign-in was cancelled.` | - |
| SSH unknown host key | `<host> is not a known SSH host, and Git could not ask whether to trust it.` | `Run the operation again in the foreground to answer the question, or add the host to known_hosts.` |
| SSH host key changed | `The SSH host key of <host> has changed. This can mean someone is intercepting the connection.` | `Git did not connect. Check the new key with the server's administrator before you remove the old one from known_hosts.` |
| SSH key refused | `<host> refused your SSH key.` | `Add your public key to your account on the server, or check that ssh-agent has the right key.` |
| SSH passphrase | `Your SSH key needs its passphrase, and it could not be asked.` | `Run the operation in the foreground or add the key to ssh-agent.` |

- After these sentences the failure shows Git's own message, with internal lines removed.
- The failure view gets a **Sign in...** button for the HTTPS kinds (missing, refused). The SSH
  kinds have no button.

## The password dialog (askpass)

- **Title**: `Sign in to <host>`. **Owner**: the progress window if it is shown, else the Git window.
- **Text**:
  - `Git needs the password for <user> at <url> (tab <tab title>).` When Git asks for the user name
    instead: `Git needs a user name for <url>.`
  - When the stored password was refused, a warning line comes first:
    `The password stored for <user> was refused by the server.`
- **Fields**: *User name* (shown only when Git asks for it) and *Password or token* (masked).
- **Storage line**:
  - With helpers that store: `Git will keep it in <storage> once the sign-in works.`
  - With no helper: the check box `&Remember it in the Git Client's store` (off). In store mode
    the line reads `The Git Client will keep it in its store once the sign-in works.`
- **Buttons**: `Sign in` (default), `Cancel`. A password with a line break is refused with
  `A password cannot contain a line break.`

## SSH questions

- **Passphrase**: title `SSH key passphrase`, text `Enter the passphrase for the key <file>.`, a
  masked field, `OK` / `Cancel`.
- **Host key**: title `Unknown SSH host`, ssh's text (the host, the key type, the fingerprint).
  Buttons `Trust and connect` and `Cancel` (Cancel is the default).
- **SSH password**: as the passphrase, with the text `Enter the password for <user>@<host>.`

## The Sign-in dialog (per repository)

- **Title**: `Sign-in - <repository>`.
- **Remotes list**: `<remote>    <URL without password>`.
- **Details** of the selected remote: a text block with
  - `Credential helpers for this remote:` and one line per helper:
    `<storage> - from <scope> configuration <file>` (`from the Git Client (this command only)` for
    the Git Client's own);
  - `Can ask for a password: yes|no`;
  - `Stored for <user>@<host>: yes | no | decided by Git Credential Manager | unknown (<program>)`.
  - With no helper: `Git keeps no passwords for this remote. The Git Client asks when a password
    is needed.`
  - For an SSH remote: `This remote signs in with SSH keys; passwords are not used.`
- **Buttons**:
  - `&Enter password...` (or `&Replace password...` when one is stored): asks user and password,
    then stores them.
  - `&Remove password`: asks first.
  - `Use Git &Credential Manager...`: asks first and names the file and the lines.
  - `Close`.
- **Opened from**: Repository Settings (`&Sign-in...` next to Remotes... and Identity...), the
  repository menu (`Sign-&in...`), and the failure view's **Sign in...**.

## Options → Passwords page

- **Section *Where the Git Client keeps passwords*** (radios):
  - `Use &Git's own setup (recommended)`
  - `Use the Git Client's own &store`
- **Section *Git's setup***: the helpers of the user's and the system's Git configuration, as in
  the details text.
- **Section *The Git Client's store***:
  - the file path;
  - `Encrypted with Windows data protection (DPAPI) for your Windows account: other Windows users,
    other computers and copies of the file cannot read it - programs that run under your own account
    can, as with Windows Credential Manager. Copied to another computer or account it cannot be
    read: the passwords must be entered again.`;
  - the entries list (`<host>    <user>    last used <date>    [refused]`);
  - buttons `&Add...`, `&Edit...`, `&Delete`, `Delete &all`.
- Changes are held until OK. Cancel discards them, and their secrets are wiped.
- **Unreadable file**: the section says
  `The store file cannot be opened: <reason>. It is kept as it is.` and the button
  `Start a &new store` appears.

## Storage names

| Kind | Text |
|---|---|
| manager | `Git Credential Manager` |
| wincred | `Windows Credential Manager (wincred)` |
| store | `a plain-text file (<file>)` |
| cache | `Git's memory cache` |
| tandem | `the Git Client's store` |
| other | `the program <value>` |
| none | `no storage` |
