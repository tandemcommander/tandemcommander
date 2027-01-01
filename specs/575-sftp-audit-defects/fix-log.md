# Fix log - feature 575

## Before (main 5c03bf7eb, 2027-01-01)

- [11] `build_client.cmd hostile_packets`, then every one of 1040 allocations refused once during an exchange with `diffie-hellman-group14-sha256` and with the
  group exchange: **25 fail** - C0000005 (e.g. group14, OpenSSL allocations 455-469) and leaks (e.g. 339, 341, 361, 363).
- [16] row `password-change` of the hostile suite: `STAGE login fail -13`, "Packet filter: rejected packet (type 60)".
- The other points: read in the code to their end; the rows that show them are listed below with their results before and after.

## Work

