number: 46
url: https://github.com/tandemcommander/tandemcommander/issues/46
author: marek003
created: 2026-12-27
labels: bug, ai backlog

# SFTP: „SSH handshake failed“ u serveru, který nabízí jen ETM MAC

Připojení přes SFTP plugin skončí chybou „SSH handshake failed: Unable to exchange encryption keys“.

Server: OpenSSH 9.9

- Nabízené MAC: hmac-sha2-256-etm@openssh.com, hmac-sha2-512-etm@openssh.com, umac-128-etm@openssh.com
- OpenSSH ve Windows se připojí bez problémů s hmac-sha2-512-etm.
- K serveru se stejnou verzí OpenSSH, ale jiným nastavením se Tandem Commander připojí.

Bylo by možné aktualizat SSH knihovny, aby podporovala ETM MAC a moderní šifry (aes-gcm, chacha20-poly1305). Diky moc.

Verze: Tandem Commander 0.7

## Comments

### pavel-stupka, 2026-12-28

Dobrý den, děkuji za přesný popis. Chyba je v kódu - použitá knihovna libssh2 ETM MAC umí, ale SFTP plugin je nemá povolené.

V další verzi povolím:

- `hmac-sha2-256-etm@openssh.com`
- `hmac-sha2-512-etm@openssh.com`

Knihovnu kvůli tomu není potřeba aktualizovat. `chacha20-poly1305` už plugin nabízí, spojení ale i s ní končilo na neshodě MAC, takže to oprava vyřeší také.

AES-GCM musím ještě vyřešit.
