/*
 * UDB 4 - Unreal Database System for UnrealIRCd 6
 * Subsystem: Public Module Header & Constants
 *
 * Author: David Abuín Fontán ('davidlig') <https://github.com/davidlig/unrealircd-udb>
 * Based on the original UDB concept by Trocotronic.
 *
 * License: GNU General Public License v2+
 */

#ifndef UDB_H
#define UDB_H

#define UDB_VERSION "4.0.0-rc4"
#define UDB_PROTOCOL_HEL "4"

#define UDB_BLOCK_NICKS 'N'
#define UDB_BLOCK_CHANNELS 'C'
#define UDB_BLOCK_IPS 'I'
#define UDB_BLOCK_SETTINGS 'S'
#define UDB_BLOCK_LINKS 'L'
#define UDB_BLOCK_LINES 'K'

#define UDB_NUM_BLOCKS 6

#define NKEY_ACCESS "access"
#define NKEY_PASS "pass"
#define NKEY_VHOST "vhost"
#define NKEY_FORBID "forbid"
#define NKEY_SUSPEND "suspend"
#define NKEY_OPER "oper"
#define NKEY_MODES "modes" /* Profile user modes (never +o) */
#define NKEY_SNOMASKS "snomasks"
#define NKEY_SWHOIS "swhois"

#define CKEY_FOUNDER "founder"
#define CKEY_MODES "modes"
#define CKEY_TOPIC "topic"
#define CKEY_ACCESS "access"
#define CKEY_FORBID "forbid"
#define CKEY_SUSPEND "suspend"
#define CKEY_OPTIONS "options"

#define IKEY_CLONES "clones"
#define IKEY_NOLINES "nolines"
#define IKEY_HOST "host" /* Visible host overlay (never changes realhost) */

#define SKEY_CRYPT_KEY "encryption_key"
#define SKEY_SUFFIX "suffix"
#define SKEY_NICKSERV "nickserv"
#define SKEY_CHANSERV "chanserv"
#define SKEY_IPSERV "ipserv"
#define SKEY_CLONES "clones"
#define SKEY_QUIT_CLONES "quit_clones"
#define SKEY_FLOOD "flood"
#define SKEY_PROPAGATOR "propagator"

#define LKEY_OPTIONS "options"

#define KKEY_MATCH_TYPE "match-type"
#define KKEY_TARGETS "targets"
#define KKEY_ACTION "action"
#define KKEY_BAN_TIME "ban-time"
#define KKEY_EXPIRES "expires"
#define KKEY_REASON "reason"

/* Spamfilter pattern encoding: K::F::b64:<RFC 4648 base64>::... */
#define UDB_SPAMFILTER_B64_PREFIX "b64:"
#define UDB_SPAMFILTER_PATTERN_MAX 3072
#define UDB_TKL_SET_BY "UDB:managed"

#define UDB_ERR_NO_BLOCK 1
#define UDB_ERR_PARAMS 2
#define UDB_ERR_FATAL 3
#define UDB_ERR_SYNC_ACTIVE 4
#define UDB_ERR_NO_SYNC 5
#define UDB_ERR_FORBIDDEN 6

/* SHA-256 is deliberately handled by UDB, not Auth_Check(). */
#define UDB_AUTHTYPE_SHA256 1001

#define UDB_CHOPT_PROTECT_BANS 0x1
#define UDB_CHOPT_LOCK_MODES 0x2
#define UDB_CHOPT_LOCK_TOPIC 0x4
#define UDB_CHOPT_PERSISTENT 0x8
#define UDB_CHOPT_OPER_ONLY 0x10
#define UDB_CHOPT_SECURE_OPS 0x20

#define UDB_LNKOPT_DEBUG 0x1

#endif
