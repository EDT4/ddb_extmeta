#include <deadbeef/deadbeef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sqlite3.h>
#include "db.h"
#include "main.h"
#include "rating.h"
#include "play.h"

sqlite3_stmt* db_item_mod_stmt(sqlite3_stmt *mod_stmts[2],ddb_playItem_t *item){
	const char *id = deadbeef->pl_find_meta(item,":EXTMETAID");
	sqlite3_stmt *stmt;

	if(id){ //Having an id means that it is in the database, has been fetched before and one can simply update.
		stmt = mod_stmts[DB_MOD_UPDATE];
		sqlite3_bind_text(stmt,1,id,strlen(id),SQLITE_STATIC);
	}else{ //Not having an id means that the id is not in the database, so insert instead.
		const char *uri = deadbeef->pl_find_meta(item,":URI");
		if(!uri){ERROR("Error finding URI on item.");return NULL;}
		const char *subtrack = deadbeef->pl_find_meta(item,":TRACKNUM");

		stmt = mod_stmts[DB_MOD_INSERT];
		sqlite3_bind_text(stmt,1,uri,strlen(uri),SQLITE_STATIC);
		sqlite3_bind_int(stmt,2,subtrack? atoi(subtrack):0);
	}

	return stmt;
}

int db_init(ext_db* edb,const char *sqlite_filepath){
	edb->db             = NULL;
	edb->id_fetch_stmt  = NULL;
	edb->fetch_stmt     = NULL;
	edb->rating_mod_stmt[DB_MOD_INSERT] = NULL;
	edb->rating_delete_stmt          = NULL;
	edb->rating_mod_stmt[DB_MOD_UPDATE] = NULL;
	edb->plays_mod_stmt[DB_MOD_INSERT]  = NULL;
	edb->plays_mod_stmt[DB_MOD_UPDATE]  = NULL;

	//Connect to database.
	LOG("Opening database at: %s\n",sqlite_filepath);
	if(sqlite3_open(sqlite_filepath,&edb->db) != SQLITE_OK){
		ERROR("Error opening database: %s\n",sqlite3_errmsg(edb->db));
		return 1;
	}

	//Create structure if it does not exist.
	if(sqlite3_exec(edb->db,
		#include "../out/structure.sql"
	,0,0,NULL) != SQLITE_OK){
		ERROR("Error creating database: %s\n",sqlite3_errmsg(edb->db));
		return 1;
	}

	//Prepare the query statements.
	//TODO: The columns of the fetch statements should be fetched at start instead of being hardcoded here
	if(sqlite3_prepare_v3(edb->db,"SELECT \"id\",\"rating\",\"play_count\",\"play_duration\",\"skip_count\",\"first_played\",\"last_played\" FROM \"Metadata\" WHERE \"path\" = ? AND \"sub\" = ?",-1,SQLITE_PREPARE_PERSISTENT,&edb->fetch_stmt                    ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"SELECT        \"rating\",\"play_count\",\"play_duration\",\"skip_count\",\"first_played\",\"last_played\" FROM \"Metadata\" WHERE \"id\" = ?"                  ,-1,SQLITE_PREPARE_PERSISTENT,&edb->id_fetch_stmt                 ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"INSERT INTO \"Metadata\" (\"rating\",\"path\",\"sub\") VALUES (?3,?1,?2)"                                                                                      ,-1,SQLITE_PREPARE_PERSISTENT,&edb->rating_mod_stmt[DB_MOD_INSERT],NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"UPDATE \"Metadata\" SET \"rating\" = ?3 WHERE \"id\" = ?1"                                                                                                     ,-1,SQLITE_PREPARE_PERSISTENT,&edb->rating_mod_stmt[DB_MOD_UPDATE],NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"DELETE FROM \"Rating\" WHERE \"id\" = ?1"                                                                                                                      ,-1,SQLITE_PREPARE_PERSISTENT,&edb->rating_delete_stmt            ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"INSERT INTO \"PlaysData\"(\"duration\",\"ratio\",\"path\",\"sub\") VALUES (?3,?4,?1,?2)"                                                                       ,-1,SQLITE_PREPARE_PERSISTENT,&edb->plays_mod_stmt[DB_MOD_INSERT] ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"INSERT INTO \"Plays\"    (\"duration\",\"ratio\",\"id\") VALUES (?3,?4,?1)"                                                                                    ,-1,SQLITE_PREPARE_PERSISTENT,&edb->plays_mod_stmt[DB_MOD_UPDATE] ,NULL) != SQLITE_OK
	){
		//In this case, rating_*_stmt becomes NULL.
		ERROR("Error preparing statement for database: %s\n",sqlite3_errmsg(edb->db));
		return 1;
	}

	return 0;
}

void db_finish(ext_db* edb){
	//No-ops if NULL.
	sqlite3_finalize(edb->id_fetch_stmt);
	sqlite3_finalize(edb->fetch_stmt);
	sqlite3_finalize(edb->rating_mod_stmt[DB_MOD_INSERT]);
	sqlite3_finalize(edb->rating_mod_stmt[DB_MOD_UPDATE]);
	sqlite3_finalize(edb->rating_delete_stmt);
	sqlite3_finalize(edb->plays_mod_stmt[DB_MOD_INSERT]);
	sqlite3_finalize(edb->plays_mod_stmt[DB_MOD_UPDATE]);

	sqlite3_close(edb->db); //db should always be closed even if an error occurred. NULL db is no-op.
}

