/*
 * UDB 4 - Unreal Database System for UnrealIRCd 6
 * Subsystem: Main Module Entry Point & Coordinator
 *
 * Author: David Abuín Fontán ('davidlig') <https://github.com/davidlig/unrealircd-udb>
 * Based on the original UDB concept by Trocotronic.
 *
 * License: GNU General Public License v2+
 */

#include "udb_internal.h"

ModuleHeader MOD_HEADER = {"third/udb", UDB_VERSION,
						   "UDB 4 - Unreal Database System (nick/channel/IP registration & sync)",
						   "David Abuín Fontán ('davidlig')", "unrealircd-6"};

#include "udb_storage_cache.c.inc"
#include "udb_storage_catalog.c.inc"
#include "udb_storage_codec.c.inc"
#include "udb_storage_engine.c.inc"
#include "udb_storage_fragments.c.inc"
#include "udb_storage_hash.c.inc"
#include "udb_storage_io.c.inc"
#include "udb_storage_jobs.c.inc"
#include "udb_storage_journal.c.inc"
#include "udb_storage_nodes.c.inc"
#include "udb_storage_orphans.c.inc"
#include "udb_storage_point.c.inc"
#include "udb_storage_prefix.c.inc"
#include "udb_storage_queries.c.inc"
#include "udb_storage_raw.c.inc"
#include "udb_storage_read.c.inc"
#include "udb_storage_rebuild.c.inc"
#include "udb_storage_reclaim.c.inc"
#include "udb_storage_runs.c.inc"
#include "udb_storage_sort.c.inc"
#include "udb_storage_stage_jobs.c.inc"
#include "udb_storage_stages.c.inc"
#include "udb_storage_state.c.inc"
#include "udb_storage_validate.c.inc"

#include "udb_store.c.inc"

#include "udb_config.c.inc"

#include "udb_core.c.inc"
#include "udb_native_read.c.inc"
#include "udb_native_schema.c.inc"

#include "udb_services.c.inc"

#include "udb_sync.c.inc"

#include "udb_native_effects.c.inc"
#include "udb_native_receive.c.inc"
#include "udb_native_sync.c.inc"
#include "udb_native_wire.c.inc"

#include "udb_operclasses.c.inc"

#include "udb_mutation.c.inc"

#include "udb_protocol.c.inc"

#include "udb_nicks.c.inc"

#include "udb_channels.c.inc"

#include "udb_ips.c.inc"

#include "udb_lines.c.inc"

#include "udb_query.c.inc"

#include "udb_lifecycle.c.inc"

MOD_TEST()
{
	return udb_module_test(modinfo);
}

MOD_INIT()
{
	return udb_module_init(modinfo);
}

MOD_LOAD()
{
	return udb_module_load(modinfo);
}

MOD_UNLOAD()
{
	return udb_module_unload(modinfo);
}
