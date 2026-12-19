# UDB for UnrealIRCd 6

UDB (Unreal DataBase) is a global **UnrealIRCd 6** module that maintains a distributed database for nicknames, channels, per-IP policy, settings, per-server options, and sanctions, with atomic persistence, staged snapshot reconciliation, and explicit authority control.

**Current module version:** `4.0.0-rc4` (release candidate)
**Declared compatibility:** UnrealIRCd `6.2.*`
**Module name:** `third/udb`
**License:** GPL v2 or later

Module versioning is independent of the **HEL 4** protocol and native storage
generation **4**. See the [technical guide](doc/udb_technical_en.md) for deployment
requirements and the [test guide](tests/README.md) for validation scope and
remaining limitations.

## What UDB manages

| Block | Content |
|---|---|
| `N` | Nicks: password, CIDR access, vhost, operclass, modes, snomasks, SWHOIS, forbid/suspend |
| `C` | Channels: founder, modes, topic, access, forbid/suspend, options |
| `I` | IP/realhost: clone limits, `nolines` exemptions, explicit host/vhost |
| `S` | Global settings: clones, flood, service masks, vhost key/suffix, propagator |
| `L` | Per-server options, currently `DEBUG` |
| `K` | G-Line, Z-Line, Shun, Q-Line, Spamfilter |

UDB is **not an interactive NickServ/ChanServ registration service**. A selected authority/Services normally changes the database through the S2S `DB` protocol; each IRCd validates, persists, and applies those changes. Block K uses one canonical profile schema; its exact G/Z/S/Q and dynamic Spamfilter F contract is documented in the technical guide.

## Highlights

- Six persistent blocks with strict schema validation.
- Copy-on-write mutations: persistence occurs before new runtime state is published.
- Native stable-file commits; no whole-block text rewrite.
- Six-root durability through one global WAL and two checkpoint slots.
- Mandatory **HEL 4** negotiation and mandatory **OCL** capability between UDB peers.
- `INF → RES → BEGIN/PUT/END → ACK` reconciliation with canonical SHA-256 state manifests, staging caps, inactivity and absolute timeouts.
- Authoritative freshness (Policy A): selected propagator is authoritative; local filesystem timestamps (`mtime`) never override network state or decide record ownership.
- Propagator/authority selection only from directly linked peers.
- Ordered failover through distributed `S::propagator`.
- Separate `READY/BOOTSTRAPPING` readiness and `OK/DEGRADED/STALE` sync health.
- Fail-closed admission: a NOT_READY node rejects new local clients until a durable database is recovered.
- Distributed operclass registry **OCL** and globally consistent **OCLG** projection.
- Multihop live mutations while staged snapshot transfers stay hop-by-hop.

## Installation

The repository ships a standalone bundle at:

```text
dist/udb.c
```

`modules.list` registers `third/udb` for UnrealIRCd `6.2.*`. After installing/compiling the module using UnrealIRCd's module mechanism, load it with:

```text
loadmodule "third/udb";
```

Typical minimal configuration when this node should obtain its database from Services/another peer:

```text
udb {
    propagator "ares-services.example.net";
};
```

Validate configuration and restart:

```bash
./unrealircd configtest
./unrealircd restart
```

With no propagator policy, a truly fresh database directory initializes as a **standalone authority** with an empty READY database. Once READY and still policy-free, that node accepts no remote imports.

## Configuration

```text
udb {
    propagator "ares-services.example.net";
    password-flood "5:60";
    cache-size 134217728;
    max-staged-records 10000000;
    max-staged-bytes 17179869184;
    sync-inactivity-timeout 60;
    sync-absolute-timeout 3600;
    stale-timeout 300;
    anti-entropy-interval 1800;
};
```

| Directive | Default | Note |
|---|---:|---|
| `propagator` | — | One server name in local configuration |
| `password-flood` | `5:60` | Failed attempts per profile/IP and time window; each password attempt also adds 3 s of native fake lag |
| `cache-size` | 128 MiB | Decimal bytes; local |
| `max-staged-records` | 10,000,000 | Per block |
| `max-staged-bytes` | 16 GiB | Physical quota |
| `sync-inactivity-timeout` | 60 s | Refreshed by PUT activity |
| `sync-absolute-timeout` | 3600 s | Absolute |
| `stale-timeout` | 300 s | NOT_READY age before STALE |
| `anti-entropy-interval` | 1800 s | MANIFEST REQ cadence with ±10% jitter |

Unlike local `udb::propagator`, distributed `S::propagator` may contain an ordered list:

