# Contract: questions of the server at SFTP login

A question is answered with the known password only when all hold:
1. the round has exactly one question and it is hidden;
2. the password was not used for a question in this login yet, and it is not empty;
3. the whole text, without case, spaces around and the colon, is a request for the password: the word itself in a
   listed language, with an optional listed prefix ("enter", "your", ...) or suffix ("for <login>"), or "<login>'s
   password". <login> is the user name of this login, alone or followed by "@..." without a space.

Everything else is shown, one question at a time, with the server's name and instruction.

- Shown text: control characters except line breaks and all direction marks removed, cut at whole characters to a limit.
- A round without questions shows nothing and is answered with nothing.
- Cancel sends nothing and ends the login. Without a window to ask in, the login fails.
- A connection that ended while a question was open is reported as lost, not as a refused login.
- Answers are never logged or stored, and are wiped.
