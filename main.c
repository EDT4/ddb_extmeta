#include <deadbeef/deadbeef.h>
#include <sqlite3.h>
#include <string.h>
#include <stdlib.h>
#include "dynarray.h"

static DB_functions_t *deadbeef;
static DB_misc_t plugin;

static int fileadded_listener_id = 0; //A valid id is positive as seen by playlist.c/listen_file_added.
static sqlite3 *db = NULL;
static sqlite3_stmt *rating_get_stmt = NULL;
static sqlite3_stmt *rating_set_stmt = NULL;
//static dynarray *column_names = NULL;

int update_track_tags(ddb_playItem_t *item,int rating){
	const char *uri = deadbeef->pl_find_meta(item,":URI");
	if(!uri){
		fprintf(stderr,"Error finding URI on track.");
		return 1;
	}
	sqlite3_bind_text(rating_set_stmt,1,uri,strlen(uri),SQLITE_STATIC);
	sqlite3_bind_int(rating_set_stmt,2,rating);
	int ret = sqlite3_step(rating_set_stmt);
	switch(ret){
		case SQLITE_DONE:
			break;
		default:
			fprintf(stderr,"Error when stepping update (%i): %s\n",ret,uri);
	}
	sqlite3_reset(rating_set_stmt);
	return 0;
}

int fetch_track_tags(ddb_playItem_t *item){
	const char *uri = deadbeef->pl_find_meta(item,":URI");
	if(!uri){
		fprintf(stderr,"Error finding URI on track.");
		return 1;
	}
	sqlite3_bind_text(rating_get_stmt,1,uri,strlen(uri),SQLITE_STATIC);
	int ret = sqlite3_step(rating_get_stmt);
	switch(ret){
		case SQLITE_ROW:
			deadbeef->pl_set_meta_int(item,":rating",sqlite3_column_int(rating_get_stmt,0));
			break;
		case SQLITE_DONE:
			deadbeef->pl_delete_meta(item,":rating");
			break;
		default:
			fprintf(stderr,"Error when stepping fetch (%i): %s\n",ret,uri);
	}
	sqlite3_reset(rating_get_stmt);
	return 0;
}

int add_file_info(ddb_fileadd_data_t *data, void *user_data){
	if(data->visibility == 0){
		deadbeef->pl_lock();
		fetch_track_tags(data->track);
		deadbeef->pl_unlock();
	}
	return 0;
}

static int start(void){
	//int plt_count = deadbeef->plt_get_count();
	//for(int i=0; i<plt_count; i+=1){
	//	ddb_playlist_t *plt = deadbeef->plt_get_for_idx(i);
	//	ddb_playItem_t **items;
	//	size_t item_count = deadbeef->plt_get_items(plt,&items);
	//	for(size_t j=0; j<item_count; j++){
	//		deadbeef->pl_set_meta_int(items[j],":rating", 3);
	//	}
	//	free(items);
	//	deadbeef->plt_unref(plt);
	//}

	//Connect to database.
	if(sqlite3_open("test.sqlite",&db) != SQLITE_OK){
		fprintf(stderr,"Error opening database: %s\n",sqlite3_errmsg(db));
		return 1;
	}

	//Create structure if it does not exist.
	if(sqlite3_exec(db,"CREATE TABLE IF NOT EXISTS Metadata(name TEXT,rating INT);CREATE UNIQUE INDEX IF NOT EXISTS 'key' ON 'Metadata' ('name');",0,0,NULL) != SQLITE_OK){
		fprintf(stderr,"Error creating database: %s\n",sqlite3_errmsg(db));
		return 1;
	}

	//Query the columns that will be used as metadata (for extensibility if there is an existing structure).
	/*
	sqlite3_stmt *columns_stmt = NULL;
	if(sqlite3_prepare_v2(db,"SELECT name FROM pragma_table_info('Metadata') WHERE cid > 0",-1,&columns_stmt,NULL) == SQLITE_OK){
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
		fprintf(stderr,"Error fetching columns: %s\n",sqlite3_errmsg(db));
		return 1;
	}
	sqlite3_finalize(columns_stmt); //No-op if NULL.
	*/

	//Prepare the query statements.
	if(sqlite3_prepare_v3(db,"SELECT rating FROM Metadata WHERE name = ?",-1,SQLITE_PREPARE_PERSISTENT,&rating_get_stmt,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(db,"INSERT OR REPLACE INTO Metadata VALUES (?,?)",-1,SQLITE_PREPARE_PERSISTENT,&rating_set_stmt,NULL) != SQLITE_OK
	){
		//In this case, rating_get_stmt becomes NULL.
		fprintf(stderr,"Error preparing statement for database: %s\n",sqlite3_errmsg(db));
		return 1;
	}

	fileadded_listener_id = deadbeef->listen_file_added(add_file_info,NULL);
	return 0;
}

static int stop(void){
	/*if(column_names){
		for(size_t i=0; i<column_names->len; i+=1){
			free(*(string**)dynarray_index(column_names,sizeof(string*),i));
		}
		free(column_names); //No-op if NULL.
	}*/
	if(fileadded_listener_id) deadbeef->unlisten_file_added(fileadded_listener_id); //Valid id is positive.
	sqlite3_finalize(rating_get_stmt); //No-op if NULL.
	sqlite3_close(db); //db should always be closed even if an error occurred. NULL db is no-op.
	return 0;
}

static int message(uint32_t id, uintptr_t ctx, uint32_t p1, uint32_t p2){
	switch(id){
		case DB_EV_PLAYLISTSWITCHED:{
			ddb_playlist_t *plt = deadbeef->plt_get_curr();
			if(plt){
				deadbeef->pl_lock();
				ddb_playItem_t **items;
				size_t item_count = deadbeef->plt_get_items(plt,&items);
				if(items){
					for(size_t j=0; j<item_count; j++){
						fetch_track_tags(items[j]); //TODO: Performance
						deadbeef->pl_item_unref(items[j]);
					}
					if(item_count > 0) free(items);
				}
				deadbeef->plt_unref(plt);
				deadbeef->pl_unlock();
				deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0);
			}
			}break;
	}
	return 0;
}

