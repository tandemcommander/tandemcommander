# Data model - 487

## Approval (member state of `CSFTPSession`, for one `Connect`)

| Field | Meaning |
|---|---|
| `ApprovedHostKeyB64` (`char*`, owned) | the whole base64 host-key blob the user approved; NULL = no approval |
| `ApprovedHost` (`char*`, owned) | `Params.Host` as the connect used it |
| `ApprovedPort` (`int`) | `Params.Port` |
| `ApprovedHostKeyFingerprint` (`char[128]`) | its SHA-256 fingerprint, for the log and the warning |

Life: cleared at the start of every `Connect` and in the destructor; set when the user answers
*Trust* / *Accept New Key* or *Once*; replaced by a later answer.

## Pending key (`PendingHostKeyB64`, `char*`, owned)

The whole blob of the key the last `cpHostKey` prompt is about; set by `EvaluateHostKey` when it
asks, moved into the approval when the user accepts, freed by the destructor or replaced by the
next prompt.

## Rule (`src/common/salsshhostkey.h`)

- `SalSshHostKeyApprovalCovers(approvedHost, approvedPort, approvedKeyB64, host, port, keyB64)`:
  TRUE only when every text is non-NULL, the approval's host and key are not empty, the ports are
  equal, the hosts are equal byte for byte and the keys are equal byte for byte.
- `SalSshHostKeyAskAsChanged(storeMismatch, haveApproval)`: the warning variant when the store holds
  another key or an approval of this connect exists.
