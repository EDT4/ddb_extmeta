#ifndef __DDB_EXTMETA_DEADBEEF_UTIL_H
#define __DDB_EXTMETA_DEADBEEF_UTIL_H

#include <deadbeef/deadbeef.h>

DB_gui_t* deadbeef_get_gui_plugin();
int action_foreach_item(ddb_action_context_t ctx,void(*on_item)(ddb_playItem_t*,void*),void* user_data);
DB_playItem_t* action_get_item(ddb_action_context_t ctx);

#endif
