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

/**
 * Set (upload?) the rating of the given playlist item in the database.
 * @param  item
 * @param  rating
 * @return 0 if successful.
 */
static int update_track_tags(ddb_playItem_t *item,int rating){
	const char *uri = deadbeef->pl_find_meta(item,":URI");
	if(!uri){fprintf(stderr,"Error finding URI on track.");return 1;}
	const char *subtrack = deadbeef->pl_find_meta(item,":TRACKNUM");
	if(!subtrack){fprintf(stderr,"Error finding subtrack on track.");return 1;}

	sqlite3_bind_text(rating_set_stmt,1,uri,strlen(uri),SQLITE_STATIC);
	sqlite3_bind_text(rating_set_stmt,2,subtrack,strlen(subtrack),SQLITE_STATIC);
	sqlite3_bind_int(rating_set_stmt,3,rating);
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

/**
 * Updates the rating of the given playlist item by fetching it from the database.
 * @param  item
 * @return 0 if successful.
 */
static int fetch_track_tags(ddb_playItem_t *item){
	const char *uri = deadbeef->pl_find_meta(item,":URI");
	if(!uri){fprintf(stderr,"Error finding URI on track.");return 1;}
	const char *subtrack = deadbeef->pl_find_meta(item,":TRACKNUM");
	if(!subtrack){fprintf(stderr,"Error finding subtrack on track.");return 1;}

	sqlite3_bind_text(rating_get_stmt,1,uri,strlen(uri),SQLITE_STATIC);
	sqlite3_bind_text(rating_get_stmt,2,subtrack,strlen(subtrack),SQLITE_STATIC);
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

/**
 * Updates the rating of all the tracks in the given playlist by fetching them from the database.
 * @param  plt
 * @return 0 if successful.
 */
static int fetch_playlist_tracks_tags(ddb_playlist_t *plt){
	int out = 0;
	ddb_playItem_t **items;
	size_t item_count = deadbeef->plt_get_items(plt,&items);
	if(items){
		for(size_t j=0; j<item_count; j++){
			out = fetch_track_tags(items[j]); //TODO: Performance? Would it be better to create one large query? Either an unprepared one or by inserting a temporary table with the keys and selecting from that?
			deadbeef->pl_item_unref(items[j]);
			if(out) break;
		}
		if(item_count > 0) free(items);
	}
	return out;
}

/**
 * Handling the event where a file is added to a playlist.
 * Updates the track metadata by fetching it from the database.
 */
static int on_file_added(ddb_fileadd_data_t *data,void *user_data){
	fprintf(stderr,"Test\n");
	if(data->visibility == 0){
		deadbeef->pl_lock();
		fetch_track_tags(data->track);
		deadbeef->pl_unlock();
	}
	return 0;
}

static int start(void){
	//Connect to database.
	if(sqlite3_open("test.sqlite",&db) != SQLITE_OK){
		fprintf(stderr,"Error opening database: %s\n",sqlite3_errmsg(db));
		return 1;
	}

	//Create structure if it does not exist.
	if(sqlite3_exec(db,
		"CREATE TABLE IF NOT EXISTS \"Rating\" (\"name\" TEXT,\"track\" INT,\"rating\" INT);"
		"CREATE TABLE IF NOT EXISTS \"Play\"   (\"name\" TEXT,\"track\" INT,\"count\" INT,\"duration\" INT);"
		"CREATE TABLE IF NOT EXISTS \"Plays\"  (\"name\" TEXT,\"track\" INT,\"timestamp\" INT);"
		"CREATE TABLE IF NOT EXISTS \"Skip\"   (\"name\" TEXT,\"track\" INT,\"count\" INT);"
		"CREATE TABLE IF NOT EXISTS \"Skips\"  (\"name\" TEXT,\"track\" INT,\"timestamp\" INT);"
		"CREATE UNIQUE INDEX IF NOT EXISTS \"Rating_key\" ON \"Rating\"   (\"name\",\"track\");"
		"CREATE UNIQUE INDEX IF NOT EXISTS \"Play_key\"   ON \"Play\"     (\"name\",\"track\");"
		"CREATE UNIQUE INDEX IF NOT EXISTS \"Plays_key\"  ON \"Plays\"    (\"name\",\"track\");"
		"CREATE UNIQUE INDEX IF NOT EXISTS \"Skip_key\"   ON \"Skip\"     (\"name\",\"track\");"
		"CREATE UNIQUE INDEX IF NOT EXISTS \"Skips_key\"  ON \"Skips\"    (\"name\",\"track\");"
		"CREATE VIEW IF NOT EXISTS \"Metadata\" AS "
			"SELECT "
				"\"Rating\".\"name\"   AS \"name\","
				"\"Rating\".\"track\"  AS \"track\","
				"\"Rating\".\"rating\" AS \"rating\","
				"\"Play\".\"count\"    AS \"play_count\","
				"\"Play\".\"duration\" AS \"duration\","
				"\"Skip\".\"count\"    AS \"skip_count\" "
			"FROM \"Rating\" "
			"FULL OUTER JOIN \"Play\"  ON \"Rating\".\"name\" = \"Play\".\"name\"  AND \"Rating\".\"track\" = \"Play\".\"track\" "
			"FULL OUTER JOIN \"Plays\" ON \"Rating\".\"name\" = \"Plays\".\"name\" AND \"Rating\".\"track\" = \"Plays\".\"track\" "
			"FULL OUTER JOIN \"Skip\"  ON \"Rating\".\"name\" = \"Skip\".\"name\"  AND \"Rating\".\"track\" = \"Skip\".\"track\" "
			"FULL OUTER JOIN \"Skips\" ON \"Rating\".\"name\" = \"Skips\".\"name\" AND \"Rating\".\"track\" = \"Skips\".\"track\";"
		//TODO: Playlist add/removal date
	,0,0,NULL) != SQLITE_OK){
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
	if(sqlite3_prepare_v3(db,"SELECT \"rating\" FROM \"Metadata\" WHERE \"name\" = ? AND \"track\" = ?",-1,SQLITE_PREPARE_PERSISTENT,&rating_get_stmt,NULL) != SQLITE_OK
	|| sqlite3_prepare_v3(db,"INSERT OR REPLACE INTO \"Rating\" VALUES (?,?,?)",-1,SQLITE_PREPARE_PERSISTENT,&rating_set_stmt,NULL) != SQLITE_OK
	){
		//In this case, rating_*_stmt becomes NULL.
		fprintf(stderr,"Error preparing statement for database: %s\n",sqlite3_errmsg(db));
		return 1;
	}

	fileadded_listener_id = deadbeef->listen_file_added(on_file_added,NULL);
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
		//Fetch the metadata for all the tracks in the playlist whenever the current playlist is switched.
		//TODO: Probably not the most performant way, but are there any better alternatives?
		case DB_EV_PLAYLISTSWITCHED:{
			ddb_playlist_t *plt = deadbeef->plt_get_curr();
			if(plt){
				deadbeef->pl_lock();
				fetch_playlist_tracks_tags(plt);
				deadbeef->plt_unref(plt);
				deadbeef->pl_unlock();
				deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0);
			}
			}break;
	}
	return 0;
}

//TODO: Doing it this way makes it difficult for other plugins to change the values. Here are the actions handling all the work of uploading to the db and duplicates. An alternative would be to listen to changes on the metas. It is probably the correct way, but maybe that would be a bit much? Also, how would one differentiate updates made by this plugin and other sources?
static int action_rate(DB_plugin_action_t *action,ddb_action_context_t ctx,int rating){
	switch(ctx){
		case DDB_ACTION_CTX_NOWPLAYING:{
			deadbeef->pl_lock();

			//Update the currently playing track.
			DB_playItem_t *item = deadbeef->streamer_get_playing_track();
			if(item){
				deadbeef->pl_set_meta_int(item,":rating",rating);
				update_track_tags(item,rating);

				//Get the track info for duplicate search.
				const char *item_uri = deadbeef->pl_find_meta(item,":URI");
				if(!item_uri){fprintf(stderr,"Error finding URI on track when finding duplicates. Aborting duplicates search.");goto End;}
				const char *item_subtrack = deadbeef->pl_find_meta(item,":TRACKNUM");
				if(!item_subtrack){fprintf(stderr,"Error finding subtrack on track when finding duplicates. Aborting duplicates search.");goto End;}

				//Update duplicates of this track.
				ddb_playlist_t *plt = deadbeef->plt_get_curr();
				if(plt){
					ddb_playItem_t **items;
					size_t item_count = deadbeef->plt_get_items(plt,&items);
					if(items){
						for(size_t j=0; j<item_count; j++){
							const char *pitem_uri = deadbeef->pl_find_meta(items[j],":URI");
							if(!pitem_uri){fprintf(stderr,"Error finding URI on track when searching for duplicates. Ignoring.");continue;}
							const char *pitem_subtrack = deadbeef->pl_find_meta(items[j],":TRACKNUM");
							if(!pitem_subtrack){fprintf(stderr,"Error finding subtrack on track when searching for duplicates. Ignoring.");continue;}

							if(strcmp(item_uri,pitem_uri) == 0 && strcmp(item_subtrack,pitem_subtrack) == 0){
								deadbeef->pl_set_meta_int(items[j],":rating",rating);
							}
							deadbeef->pl_item_unref(items[j]);
						}
						if(item_count > 0) free(items);
					}
					deadbeef->plt_unref(plt);
				}

				End:
				deadbeef->pl_item_unref(item);
				deadbeef->pl_unlock();
				deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0);
			}
			}break;
		default: break;
	}
	return 0;
}

