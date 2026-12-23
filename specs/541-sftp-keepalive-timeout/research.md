# Research: 541-sftp-keepalive-timeout

## R1 When does the time-out end a wait?

- **Decision**: (a) no channel data moved for the length of the time-out: always; (b) the time since the start of the call: only
  where 1.11.1 checks it (no keepalive, or the next message is further away than the time-out).
- **Rationale**: 1.11.1 compares with the start of the call. Checked on every pass, that would end a slow transfer which works
  today with a short keepalive interval. (b) stays, because disconnecting (2 s) relies on it while data still arrives.
- **Alternatives**: only (a) - with the default settings a server that sends a byte now and then could hold an operation that
  is ended today; only (b) on every pass - forbidden by the item.

## R2 What is moved data?

- **Decision**: accepted bytes of a CHANNEL_DATA packet; a received CHANNEL_DATA packet; received bytes of a packet that is not
  complete. When that packet turns out to be another one, its bytes no longer count.
- **Rationale**: a slow line needs long for one packet of 32 KB, and its type is known only at the end (chacha20).
- **Limit**: a server that sends one endless series of huge other messages in small pieces is not ended.

## R3 The busy loop

- **Decision**: a send that blocks sets "wait until writable" alone, not in addition to "until readable".
- **Rationale**: whoever repeats a blocked send does not read first; with unread data the socket is always readable. The
  keepalive message is the exception: it is sent while somebody waits for an answer.

## R4 The library's limit of 60 s

- **Decision**: `sftp_packet_requirev()` and `_libssh2_packet_requirev()` do not apply it to a wait when the session has an
  operation time-out.
- **Rationale**: a request is asked again after each keepalive and each foreign message, and only then the limit is looked at;
  with a time-out above 60 s it would now end the wait more often. Used by open, read, listing, stat and links.

## R5 A keepalive message that finishes a key exchange

- **Decision**: when sending it cleared any wait direction, the caller tries again at once.
- **Rationale**: 538 did this for "writable"; a key exchange finished inside the send clears "readable" as well, and a wait
  with no direction fails at once on Windows.
