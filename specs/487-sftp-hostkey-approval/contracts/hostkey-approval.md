# Contract - the host-key approval of one SFTP connect (feature 487)

Internal to the SFTP plug-in; no plug-in API, no stored data.

1. A round's key that the trust store matches exactly (same host, port, blob) is accepted.
2. Otherwise it is accepted without a question only when `SalSshHostKeyApprovalCovers` is TRUE for
   the approval of this connect.
3. Otherwise the round stops before authentication (`Prompt = cpHostKey`), the connection is
   closed, and the UI thread asks; the warning variant when `SalSshHostKeyAskAsChanged`, its
   "previous" fingerprint the approval's when one exists, else the stored one. A log line names
   both fingerprints when an approval existed.
4. *Trust and Store* / *Accept New Key*: the whole pending blob is stored and becomes the approval;
   *Connect Once*: it becomes the approval; *Abort*: the connect ends (`crHostKeyRejected`,
   `IDS_ERR_HOSTKEYDECLINED`).
5. `Connect` starts with no approval.
