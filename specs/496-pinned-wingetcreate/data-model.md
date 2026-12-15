# Data model - 496

## wingetcreate pin (in `tools/winget/wingetcreate-pin.ps1`, defined once)

| Field | Value | Rule |
|---|---|---|
| `$WingetCreateVersion` | `1.28.1.0` | the release tag without `v` |
| `$WingetCreatePinnedUrl` | `https://github.com/microsoft/winget-create/releases/download/v<version>/wingetcreate.exe` | built from the version; never `aka.ms/.../latest` |
| `$WingetCreateSha256` | `63D980BA79E97042395BD6EB5992C2DB9E01E9E7A8A22958A95C288F27310413` | upper-case hex, compared case-insensitively |
| `$WingetCreateSignerSubject` | `CN=Microsoft Corporation, O=Microsoft Corporation, L=Redmond, S=Washington, C=US` | exact match |
| `$WingetCreateIssuerPrefix` | `CN=Microsoft Code Signing PCA` | prefix match on the issuer |

## Private folder (one per `-Submit` run)

States: *created* (new, empty) → *filled* (one `wingetcreate.exe`, from a PATH copy or the download) →
*checked* (passes) → *run* → *removed*; any failure → *removed*, script exit 1, token never looked up.