static int action_remove_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,0);}
static DB_plugin_action_t action_remove = {
	.title = "External Metadata/Unrate",
	.name = "extmeta_unrate",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_remove_callback,
	.next = NULL
};

static int action_rate5_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,5);}
static DB_plugin_action_t action_rate5 = {
	.title = "External Metadata/Rate 5 ★★★★★",
	.name = "extmeta_rate5",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate5_callback,
	.next = &action_remove
};

static int action_rate4_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,4);}
static DB_plugin_action_t action_rate4 = {
	.title = "External Metadata/Rate 4 ★★★★☆",
	.name = "extmeta_rate4",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate4_callback,
	.next = &action_rate5
};

static int action_rate3_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,3);}
static DB_plugin_action_t action_rate3 = {
	.title = "External Metadata/Rate 3 ★★★☆☆",
	.name = "extmeta_rate3",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate3_callback,
	.next = &action_rate4
};

static int action_rate2_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,2);}
static DB_plugin_action_t action_rate2 = {
	.title = "External Metadata/Rate 2 ★★☆☆☆",
	.name = "extmeta_rate2",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate2_callback,
	.next = &action_rate3
};

static int action_rate1_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,1);}
static DB_plugin_action_t action_rate1 = {
	.title = "External Metadata/Rate 1 ★☆☆☆☆",
	.name = "extmeta_rate1",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate1_callback,
	.next = &action_rate2
};

static int action_rate0_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){return action_rate(action,ctx,0);}
static DB_plugin_action_t action_rate0 = {
	.title = "External Metadata/Rate 0 ☆☆☆☆☆",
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
