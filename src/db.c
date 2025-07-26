#include <deadbeef/deadbeef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sqlite3.h>
#include "db.h"
//#include "dynarray.h"
#include "main.h"
#include "rating.h"

#define MOD_INSERT 0
#define MOD_UPDATE 1
/**
 * A mod statement modifies (inserts or updates) an item depending on if the item in a playlist has an id.
 * Parameters in a mod statement based on file path and subtrack (insert):
 * - 1: file path
 * - 2: subtrack
 * Parameters in a mod statement based on id (update):
 * - 1: id
 * @return The statement selected from `mod_stmts`.
 */
sqlite3_stmt* db_item_mod_stmt(sqlite3_stmt *mod_stmts[2],ddb_playItem_t *item){
	const char *id = deadbeef->pl_find_meta(item,":EXTMETAID");
	sqlite3_stmt *stmt;

	if(id){ //Having an id means that it is in the database, has been fetched before and one can simply update.
		stmt = mod_stmts[MOD_UPDATE];
		sqlite3_bind_text(stmt,1,id,strlen(id),SQLITE_STATIC);
	}else{ //Not having an id means that the id is not in the database, so insert instead.
		const char *uri = deadbeef->pl_find_meta(item,":URI");
		if(!uri){ERROR("Error finding URI on item.");return NULL;}
		const char *subtrack = deadbeef->pl_find_meta(item,":TRACKNUM");

		stmt = mod_stmts[MOD_INSERT];
		sqlite3_bind_text(stmt,1,uri,strlen(uri),SQLITE_STATIC);
		sqlite3_bind_int(stmt,2,subtrack? atoi(subtrack):0);
	}

	return stmt;
}

