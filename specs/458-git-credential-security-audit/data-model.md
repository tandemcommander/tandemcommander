# Data model - 458

No new persistent data except the portable store's file name.

- **Store record** (`CSalGitCredRecord`, unchanged format): `Protocol`, `Host` (now with the port
  as written in the address - R3-1; old records without a port still compare equal to an address
  with the scheme's default port), `Path` (decoded once - R3-2, R4-10), `User` (decoded - R3-2),
  `Secret`, `Created`, `LastUsed`, `Refused`, `Extra`. Editing an entry keeps `Created` and
  `Extra`; `Refused` is cleared only with a new secret (R2-6) or a foreground success of the same
  secret (R3-9). A write whose serialised size exceeds the read limit (16 MiB) is refused (R2-7).
- **Store file**: installed edition unchanged; portable edition
  `credentials-<SID>-<16 hex>.dat` (R2-2); left copies `<store>.new-*` deleted only after they
  were read successfully (R2-3); `<store>~RF*.TMP` left by `ReplaceFileW` removed after a
  finished write (R2-8).
- **Sign-in session** (memory): token, job, top-level Git pid (new, Q5), run class (new, Q5),
  allowed hosts computed once (R8-8 a), questions.
- **Question** (memory): kind; new state *withdrawn* when its askpass client disconnected
  (R5-4); a refusal goes through the one refusal function (Q5) whose action is a pure rule:

  | run | question kind | action |
  |---|---|---|
  | network or background | any | end the job, answer no |
  | write | user name / password (https) | answer no |
  | write | SSH kinds, other | end the verified ssh ancestors, answer no |
  | read | any | answer no (reads never reach a remote) |

- **Tab** (memory): *background paused after refusal* flag (R3-4, Q4).
