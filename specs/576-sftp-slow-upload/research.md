# Research: what counts as an answer, and what is compared

`T` = the time-out. Two rules end a wait since 575: *Deadline* (nothing has moved for `T`) and *Crumbs* (every `4 T` of waiting must have brought 100 bytes a second).

## 1. Data that are sent (points 1)

Measured at 42027dc64 with `T` = 1 s, after a quick download:

| Line | End | Rule | Why |
|---|---|---|---|
| 200 kB/s, 1,000,000 bytes | 4.2 s | Crumbs | up to 56 writes go out before an answer is looked at |
| 4 kB/s, 36,000 bytes | 1.1 s | Deadline | Windows takes a `send()` of 32 kB whole and says nothing until the room is free again |

**Decision**: `OnWait` asks Windows what the other side has acknowledged (`SIO_TCP_INFO`: `BytesOut - BytesRetrans - BytesInFlight`, at most what was given to the
socket, only ever growing). When it grows in front of the end of the channel's last data, *Deadline* starts again (what lies behind are our answers to messages without content).
For *Crumbs* the growth in the data of the channel counts while a write is not answered (everything that is not data of the channel is taken off: login, padding, renewals of keys).
The confirmation of a write counts its data when it comes, in whatever order. So a byte can count twice: in doubt for the line.

- **At most four writes (128,000 bytes) count as taken since the last answer to a write.** Else a server that takes everything and confirms nothing would hold an upload for hours.
  (The first version went by single writes and let one unanswered write count; it gave up healthy lines whose write is still being sent - see the fix-log.)
- Before each part the answers that are here whole are taken. One that is here in part is not waited for.

**Alternatives**: no system call, but small writes whose size follows the speed (both consultants). It works behind a proxy too, but costs round trips in every
upload over a fast line with a long way and puts a control loop into the fast path. Behind a proxy everything stays as it was in 574. A ramp for writes: the same cost.
Counting what `send()` has taken: it stops growing exactly when the wait begins.

**Limits**: after a loss with a time-out of TCP, `BytesInFlight` falls at once and the place jumps by what was on its way; that happens once (the place only grows
and has an upper end), so a dead line lives at most one `T` longer. Measured with a pulled line in the fix-log, if the machine allows it.

## 2. Answers (point 2)

**Decision**: the number of the request stands at the beginning of an answer; it is read first, then the data count as they come: of DATA what it declares and at most
what was asked for, of a listing at most 256 kB, of a name 16 kB, of anything else 4 kB. Bytes behind the declared data do not count (the consultants: a server could
send one byte of data and 30,000 of rubbish for ever). Of a listing at most 4 kB for each name it declares. An answer to a write counts its data, when it is OK.

## 3. A message that is not whole (point 2)

One answer of 32,000 bytes is one message of SSH; nobody can tell before its end whether it carries anything.

**Decision**: what has come on the line since the last whole message is only *looked at*: with it the period is not ended, but not passed either - it is judged again
when the message is whole, and then only its data count. At most 33 kB, and at most what the open requests for data may still bring. So a server with one endless empty message
gains at most 33 kB / 100 B/s = 330 s once, and without an open request for data nothing. The first plan counted these bytes and took them back later; both consultants showed
that the debt falls on the wrong file and turns an unsigned number over.

## 4. Folder replaced during its listing (point 3)

**Decision**: the same question as before the listing, asked once more behind it when it has entries. An empty one needs none: the server removes no link with
`RMDIR`, and nothing in it is changed. Cost: one round trip for each folder that is not empty.

## 5. Identity of the local file (point 4)

**Decision**: `SalFileIdentityFromHandle` while the file is open for sending, compared with `SalFileIdMatch` beside size and date; only "different" keeps the file.

## 6. Resume (point 5)

**Decision**: the question before (is it a beginning at all?) keeps its own open file. After a *Yes* the file is opened as always, the last part is read through
that handle and compared with the local file, which is open exclusively by then, and the reading goes on behind it. A difference: nothing is written.

## 7. Partial download (point 6)

**Decision**: when the handle cannot remove it, the name does it only when both identities are known and the same. Otherwise it stays and the box
*Cannot delete "<full path>": <reason of Windows>* tells it - an existing text. **Alternative**: a text of its own in 11 languages; it would say the same.
