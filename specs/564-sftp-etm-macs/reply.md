state: not-sent

Dobrý den, opraveno, bude to ve verzi po 0.7.0 (feature 564).

- SFTP plugin teď nabízí i `hmac-sha2-256-etm@openssh.com` a `hmac-sha2-512-etm@openssh.com`. Vyzkoušeno proti skutečnému OpenSSH 9.6 i 9.9 s přesně těmi MAC, které uvádíte: přihlášení heslem i klíčem, výpis složky, stahování a nahrávání, s AES-CTR i s `chacha20-poly1305`, i když server během přenosu obnovuje klíče.
- Se servery, které fungovaly dosud, se použijí stejné algoritmy jako ve verzi 0.7.0.
- Když se server a program na něčem neshodnou, hláška řekne, co chybí: metoda výměny klíčů, typ klíče serveru, šifra nebo MAC.

Zatím neumíme `umac-128-etm@openssh.com`, AES-GCM a klíče Ed25519. K vašemu serveru to potřeba není, stačí kterýkoli z těch dvou MAC a jedna z šifer AES-CTR nebo `chacha20-poly1305`.