```text
udb-a.example.net,udb-b.example.net,udb-c.example.net
```

Local configuration takes precedence over S.

## Persistence

The exclusive new store lives in **`PERMDATADIR/udb`**: six stable binary
`udb_N/C/I/S/L/K.db` containers, `udb_wal.db` and two `udb_meta0/1.db` slots.
There is no migration or compatibility reader. Deploy the new module on all nodes;
never edit live files or restore only part of a store.

Indexed queries read bounded pages on demand, not entire blocks. Cache defaults
to 128 MiB and is independently configurable per node in decimal bytes, for
example `cache-size 268435456;` for 256 MiB. More cache can improve repeated hot
reads, not necessarily bulk writes. Auxiliary storage allocations are capped at
64 MiB, including memtables and the complete 8 MiB delivery/job queue.

Data flush and global WAL flush precede publication, effects, ACK and relay.
Startup streams and validates all referenced data for all six roots before serving:
it scales with data size in CPU/I/O, but does not load millions of rows into RAM.
Linux implementation and final tests are locally exercised; Windows native x64
NTFS/ACL/I/O code still requires actual MSVC/NTFS qualification.

Observed Linux 1M/5M/10M results at 128/256/512 MiB are recorded in the
[technical qualification](doc/udb_technical_en.md#21-linux-qualification-evidence)
and [machine-readable report](doc/native_storage_benchmarks.json). These are
storage-core measurements, not IRC throughput or cold-device guarantees.

## Protocol and synchronization

A direct link negotiates:

```text
DB <peer> HEL 4 <selector> <epoch> OCL [OCLG]
```

The rest of the protocol is not accepted until HEL 4/OCL is confirmed; HEL timeout can cause UDB to abort the server link. HEL is capability/authority negotiation, not cryptographic peer authentication: UDB inherits the UnrealIRCd server-link trust boundary. Use authenticated TLS links with certificate verification on every UDB hop; without TLS, snapshots, password hashes, channel keys, and mutations are exposed in transit.

DB property values always have explicit type tags: `!n` is NONE (not deletion),
`!u5` is integer 5, and `!sSGVsbG8gd29ybGQ=` is text `Hello world` encoded as
canonical Base64. Numbers and bitmasks use canonical decimal.
Paths use percent-encoding independently; there is no separate BYTES type.
Base64 preserves string bytes but does not encrypt them; schemas reject invalid
contents, including NUL/CR/LF. HEL alone does not authorize writes: the selected
peer and adopted six-block root stream must also permit them.

For an already synchronized authorized root stream (example SID `9SV`, epoch
`0123456789abcdef`, previous watermark 0), the first two live mutations could be:

```text
:9SV DB * INS 0123456789abcdef 1 I::203.0.113.20::clones :!u5
:9SV DB * INS 0123456789abcdef 2 C::#chat::topic :!sSGVsbG8gd29ybGQ=
```

Use the server SID, not a services user UID, and the next consecutive sequence
of the actual stream. See [all properties and S2S examples for IRC services](doc/udb_technical_en.md#104-s2s-examples-for-irc-services)
for prerequisites, every block, option bits, deletion and initial PUT snapshots.

Block `K` uses `expires` as a uint64 (`!u<unix_timestamp>` on wire) for temporary G/Z/S/Q/F sanctions; no `expires` means permanent. Followers relay directed `EXP` requests hop by hop toward the selected root authority and never delete authoritative persistence locally; only that authority removes the expired subtree and originates the sequenced `DEL`.


### Block K IPv4/IPv6 routes

In a UDB path, `::` is the component separator, so every IPv6 `:` is `%3A`; printable `@` and `/` remain literal. For example, use `K::Z::2001%3Adb8%3A%3A1::reason`, `K::Z::2001%3Adb8%3A1234%3A%3A/48::reason`, `K::G::*@2001%3Adb8%3A%3A1::reason`, and `K::S::*@2001%3Adb8%3A%3A1::reason`. Z requires the canonical `inet_ntop()` address spelling and CIDR network address (no host bits); G/S retain `user@host` and do not yet canonicalize IPv6 hosts. See the technical guide for `DB INS`/`DEL` examples and the full policy.


INF binds all six block digests/counts to one root SID, epoch and watermark. Divergent blocks use isolated disk BEGIN/PUT/END staging. Durable END permits ACK, not READY; atomic six-root promotion and complete retained-tail replay/effects precede READY. Values use explicit `!n`, `!u<uint64>` or `!s<Base64>` tags. INF requires the root SID/epoch, and PUT/INS require typed values.

Live mutations are `INS`, `DEL`, and `DRP`; `EXP` is a directed follower-to-authority expiry request. Mutations retain the root origin SID/epoch/sequence while relays validate and forward them; staged snapshot transfers remain hop by hop and are never forwarded.

See [doc/udb_technical_en.md](doc/udb_technical_en.md) for the complete grammar and authority invariants.

## User-facing behavior

Only a profile containing `N::pass` is password-protected and can establish UDB identity:

```text
/NICK alice:Password
```

To recover an occupied password-protected nick:

```text
/NICK alice!Password
/GHOST alice Password
```

Without `N::pass`, a profile is not an identity: its nick may be used when `forbid` and `access` allow it, but it grants neither `account=<nick>` nor `+r`, vhost, oper, modes, snomasks, or SWHOIS. Those configured effects are dormant: UDB neither applies them nor treats them as negative policy that removes equivalent state supplied by another source, including when a dormant record is deleted or a full N snapshot replaces or removes the profile. `N::access` restricts nick use (and authentication when `pass` exists); matching it is never authentication. Password/recovery syntax has no ownership meaning for a profile without `pass`.

`N::snomasks` accepts relative expressions (`+...`, `-...`, or mixed `+c-k`); external snomasks are preserved during profile-only reconciliation. `N::oper` strictly respects external opers: UDB never replaces or claims an existing oper session, and revocation only de-opers sessions genuinely owned by UDB without polluting oper counters. Revoking a UDB-owned oper uses UnrealIRCd's native de-oper cleanup, which clears all snomasks, including externally changed ones.

A `/NICK nick:Password` credential is one-shot and only applies to that attempt: the account, `+r`, and profile effects materialize only once the nick change is effective, and a rejected change (`433`, Q-line, nick-change limits) leaves the current nick's active UDB identity untouched. Successful explicit authentication sends `You are now identified for nickname <nick>.` as a NickServ notice; internal profile refreshes do not repeat it. Initial registration follows the same rule, and a credential from a failed attempt is never reused by a later forced rename. When a formerly passless profile gains its first `N::pass`, `account`/`+r` from another source are not accepted as its authentication. A service-forced nick change (`SVSNICK`) is never UDB authentication: a protected nick reached without a valid active identity is safely renamed away.

A suspended password-protected nick still requires its normal `pass`/`access` checks before it can be adopted. `N::pass` takes `argon2id:$argon2id$…` or `crypt:` followed by a hash that UnrealIRCd classifies and verifies natively; `crypt:` only authenticates bcrypt (`$2a$`/`$2b$`/`$2y$`) and `argon2id:` only Argon2id. Hashes that depend on the platform `crypt()`, plaintext values, certificate fingerprints, and any other detected type never authenticate on any node. `sha256:` is no longer supported: a node with stored `sha256:` records refuses to open its store and UnrealIRCd does not start, so migrate them before upgrading (see *Password migration* in `doc/udb_technical_en.md`). Require TLS for client sessions that send `/NICK nick:Password` or `/GHOST`, because those commands carry the supplied password. Successful authentication is bound to the active nick only: while `N::suspend` exists UDB exposes no account/`+r`, applies no profile effects, and retains no authentication whatsoever. Removing `suspend` from a profile with `pass` renames the current holder and sends the NickServ notices `The nickname <nick> is no longer suspended.` followed by `You have been renamed. If you are the owner, please identify: /NICK <nick>:Password`; the holder must authenticate again, while a profile without `pass` has no identity to revoke and keeps its occupant in place. Account/`+r` alone cannot create identity. UDB neither adds nor removes externally owned `+S`.

A channel key is exclusively the native `+k` parameter in `C::<channel>::modes`, for example `+ntk secret`. Stored `+i`, `+R`, `+z`, and `+k` protect the first JOIN as well as later joins. `C::<channel>::modes` rejects the registration marker `r`, member ranks (`q`, `a`, `o`, `h`, `v`), `P`, and `O`; persistence and oper-only policy are expressed only by the `C::options` bits `PERSISTENT` (`0x08`) and `OPER_ONLY` (`0x10`). `LOCK_MODES` (`0x02`) permits member ranks and list modes `b/e/I`; `SECURE_OPS` (`0x20`) lets only `+q` grant ranks and lets other members remove lower ranks or their own rank where native rules permit. `SAMODE` retains native administrator access. Channel-option bits combine into a mask; logical value `63` enables all six (wire `!u63`). `OPER_ONLY` applies native `+O` when available but remains fail-closed for JOIN without that handler; suspend/unsuspend, option removal, and profile replacement reconcile it before `+P/-P`. If the native handler is unloaded, UDB clears its `+O` ownership and restores the mode for active `OPER_ONLY` channels when the handler returns; a later independent `+O` remains independent. An IRC operator bypasses all UDB JOIN restrictions, including `forbid`, `OPER_ONLY`, and `+k`; an identified founder bypasses them except when the profile has `suspend` or `forbid`, and on JOIN keeps/receives `+o` in addition to UDB-owned `+q` (whereas non-founder first joiners have initial `+o` stripped). Invitations cannot bypass `forbid` or `OPER_ONLY`, while `/INVITE` and materialized `+I` otherwise retain native semantics. Native `+r` is UDB-owned registered-channel state: it is applied when the channel is registered even if the channel already exists, removed while `C::<channel>::suspend` exists or the profile is deleted, and restored together with founder `+q` when suspension is lifted. While `C::<channel>::suspend` exists, every local user who joins the channel receives a ChanServ notice carrying the stored record value as the suspension reason.

Independent native JOIN restrictions still apply to IRC operators unless they have the relevant native override permission. Any IRC operator may join through UDB-owned `+O` without the native `channel:operonly:join` permission; independently set `+O` still requires it. UDB removes native `+O` only when UDB applied it; independently set `+O` survives unrelated option updates.

An identified founder already in a non-suspended registered channel can recover their own `+q` with `/MODE #channel +q nickname` without rejoining, even with `LOCK_MODES` or `SECURE_OPS`. This exception requires the current founder nick, user mode `+r`, channel membership, and an isolated `+q` with exactly one self target. It does not identify the user or extend permissions for other targets, compound mode commands, or `SAMODE`.

## Operator diagnostics

```text
/UDB STATUS
/UDB OPERCLASSES [filter]
/UDB OPERCLASS <name>
/DBQ <block>[::path]
/DBQ <server> <block>[::path]
```

Start with `/UDB STATUS`: it reports readiness, sync health, recovery state, selected propagator, policy, availability, and local-client admission.

`/UDB OPERCLASSES` shows whether all participating IRCds have supplied OCL inventories. `/UDB OPERCLASS <name>` verifies that a class exists with the same effective digest everywhere.

### Secret redaction

The implementation redacts `N::*::pass`, `S::encryption_key`, and the complete `C::<channel>::modes` value because it may contain a native `+k` key. Mode debug notices also redact parameters whenever the mode expression contains `k`.

## Development

Canonical sources live in `src/`; do not edit `dist/udb.c` as the primary source.

Regenerate the bundle:

```bash
scripts/format-sources.sh
python3 scripts/bundle.py
```

Check for bundle drift without writing:

```bash
python3 scripts/bundle.py --check
```

CI builds a compatible UnrealIRCd Stable and runs pytest/cmocka plus native engine checks. See the [test guide](tests/README.md) for observed coverage and unverified platform/performance boundaries; do not infer multihop or Windows proof from a successful Linux storage check.

## Documentation

- [Technical documentation in English](doc/udb_technical_en.md)
- [Documentación técnica en español](doc/udb_technical_es.md)
- [README en español](README_ES.md)

### Host privacy and custom vhosts

UDB uses the derived `.virtual` host as the base cloak (`+x`, without `+t`), not as a removable vhost. Explicit `N::vhost`, `I::host` and oper hosts are overlays (`+xt`); `-t` returns to the protected base. A local user can restore their current `N::vhost` with `+t` only while authenticated by UDB, with `+r`, valid password/access state and no suspend/forbid. External `+r` alone is insufficient. Native host-change restrictions and flood limits still apply. A user may deliberately remove their own `+x` with `MODE` or `UMODE2`, exposing their real host; `+x` restores the retained UDB base, not the native cloak or N vhost. UnrealIRCd's native authorization controls changes by other actors, including services; UDB adds no `-x` restriction. Refreshing the base (including during reload) preserves the current `x` state; materializing a custom profile vhost still enables `+xt`.

Disconnect never changes the chosen host visibility: cloaked users remain cloaked, while voluntary `-x` remains explicit disclosure. Realhost/IP remain available internally for matching and authorized diagnostics. If the derivation key/suffix disappears, existing users retain their protected base; new users use a validated native cloak or are rejected if none is safe. Base hostnames are synchronized as origin-owned early client ModData, without keys or a DB protocol change.

UDB can be reloaded but cannot be hot-unloaded. Upgrade every participating IRCd. When replacing the installed module, prefer a controlled restart. These protections concern ordinary users' public host display, not trusted server transport or authorized realhost/IP diagnostics.
