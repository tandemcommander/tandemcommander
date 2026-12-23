# Research: libssh2 after 1.11.1

- **Decision**: single fixes as local patches. **Rationale**: no newer release; the development version renamed the
  internal functions and changed much more than faults. **Alternative**: vendoring the development version - rejected
  by the item.
- **Decision**: the fixes are applied in their upstream order on a copy of the tag, with the later internal names
  translated back, and the result is carried into the vendored copy. **Rationale**: the original hunks are kept as
  far as possible, which keeps the comparison with upstream easy.
- **Decision**: a hostile server of our own. **Rationale**: a library server sends only well-formed packets.

The verdict on every commit is in the table below (written with task T010).