int db_init(ext_db* edb,const char *sqlite_filepath){
	edb->db             = NULL;
	edb->id_fetch_stmt  = NULL;
	edb->fetch_stmt     = NULL;
	edb->rating_mod_stmt[MOD_INSERT] = NULL;
	edb->rating_delete_stmt          = NULL;
	edb->rating_mod_stmt[MOD_UPDATE] = NULL;
	edb->plays_mod_stmt[MOD_INSERT]  = NULL;
	edb->plays_mod_stmt[MOD_UPDATE]  = NULL;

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
	if(sqlite3_prepare_v3(edb->db,"SELECT \"id\",\"rating\",\"play_count\",\"play_duration\",\"skip_count\",\"first_played\",\"last_played\" FROM \"Metadata\" WHERE \"path\" = ? AND \"sub\" = ?",-1,SQLITE_PREPARE_PERSISTENT,&edb->fetch_stmt                 ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"SELECT        \"rating\",\"play_count\",\"play_duration\",\"skip_count\",\"first_played\",\"last_played\" FROM \"Metadata\" WHERE \"id\" = ?"                  ,-1,SQLITE_PREPARE_PERSISTENT,&edb->id_fetch_stmt              ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"INSERT INTO \"Metadata\" (\"rating\",\"path\",\"sub\") VALUES (?3,?1,?2)"                                                                                      ,-1,SQLITE_PREPARE_PERSISTENT,&edb->rating_mod_stmt[MOD_INSERT],NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"UPDATE \"Metadata\" SET \"rating\" = ?3 WHERE \"id\" = ?1"                                                                                                     ,-1,SQLITE_PREPARE_PERSISTENT,&edb->rating_mod_stmt[MOD_UPDATE],NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"DELETE FROM \"Rating\" WHERE \"id\" = ?1"                                                                                                                      ,-1,SQLITE_PREPARE_PERSISTENT,&edb->rating_delete_stmt         ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"INSERT INTO \"PlaysData\"(\"duration\",\"ratio\",\"path\",\"sub\") VALUES (?3,?4,?1,?2)"                                                                       ,-1,SQLITE_PREPARE_PERSISTENT,&edb->plays_mod_stmt[MOD_INSERT] ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"INSERT INTO \"Plays\"    (\"duration\",\"ratio\",\"id\") VALUES (?3,?4,?1)"                                                                                    ,-1,SQLITE_PREPARE_PERSISTENT,&edb->plays_mod_stmt[MOD_UPDATE] ,NULL) != SQLITE_OK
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
	sqlite3_finalize(edb->rating_mod_stmt[MOD_INSERT]);
	sqlite3_finalize(edb->rating_mod_stmt[MOD_UPDATE]);
	sqlite3_finalize(edb->rating_delete_stmt);
	sqlite3_finalize(edb->plays_mod_stmt[MOD_INSERT]);
	sqlite3_finalize(edb->plays_mod_stmt[MOD_UPDATE]);

	sqlite3_close(edb->db); //db should always be closed even if an error occurred. NULL db is no-op.
}

/**
 * Set (upload?) the rating of the given playlist item in the database.
 * Must be used inside of an explicit pl_lock/unlock block.
 * It will also set the id if it is not set yet.
 * @param  item
 * @param  rating
 * @return 0 if successful.
 */
int db_push_item_rating(ext_db* edb,ddb_playItem_t *item,int rating){ //TODO: Why not get rating from the item? May have to reorder on_single after update_duplicates instead.
	sqlite3_stmt *stmt = db_item_mod_stmt(edb->rating_mod_stmt,item);
	if(!stmt){return 1;}
	sqlite3_bind_int(stmt,3,rating);

	int ret = sqlite3_step(stmt);
	switch(ret){
		case SQLITE_DONE: break;
		default: ERROR("Error when stepping rating (%i): %s\n",ret,sqlite3_errmsg(edb->db));
	}

	sqlite3_reset(stmt);

	return 0;
}

/**
 * Removes the rating of the given playlist item in the database.
 * Must be used inside of an explicit pl_lock/unlock block.
 * @param  item
 * @return 0 if successful.
 */
int db_remove_item_rating(ext_db* edb,ddb_playItem_t *item){
	sqlite3_stmt *stmt = edb->rating_delete_stmt;
	const char *id = deadbeef->pl_find_meta(item,":EXTMETAID");
	if(!id){return 1;} //Not having an id means that it is not in the database, so there is no rating.

	sqlite3_bind_text(stmt,1,id,strlen(id),SQLITE_STATIC);
	int ret = sqlite3_step(stmt);
	switch(ret){
		case SQLITE_DONE: break;
		default: ERROR("Error when stepping rating removal (%i): %s\n",ret,sqlite3_errmsg(edb->db));
	}

	sqlite3_reset(stmt);

	return 0;
}

/**
 * Must be used inside of an explicit pl_lock/unlock block.
 */
int db_push_item_play(ext_db* edb,ddb_playItem_t *item,double play_duration){
	float duration = deadbeef->pl_get_item_duration(item);
	if(duration <= 0.0){ERROR("Duration on item is invalid: %f",duration); return 1;}

	sqlite3_stmt *stmt = db_item_mod_stmt(edb->plays_mod_stmt,item);
	if(!stmt){return 1;}
	sqlite3_bind_double(stmt,3,play_duration);
	sqlite3_bind_double(stmt,4,((double)play_duration)/(double)duration);

	int ret = sqlite3_step(stmt);
	switch(ret){
		case SQLITE_DONE: break;
		default: ERROR("Error when stepping play (%i): %s\n",ret,sqlite3_errmsg(edb->db));
	}

	sqlite3_reset(stmt);

	return 0;
}

void item_rate(ddb_playItem_t *item,int rating){
	bool rating_valid = is_rating_valid(rating);
	int rating_index = rating_valid? rating_star_index(rating) : 0;

	deadbeef->pl_replace_meta(item,":rating_stars_fixed",rating_stars_fixed[rating_index]);
	if(rating_valid){
		deadbeef->pl_set_meta_int(item,":rating",rating);
		deadbeef->pl_replace_meta(item,":rating_stars",rating_stars[rating_index]);
	}
}

void item_unrate(ddb_playItem_t *item){
	deadbeef->pl_delete_meta(item,":rating");
	deadbeef->pl_delete_meta(item,":rating_stars_fixed");
	deadbeef->pl_delete_meta(item,":rating_stars");
}

void item_tags_set(ddb_playItem_t *item,int rating,int play_count,int play_duration,int skip_count,const unsigned char *first_played,const unsigned char *last_played){
	item_rate(item,rating);
	deadbeef->pl_set_meta_int(item,":play_count"   ,play_count);
	deadbeef->pl_set_meta_int(item,":play_duration",play_duration);
	deadbeef->pl_set_meta_int(item,":skip_count"   ,skip_count);
	deadbeef->pl_replace_meta(item,":first_played" ,(const char*)first_played);
	deadbeef->pl_replace_meta(item,":last_played"  ,(const char*)last_played);
}

void item_tags_unset(ddb_playItem_t *item){
	deadbeef->pl_delete_meta(item,":EXTMETAID");

	item_unrate(item);
	deadbeef->pl_delete_meta(item,":play_count");
	deadbeef->pl_delete_meta(item,":play_duration");
	deadbeef->pl_delete_meta(item,":skip_count");
	deadbeef->pl_delete_meta(item,":first_played");
	deadbeef->pl_delete_meta(item,":last_played");
}

/**
 * Updates the rating of the given playlist item by fetching it from the database.
 * Must be used inside of an explicit pl_lock/unlock block.
 * @param  item
 * @return 0 if successful.
 */
int db_fetch_item_tags(ext_db* edb,ddb_playItem_t *item){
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
 * Updates the rating of all the tracks in the given playlist by fetching them from the database.
 * Must be used inside of explicit pl_lock/unlock block.
 * @param  plt
 * @return 0 if successful.
 */
int db_fetch_playlist_items_tags(ext_db* edb,ddb_playlist_t *plt){
	int out = 0;
	ddb_playItem_t **items;
	size_t item_count = deadbeef->plt_get_items(plt,&items);
	if(items){
		for(size_t j=0; j<item_count; j++){
			//TODO: Performance? Is it possible to bulk-select? Would it be better to create one large query? Either an unprepared one or by inserting a temporary table with the keys and selecting from that?
			//See https://sqlite.org/carray.html and https://stackoverflow.com/questions/4788724/sqlite-bind-list-of-values-to-where-col-in-prm
			out = db_fetch_item_tags(edb,items[j]);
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
