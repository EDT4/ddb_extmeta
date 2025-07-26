#ifndef __DDB_EXTMETA_MAIN_H
#define __DDB_EXTMETA_MAIN_H

#include <deadbeef/deadbeef.h>
#include "db.h"

#define LOG(...)   { deadbeef->log_detailed(&plugin.plugin,DDB_LOG_LAYER_INFO   ,__VA_ARGS__); }
#define ERROR(...) { deadbeef->log_detailed(&plugin.plugin,DDB_LOG_LAYER_DEFAULT,__VA_ARGS__); }

extern DB_functions_t *deadbeef;
extern DB_misc_t plugin;
extern ext_db edb;

#endif
