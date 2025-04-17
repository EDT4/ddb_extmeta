#include <deadbeef/deadbeef.h>
#include <sqlite3.h>
#include <string.h>
#include <stdlib.h>

static DB_functions_t *deadbeef;
static DB_misc_t plugin;

static int fileadded_listener_id = 0; //A valid id is positive as seen by playlist.c/listen_file_added.
static sqlite3 *db = NULL;
static sqlite3_stmt *rating_stmt = NULL;

int fetch_track_tags(ddb_playItem_t *item){
	const char *uri = deadbeef->pl_find_meta(item,":URI");
	if(!uri){
		printf("Error finding URI on track.");
		return 1;
	}
	sqlite3_bind_text(rating_stmt,1,uri,strlen(uri),SQLITE_STATIC);
	int ret = sqlite3_step(rating_stmt);
	switch(ret){
		case SQLITE_ROW:
			deadbeef->pl_set_meta_int(item,":rating",sqlite3_column_int(rating_stmt,0));
			break;
		case SQLITE_DONE:
			deadbeef->pl_delete_meta(item,":rating");
			break;
		default:
			printf("Error when stepping (%i): %s\n",ret,uri);
	}
	sqlite3_reset(rating_stmt);
	return 0;
}

int extmeta_add_file_info(ddb_fileadd_data_t *data, void *user_data){
	if(data->visibility == 0){
		deadbeef->pl_lock();
		fetch_track_tags(data->track);
		deadbeef->pl_unlock();
	}
	return 0;
}

static int extmeta_start(void){
	//if(sqlite3_open(":memory:",&db) != SQLITE_OK){
	if(sqlite3_open("test.sqlite",&db) != SQLITE_OK){
		printf("Error opening database: %s\n",sqlite3_errmsg(db));
		return 1;
	}
	if(sqlite3_exec(db,"CREATE TABLE IF NOT EXISTS Rating(name TEXT,rating INT);CREATE UNIQUE INDEX IF NOT EXISTS 'key' ON 'Rating' ('name');",0,0,NULL) != SQLITE_OK){
		printf("Error creating database: %s\n",sqlite3_errmsg(db));
		return 1;
	}
	if(sqlite3_prepare_v3(db,"SELECT rating FROM Rating WHERE name = ?",-1,SQLITE_PREPARE_PERSISTENT,&rating_stmt,NULL) != SQLITE_OK){
		//In this case, rating_stmt becomes NULL.
		printf("Error preparing statement for database: %s\n",sqlite3_errmsg(db));
		return 1;
	}

	fileadded_listener_id = deadbeef->listen_file_added(extmeta_add_file_info,NULL);
	return 0;
}

static int extmeta_stop(void){
	if(fileadded_listener_id) deadbeef->unlisten_file_added(fileadded_listener_id); //Valid id is positive.
	sqlite3_finalize(rating_stmt); //No-op if NULL.
	sqlite3_close(db); //db should always be closed even if an error occurred. NULL db is no-op.
	return 0;
}

static int extmeta_message(uint32_t id, uintptr_t ctx, uint32_t p1, uint32_t p2){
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

static DB_plugin_action_t *extmeta_get_actions(DB_playItem_t *it){
	return NULL;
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
	.plugin.start = extmeta_start,
	.plugin.stop = extmeta_stop,
	.plugin.message = extmeta_message,
	.plugin.get_actions = extmeta_get_actions,
};

DB_plugin_t *ddb_extmeta_load(DB_functions_t *api){
	deadbeef = api;
	return DB_PLUGIN(&plugin);
}