static int action_rate(DB_plugin_action_t *action,ddb_action_context_t ctx,int rating){
	switch(ctx){
		case DDB_ACTION_CTX_NOWPLAYING:{
			DB_playItem_t *item = deadbeef->streamer_get_playing_track();
			deadbeef->pl_set_meta_int(item,":rating",rating);
			deadbeef->pl_item_unref(item);
			deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0);
			update_track_tags(item,rating);
			}break;
		default: break;
	}
	return 0;
}

static int action_remove_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,0);}
static DB_plugin_action_t action_remove = {
	.title = "External metadata/Unrate",
	.name = "extmeta_unrate",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_remove_callback,
	.next = NULL
};

static int action_rate5_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,5);}
static DB_plugin_action_t action_rate5 = {
	.title = "External metadata/Rate 5 ★★★★★",
	.name = "extmeta_rate5",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate5_callback,
	.next = &action_remove
};

static int action_rate4_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,4);}
static DB_plugin_action_t action_rate4 = {
	.title = "External metadata/Rate 4 ★★★★☆",
	.name = "extmeta_rate4",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate4_callback,
	.next = &action_rate5
};

static int action_rate3_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,3);}
static DB_plugin_action_t action_rate3 = {
	.title = "External metadata/Rate 3 ★★★☆☆",
	.name = "extmeta_rate3",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate3_callback,
	.next = &action_rate4
};

static int action_rate2_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,2);}
static DB_plugin_action_t action_rate2 = {
	.title = "External metadata/Rate 2 ★★☆☆☆",
	.name = "extmeta_rate2",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate2_callback,
	.next = &action_rate3
};

static int action_rate1_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,1);}
static DB_plugin_action_t action_rate1 = {
	.title = "External metadata/Rate 1 ★☆☆☆☆",
	.name = "extmeta_rate1",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate1_callback,
	.next = &action_rate2
};

static int action_rate0_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,0);}
static DB_plugin_action_t action_rate0 = {
	.title = "External metadata/Rate 0 ☆☆☆☆☆",
	.name = "extmeta_rate0",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate0_callback,
	.next = &action_rate1
};

static DB_plugin_action_t *get_actions(DB_playItem_t *it){
	return &action_rate0;
}

static DB_misc_t plugin = {
	.plugin.api_vmajor = DB_API_VERSION_MAJOR,
	.plugin.api_vminor = DB_API_VERSION_MINOR,
	.plugin.version_major = 1,
	.plugin.version_minor = 0,
	.plugin.type = DB_PLUGIN_MISC,
	.plugin.name = "extmeta",
	.plugin.descr = "Stores metadata externally.",
	.plugin.copyright = "For private use with no guarantees. Author: E.",
	.plugin.website = "",
	.plugin.start = start,
	.plugin.stop = stop,
	.plugin.message = message,
	.plugin.get_actions = get_actions,
};

DB_plugin_t *ddb_extmeta_load(DB_functions_t *api){
	deadbeef = api;
	return DB_PLUGIN(&plugin);
}
