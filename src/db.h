#ifndef __DDB_EXTMETA_DB_H
#define __DDB_EXTMETA_DB_H

#include <deadbeef/deadbeef.h>
#include <sqlite3.h>

typedef struct{
	sqlite3 *db;
	sqlite3_stmt *id_fetch_stmt;
	sqlite3_stmt *fetch_stmt;
	sqlite3_stmt *rating_insert_stmt;
	sqlite3_stmt *rating_update_stmt;
	sqlite3_stmt *plays_insert_stmt;
	sqlite3_stmt *playsdata_insert_stmt;
	//dynarray *column_names = NULL;
} ext_db;

int db_init(ext_db* edb,const char *sqlite_filepath);
void db_finish(ext_db* edb);
int db_push_item_tags(ext_db* edb,ddb_playItem_t *item,int rating);
int db_push_item_play(ext_db* edb,ddb_playItem_t *item,double play_duration);
int db_fetch_item_tags(ext_db* edb,ddb_playItem_t *item);
int db_fetch_playlist_items_tags(ext_db* edb,ddb_playlist_t *plt);
void db_transaction_begin(ext_db* edb);
void db_transaction_commit(ext_db* edb);

#endif
