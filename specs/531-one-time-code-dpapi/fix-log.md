# Fix log - 531 one-time code, DPAPI

## Measured before (HEAD 693b6baed, Debug x64, `probe/result_before.txt`)

| Row | Result |
|---|---|
| PLAIN, PW | PASS |
| OTP, CODEFIRST | FAIL - the server received the saved password as the answer to "Verification code:" |
| KEY | FAIL - the key was accepted, the program said it was rejected |
| PWOTP | FAIL - the password was accepted, the login refused |

Stored passwords: read back with `vault531.py` from the published table, without any key.
The remaining rows were added for the new behaviour and were not run before the change.

## Findings fixed on the way (severity 5 or less)

- `FillBufferWithRandomData` fell back to `rand()` when the system generator failed.
- `CPasswordManager::Load` could leave a check record that was not read whole.
- SFTP `ReEncryptBlob` released the stored password before the new one was allocated.
