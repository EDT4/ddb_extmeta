#ifndef __DDB_EXTMETA_DB_H
#define __DDB_EXTMETA_DB_H

#include <deadbeef/deadbeef.h>
#include <sqlite3.h>

typedef struct{
	sqlite3 *db;
	sqlite3_stmt *fetch_by_id_stmt;
	sqlite3_stmt *fetch_by_path_stmt;
	sqlite3_stmt *rating_mod_stmt[2];
	sqlite3_stmt *rating_delete_stmt;
	sqlite3_stmt *plays_mod_stmt[2];
	//dynarray *column_names = NULL;
} ext_db;

/*
typedef struct{
	void* (*on_init)(ext_db* edb);
	void (*on_finish)(ext_db* edb,void* db_plugin);
} ext_db_plugin;
*/

int db_init(ext_db* edb,const char *sqlite_filepath);
void db_finish(ext_db* edb);

/**
 * Updates the metadata of the given playlist item by fetching it from the database.
 * Must be used inside of an explicit pl_lock/unlock block.
 * @param  item
 * @return 0 if successful.
 */
int db_item_meta_fetch(ext_db* edb,ddb_playItem_t *item);

/**
 * Updates the metadata of all the tracks in the given playlist by fetching them from the database.
 * Must be used inside of explicit pl_lock/unlock block.
 * @param  plt
 * @return 0 if successful.
 */
int db_playlist_items_meta_fetch(ext_db* edb,ddb_playlist_t *plt);

void db_transaction_begin(ext_db* edb);
void db_transaction_commit(ext_db* edb);

/**
 * A mod statement modifies (inserts or updates) an item depending on if the item in a playlist has an id.
 * Parameters in a mod statement based on file path and subtrack (insert):
 * - 1: file path
 * - 2: subtrack
 * Parameters in a mod statement based on id (update):
 * - 1: id
 * @return The statement selected from `mod_stmts`.
 */
sqlite3_stmt* db_item_mod_stmt(sqlite3_stmt *mod_stmts[2],ddb_playItem_t *item);
#define DB_MOD_INSERT 0
#define DB_MOD_UPDATE 1

#endif
