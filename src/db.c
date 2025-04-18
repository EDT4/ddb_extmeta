#include <deadbeef/deadbeef.h>
#include <stdlib.h>
#include <string.h>
#include <sqlite3.h>
#include "db.h"
//#include "dynarray.h"

int db_init(ext_db* edb){
	edb->db                    = NULL;
	edb->id_fetch_stmt         = NULL;
	edb->fetch_stmt            = NULL;
	edb->rating_insert_stmt    = NULL;
	edb->rating_update_stmt    = NULL;
	edb->plays_insert_stmt     = NULL;
	edb->playsdata_insert_stmt = NULL;

	//Connect to database.
	if(sqlite3_open("extmeta.sqlite",&edb->db) != SQLITE_OK){ //TODO: Path to config ~/.config/deadbeef. dbconfdir from deadbeef/common.h? deadbeef->get_system_dir(DDB_SYS_DIR_CONFIG)?
		fprintf(stderr,"Error opening database: %s\n",sqlite3_errmsg(edb->db));
		return 1;
	}

	//Create structure if it does not exist.
	if(sqlite3_exec(edb->db,
		#include "../out/structure.sql"
		//TODO: Playlist add/removal date
	,0,0,NULL) != SQLITE_OK){
		fprintf(stderr,"Error creating database: %s\n",sqlite3_errmsg(edb->db));
		return 1;
	}

	//Query the columns that will be used as metadata (for extensibility if there is an existing structure).
	/*
	sqlite3_stmt *columns_stmt = NULL;
	if(sqlite3_prepare_v2(edb->db,"SELECT path FROM pragma_table_info('Metadata') WHERE cid > 0",-1,&columns_stmt,NULL) == SQLITE_OK){
		column_names = dynarray_alloc(sizeof(string*),10);
		if(!column_names){
			fprintf(stderr,"Error allocating space for columns\n");
			return 1;
		}
		int ret;
		while((ret = sqlite3_step(columns_stmt)) == SQLITE_ROW){
			string **column_name = dynarray_postpend(&column_names,sizeof(string*));
			*column_name = string_alloc(sqlite3_column_bytes(columns_stmt,0));
			memcpy((*column_name)->data,sqlite3_column_text(columns_stmt,0),(*column_name)->len);
		}
		if(ret != SQLITE_DONE){
			fprintf(stderr,"Error when stepping columns (%i).\n",ret);
		}
	}else{
		fprintf(stderr,"Error fetching columns: %s\n",sqlite3_errmsg(edb->db));
		return 1;
	}
	sqlite3_finalize(columns_stmt); //No-op if NULL.
	*/

	//Prepare the query statements.
	//TODO: INSERT INTO Play("path","sub") VALUES(?,?) ON CONFLICT DO UPDATE SET count=count+1;
	if(sqlite3_prepare_v3(edb->db,"SELECT \"id\",\"rating\",\"play_count\",\"play_duration\",\"skip_count\" FROM \"Metadata\" WHERE \"path\" = ? AND \"sub\" = ?",-1,SQLITE_PREPARE_PERSISTENT,&edb->fetch_stmt           ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"SELECT        \"rating\",\"play_count\",\"play_duration\",\"skip_count\" FROM \"Metadata\" WHERE \"id\" = ?"                  ,-1,SQLITE_PREPARE_PERSISTENT,&edb->id_fetch_stmt        ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"INSERT INTO \"Metadata\" (\"rating\",\"path\",\"sub\") VALUES (?,?,?)"                                                        ,-1,SQLITE_PREPARE_PERSISTENT,&edb->rating_insert_stmt   ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"UPDATE \"Metadata\" SET \"rating\" = ? WHERE \"id\" = ?"                                                                      ,-1,SQLITE_PREPARE_PERSISTENT,&edb->rating_update_stmt   ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"INSERT INTO \"Plays\"    (\"duration\",\"ratio\") VALUES (?,?)"                                                               ,-1,SQLITE_PREPARE_PERSISTENT,&edb->plays_insert_stmt    ,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(edb->db,"INSERT INTO \"PlaysData\"(\"duration\",\"ratio\") VALUES (?,?)"                                                               ,-1,SQLITE_PREPARE_PERSISTENT,&edb->playsdata_insert_stmt,NULL) != SQLITE_OK
	){ //TOOD: Consider having one table of play/skip dates together with a column of the duration of that play. When inserted, increment either play count or skip count in another table (cache of COUNT(*)) depending on the ratio between play duration and skip duration.
		//In this case, rating_*_stmt becomes NULL.
		fprintf(stderr,"Error preparing statement for database: %s\n",sqlite3_errmsg(edb->db));
		return 1;
	}

	return 0;
}

void db_finish(ext_db* edb){
	/*if(column_names){
		for(size_t i=0; i<column_names->len; i+=1){
			free(*(string**)dynarray_index(column_names,sizeof(string*),i));
		}
		free(column_names); //No-op if NULL.
	}*/
	 //No-ops if NULL.
	sqlite3_finalize(edb->id_fetch_stmt);
	sqlite3_finalize(edb->fetch_stmt);
	sqlite3_finalize(edb->rating_insert_stmt);
	sqlite3_finalize(edb->rating_update_stmt);
	sqlite3_finalize(edb->plays_insert_stmt);
	sqlite3_finalize(edb->playsdata_insert_stmt);

	sqlite3_close(edb->db); //db should always be closed even if an error occurred. NULL db is no-op.
}

/**
 * Set (upload?) the rating of the given playlist item in the database.
 * @param  item
 * @param  rating
 * @return 0 if successful.
 */
int db_push_item_tags(ext_db* edb,DB_functions_t *deadbeef,ddb_playItem_t *item,int rating){ //TODO: Why not get rating from the item? May have to reorder on_single after update_duplicates instead.
	const char *id = deadbeef->pl_find_meta(item,":EXTMETAID");
	sqlite3_stmt *stmt;
	if(id){
		stmt = edb->rating_update_stmt;
		sqlite3_bind_text(stmt,2,id,strlen(id),SQLITE_STATIC);
	}else{
		const char *uri = deadbeef->pl_find_meta(item,":URI");
		if(!uri){fprintf(stderr,"Error finding URI on item.");return 1;}
		const char *subtrack = deadbeef->pl_find_meta(item,":TRACKNUM");
		if(!subtrack){fprintf(stderr,"Error finding subtrack on item.");return 1;}

		stmt = edb->rating_insert_stmt;
		sqlite3_bind_text(stmt,2,uri,strlen(uri),SQLITE_STATIC);
		sqlite3_bind_text(stmt,3,subtrack,strlen(subtrack),SQLITE_STATIC);
	}
	sqlite3_bind_int(stmt,1,rating);

	int ret = sqlite3_step(stmt);
	switch(ret){
		case SQLITE_DONE:
			break;
		default:
			fprintf(stderr,"Error when stepping update (%i): %s\n",ret,sqlite3_errmsg(edb->db));
	}
	sqlite3_reset(stmt);
	return 0;
}

//TODO: Almost the smae as `db_push_item_tags`. Generalise.
int db_push_item_play(ext_db* edb,DB_functions_t *deadbeef,ddb_playItem_t *item,int play_duration){
	const char *duration = deadbeef->pl_find_meta(item,":DURATION");
	if(!duration){fprintf(stderr,"Error finding duration on item.");return 1;}

	const char *id = deadbeef->pl_find_meta(item,":EXTMETAID");
	sqlite3_stmt *stmt;
	if(id){
		stmt = edb->plays_insert_stmt;
		sqlite3_bind_text(stmt,2,id,strlen(id),SQLITE_STATIC);
	}else{
		const char *uri = deadbeef->pl_find_meta(item,":URI");
		if(!uri){fprintf(stderr,"Error finding URI on item.");return 1;}
		const char *subtrack = deadbeef->pl_find_meta(item,":TRACKNUM");
		if(!subtrack){fprintf(stderr,"Error finding subtrack on item.");return 1;}

		stmt = edb->playsdata_insert_stmt;
		sqlite3_bind_text(stmt,2,uri,strlen(uri),SQLITE_STATIC);
		sqlite3_bind_text(stmt,3,subtrack,strlen(subtrack),SQLITE_STATIC);
	}
	sqlite3_bind_int(stmt,1,play_duration);
	sqlite3_bind_double(stmt,2,((double)play_duration)/(double)atoi(duration));

	int ret = sqlite3_step(stmt);
	switch(ret){
		case SQLITE_DONE:
			break;
		default:
			fprintf(stderr,"Error when stepping play (%i): %s\n",ret,sqlite3_errmsg(edb->db));
	}
	sqlite3_reset(stmt);
	return 0;
}

/**
 * Updates the rating of the given playlist item by fetching it from the database.
 * Must be used inside of explicit pl_lock/unlock block.
 * @param  item
 * @return 0 if successful.
 */
int db_fetch_item_tags(ext_db* edb,DB_functions_t *deadbeef,ddb_playItem_t *item){
	const char *id = deadbeef->pl_find_meta(item,":EXTMETAID");
	if(id){
		sqlite3_bind_text(edb->id_fetch_stmt,1,id,strlen(id),SQLITE_STATIC);

		int ret = sqlite3_step(edb->id_fetch_stmt);
		switch(ret){
			case SQLITE_ROW: //There is a result.
				deadbeef->pl_set_meta_int(item,":rating"       ,sqlite3_column_int(edb->id_fetch_stmt,0));
				deadbeef->pl_set_meta_int(item,":play_count"   ,sqlite3_column_int(edb->id_fetch_stmt,1));
				deadbeef->pl_set_meta_int(item,":play_duration",sqlite3_column_int(edb->id_fetch_stmt,2));
				deadbeef->pl_set_meta_int(item,":skip_count"   ,sqlite3_column_int(edb->id_fetch_stmt,3));
				break;
			case SQLITE_DONE: //There are no results.
				deadbeef->pl_delete_meta(item,":EXTMETAID");
				deadbeef->pl_delete_meta(item,":rating");
				deadbeef->pl_delete_meta(item,":play_count");
				deadbeef->pl_delete_meta(item,":play_duration");
				deadbeef->pl_delete_meta(item,":skip_count");
				break;
			default: //Some kind of error.
				fprintf(stderr,"Error when stepping fetch (%i) for #%s: %s\n",ret,id,sqlite3_errmsg(edb->db));
		}
		sqlite3_reset(edb->id_fetch_stmt);
	}else{
		const char *uri = deadbeef->pl_find_meta(item,":URI");
		if(!uri){fprintf(stderr,"Error finding URI on item.");return 1;}
		const char *subtrack = deadbeef->pl_find_meta(item,":TRACKNUM");
		if(!subtrack){fprintf(stderr,"Error finding subtrack on item.");return 1;}

		sqlite3_bind_text(edb->fetch_stmt,1,uri,strlen(uri),SQLITE_STATIC);
		sqlite3_bind_int(edb->fetch_stmt,2,atoi(subtrack));

		int ret = sqlite3_step(edb->fetch_stmt);
		switch(ret){
			case SQLITE_ROW: //There is a result.
				deadbeef->pl_set_meta_int(item,":EXTMETAID"    ,sqlite3_column_int(edb->fetch_stmt,0));
				deadbeef->pl_set_meta_int(item,":rating"       ,sqlite3_column_int(edb->fetch_stmt,1));
				deadbeef->pl_set_meta_int(item,":play_count"   ,sqlite3_column_int(edb->fetch_stmt,2));
				deadbeef->pl_set_meta_int(item,":play_duration",sqlite3_column_int(edb->fetch_stmt,3));
				deadbeef->pl_set_meta_int(item,":skip_count"   ,sqlite3_column_int(edb->fetch_stmt,4));
				break;
			case SQLITE_DONE: //There are no results.
				deadbeef->pl_delete_meta(item,":EXTMETAID");
				deadbeef->pl_delete_meta(item,":rating");
				deadbeef->pl_delete_meta(item,":play_count");
				deadbeef->pl_delete_meta(item,":play_duration");
				deadbeef->pl_delete_meta(item,":skip_count");
				break;
			default: //Some kind of error.
				fprintf(stderr,"Error when stepping fetch (%i) for %s: %s\n",ret,uri,sqlite3_errmsg(edb->db));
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
int db_fetch_playlist_items_tags(ext_db* edb,DB_functions_t *deadbeef,ddb_playlist_t *plt){
	int out = 0;
	ddb_playItem_t **items;
	size_t item_count = deadbeef->plt_get_items(plt,&items);
	if(items){
		for(size_t j=0; j<item_count; j++){
			//TODO: Performance? Is it possible to bulk-select? Would it be better to create one large query? Either an unprepared one or by inserting a temporary table with the keys and selecting from that?
			//See https://sqlite.org/carray.html and https://stackoverflow.com/questions/4788724/sqlite-bind-list-of-values-to-where-col-in-prm
			out = db_fetch_item_tags(edb,deadbeef,items[j]);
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
