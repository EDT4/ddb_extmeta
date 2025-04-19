#ifndef __DDB_EXTMETA_MAIN_H
#define __DDB_EXTMETA_MAIN_H

#include <deadbeef/deadbeef.h>

#define LOG(...)   { deadbeef->log_detailed(&plugin.plugin,DDB_LOG_LAYER_INFO   ,__VA_ARGS__); }
#define ERROR(...) { deadbeef->log_detailed(&plugin.plugin,DDB_LOG_LAYER_DEFAULT,__VA_ARGS__); }

extern DB_functions_t *deadbeef;
extern DB_misc_t plugin;
extern ext_db edb;

int action_on_items(DB_plugin_action_t *action,ddb_action_context_t ctx,void(*on_single)(ddb_playItem_t*,void*),void(*on_every)(ddb_playItem_t*,void*),void* user_data);

#endif
