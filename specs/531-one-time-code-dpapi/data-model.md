# Data model - 531

| Form | First byte | Written | Read |
|---|---|---|---|
| scrambled | 1 | portable edition without a Master Password | always |
| old encrypted | 2 | never | with the Master Password |
| bound to the account | 3 | installed edition without a Master Password | the same Windows account |
| encrypted | 4 | with a Master Password | with the Master Password |

**Master Password check record**: a form-4 value holding 32 random bytes, registry value `Master Password Check`.
The old `Master Password Verifier` is removed only once the new one is stored.

Transitions: old check record -> new at the first save after the Master Password was entered; forms 1 and 2 -> 3 or 4
at the next save of the owner (FTP, SFTP) when they can be opened, otherwise unchanged.

**Login question**: name, instruction, prompt (cleaned text), echo flag, answer (wiped after use). Never stored.