void item_tags_set(ddb_playItem_t *item,int rating,int play_count,int play_duration,int skip_count,const unsigned char *first_played,const unsigned char *last_played){
	item_rating_set(item,rating);
	item_play_set(item,play_count,play_duration,skip_count,first_played,last_played);
}

void item_tags_unset(ddb_playItem_t *item){
	deadbeef->pl_delete_meta(item,":EXTMETAID");
	item_rating_unset(item);
	item_play_unset(item);
}

/**
 * Updates the rating of the given playlist item by fetching it from the database.
 * Must be used inside of an explicit pl_lock/unlock block.
 * @param  item
 * @return 0 if successful.
 */
int db_item_meta_fetch(ext_db* edb,ddb_playItem_t *item){
	const char *id = deadbeef->pl_find_meta(item,":EXTMETAID");
	if(id){
		sqlite3_bind_text(edb->id_fetch_stmt,1,id,strlen(id),SQLITE_STATIC);

		int ret = sqlite3_step(edb->id_fetch_stmt);
		switch(ret){
			case SQLITE_ROW: //There is a result.
				item_tags_set(
					item,
					sqlite3_column_type(edb->id_fetch_stmt,0) != SQLITE_NULL? sqlite3_column_int(edb->id_fetch_stmt,0) : RATING_INVALID,
					sqlite3_column_int(edb->id_fetch_stmt,1),
					sqlite3_column_int(edb->id_fetch_stmt,2),
					sqlite3_column_int(edb->id_fetch_stmt,3),
					sqlite3_column_text(edb->id_fetch_stmt,4),
					sqlite3_column_text(edb->id_fetch_stmt,5)
				);
				break;
			case SQLITE_DONE: //There are no results.
				item_tags_unset(item);
				break;
			default: //Some kind of error.
				ERROR("Error when stepping fetch (%i) for #%s: %s\n",ret,id,sqlite3_errmsg(edb->db));
		}
		sqlite3_reset(edb->id_fetch_stmt);
	}else{
		const char *uri = deadbeef->pl_find_meta(item,":URI");
		if(!uri){ERROR("Error finding URI on item.");return 1;}
		const char *subtrack = deadbeef->pl_find_meta(item,":TRACKNUM");

		sqlite3_bind_text(edb->fetch_stmt,1,uri,strlen(uri),SQLITE_STATIC);
		sqlite3_bind_int(edb->fetch_stmt,2,subtrack? atoi(subtrack):0);

		int ret = sqlite3_step(edb->fetch_stmt);
		switch(ret){
			case SQLITE_ROW: //There is a result.
				deadbeef->pl_set_meta_int(item,":EXTMETAID",sqlite3_column_int(edb->fetch_stmt,0));
				item_tags_set(
					item,
					sqlite3_column_type(edb->id_fetch_stmt,1) != SQLITE_NULL? sqlite3_column_int(edb->id_fetch_stmt,1) : RATING_INVALID,
					sqlite3_column_int(edb->fetch_stmt,2),
					sqlite3_column_int(edb->fetch_stmt,3),
					sqlite3_column_int(edb->fetch_stmt,4),
					sqlite3_column_text(edb->fetch_stmt,5),
					sqlite3_column_text(edb->fetch_stmt,6)
				);
				break;
			case SQLITE_DONE: //There are no results.
				item_tags_unset(item);
				break;
			default: //Some kind of error.
				ERROR("Error when stepping fetch (%i) for %s: %s\n",ret,uri,sqlite3_errmsg(edb->db));
		}
		sqlite3_reset(edb->fetch_stmt);
	}

	return 0;
}

/**
 * Updates the metadata of all the tracks in the given playlist by fetching them from the database.
 * Must be used inside of explicit pl_lock/unlock block.
 * @param  plt
 * @return 0 if successful.
 */
int db_playlist_items_meta_fetch(ext_db* edb,ddb_playlist_t *plt){
	int out = 0;
	ddb_playItem_t **items;
	size_t item_count = deadbeef->plt_get_items(plt,&items);
	if(items){
		for(size_t j=0; j<item_count; j++){
			//TODO: Performance? Is it possible to bulk-select? Would it be better to create one large query? Either an unprepared one or by inserting a temporary table with the keys and selecting from that?
			//See https://sqlite.org/carray.html and https://stackoverflow.com/questions/4788724/sqlite-bind-list-of-values-to-where-col-in-prm
			out = db_item_meta_fetch(edb,items[j]);
			deadbeef->pl_item_unref(items[j]);
			if(out) continue;
		}
		if(item_count > 0) free(items);
	}
	return out;
}

void db_transaction_begin(ext_db* edb){
	sqlite3_exec(edb->db,"BEGIN",0,0,0);
}

void db_transaction_commit(ext_db* edb){
	sqlite3_exec(edb->db,"COMMIT",0,0,0);
}
