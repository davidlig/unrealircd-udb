# Changelog

All notable changes to UDB are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).
UDB 4.0.0 is still in the release-candidate phase; every version below is a
prerelease for UnrealIRCd 6.2.x.

## [4.0.0-rc4] - 2026-12-18

### Changed

- **Breaking:** `N::pass` verification is delegated to UnrealIRCd. The hash
  after the `argon2id:$argon2id$` or `crypt:` prefix is classified with
  `Auth_AutoDetectHashType()` and verified with `Auth_Check()`; `crypt:` only
  authenticates bcrypt (`$2a$`, `$2b$`, `$2y$`) and `argon2id:` only Argon2id,
  identically on every platform. Hashes that depend on the
  platform `crypt()` (`$1$`, `$5$`, `$6$`, `$y$`, DES), plaintext values,
  certificate fingerprints and any other detected type never authenticate, on
  any node (#17).

### Security

- Every `N::pass` attempt, successful or not, adds 3 seconds of UnrealIRCd fake
  lag to the local connection (`add_fake_lag()`, the mechanism UnrealIRCd uses
  for a failed `OPER`). A single connection can no longer force a full bcrypt
  or Argon2 verification on the main thread for each of many nicknames in a
  row, even with valid passwords.

### Removed

- **Breaking:** `sha256:` password support. A node whose local store contains a
  `sha256:` record refuses to open it (`UDB_NATIVE_OPEN_FAILED`), so the module
  fails to load and UnrealIRCd does not start (or the rehash fails). Snapshots
  or mutations carrying `sha256:` are rejected, so upgraded nodes never become
  READY while their authority still holds `sha256:` records. Before upgrading
  any node, run the Ares IRC Services password repair with the previous module
  and replace any remaining `sha256:` records; see *Password migration* in the
  technical documentation (#17).

### Fixed

- `crypt:$2a$…`, `crypt:$2b$…` and `crypt:$2y$…` (bcrypt) passwords now verify
  on Windows, where UnrealIRCd's `crypt()` only implements traditional DES
  (#15, #16).
- `dist/udb.c` builds with UnrealIRCd's stock MSVC `/WX` module target without
  extra compiler flags: the block descriptor static assertion has a pre-C11
  fallback, `NTDDI_VERSION` / `_WIN32_WINNT` are defined with UnrealIRCd's
  values before `<windows.h>`, and the OCL epoch fallback no longer truncates a
  pointer on 64-bit Windows (#15, #16).

### Thanks

- [@juanjiyo](https://github.com/juanjiyo) for reporting the Windows bcrypt
  authentication failure and the MSVC build errors, with a precise diagnosis
  and a tested patch (#15).

## [4.0.0-rc3] - 2026-11-18

### Fixed

- An identified channel founder keeps their initial `+o` when creating a
  non-suspended registered channel and receives `+o` alongside UDB-owned `+q`
  when joining an existing one (#11, #12).
- `C::<channel>::modes` is reversed cleanly on deletion, replacement and channel
  suspension, with correctly aligned unset parameters and support for mode
  strings without a leading `+` (#11, #12).
- `/DBQ <me.id> <query>` runs locally instead of being silently dropped (#11,
  #12).
- The per-frame S2S `DB` informational log is only emitted in debug mode, and
  `dist/udb.c` carries a single header banner (#11, #12).

### Changed

- CI accepts four-component `6.2.x.y` UnrealIRCd Stable releases (#12).
- The test harness waits for the whole node process group on stop, terminates
  descendant daemons created via `setsid()`, and appends to `ircd.log` (#12).
- Corrected the runner label and deploy-executor configuration refresh steps in
  the GitHub Actions runner setup guides (#13, #14).

## [4.0.0-rc2] - 2026-11-01

### Fixed

- Managed extended G-lines are normalized safely, so country G-lines match
  GeoIP again after storage canonicalization (#9, #10).

### Changed

- Clarified the DB wire protocol documentation and removed stale references
  (#8).

## [4.0.0-rc1] - 2026-10-12

First release candidate of UDB 4.0.0 (#5, #6).

### Added

- Native indexed persistence for all six blocks (`N`, `C`, `I`, `S`, `L`, `K`)
  in `PERMDATADIR/udb`, with a bounded per-node cache, a global WAL and two
  checkpoint slots.
- `HEL 4` peer negotiation with mandatory OCL, staged snapshots, origin
  metadata and durable ACK pacing.
- Windows storage and test harness support.
- OpenSSL EVP hashing, with SHA-256 digests, database format and protocol
  unchanged.
- Version-derived catalog metadata (`modules.list`) and English/Spanish
  documentation.

### Removed

- Compatibility with legacy protocols and text databases. There is no automatic
  migration; every node and the selected Services authority must implement the
  new contract.

[4.0.0-rc4]: https://github.com/davidlig/unrealircd-udb/compare/4.0.0-rc3...4.0.0-rc4
[4.0.0-rc3]: https://github.com/davidlig/unrealircd-udb/compare/4.0.0-rc2...4.0.0-rc3
[4.0.0-rc2]: https://github.com/davidlig/unrealircd-udb/compare/4.0.0-rc1...4.0.0-rc2
[4.0.0-rc1]: https://github.com/davidlig/unrealircd-udb/releases/tag/4.0.0-rc1
