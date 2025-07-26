//make && cp out/ddb_extmeta.so ~/.local/lib/deadbeef/ && deadbeef
#include <deadbeef/deadbeef.h>
#include <string.h>
#include <stdlib.h>
#include "db.h"
#include "main.h"
#include "play.h"
#include "rating.h"

DB_functions_t *deadbeef;
DB_misc_t plugin;
ext_db edb;
static int fileadded_listener_id = 0; //A valid id is positive as seen by playlist.c/listen_file_added.

/**
 * Handling the event where a file is added to a playlist.
 * Updates the track metadata by fetching it from the database.
 */
static int on_file_added(ddb_fileadd_data_t *data,void *user_data){
	if(data->visibility == 0){
		deadbeef->pl_lock();
		db_fetch_item_tags(&edb,data->track);
		deadbeef->pl_unlock();
	}
	return 0;
}

static int on_start(void){
	//Constructing the path to the sqlite file.
	//The long method of concatenating strings manually.
	//TODO: This should be configurable
	const char *path = deadbeef->get_system_dir(DDB_SYS_DIR_CONFIG);
	size_t path_len = strlen(path);
	const char sqlite_name[] = "extmeta.sqlite";
	char* sqlite_path = malloc(sizeof(char) * path_len + sizeof(sqlite_name) + 2);
	memcpy(sqlite_path,path,path_len);
	sqlite_path[path_len] = '/';
	memcpy(sqlite_path + path_len + 1,sqlite_name,sizeof(sqlite_name));
	sqlite_path[path_len + 1 + sizeof(sqlite_name)] = '\0';

	int out = db_init(&edb,sqlite_path);
	free(sqlite_path);
	if(out) return out;

	fileadded_listener_id = deadbeef->listen_file_added(on_file_added,NULL);

	return 0;
}

static int on_stop(void){
	db_finish(&edb);
	if(fileadded_listener_id) deadbeef->unlisten_file_added(fileadded_listener_id); //Valid id is positive.
	return 0;
}

static int on_message(uint32_t id, uintptr_t ctx, uint32_t p1, uint32_t p2){
	switch(id){
		//Fetch the metadata for all the tracks in the playlist whenever the current playlist is switched.
		//TODO: Probably not the most performant way, but are there any better alternatives?
		case DB_EV_PLAYLISTSWITCHED:{
			ddb_playlist_t *plt = deadbeef->plt_get_curr();
			if(plt){
				deadbeef->pl_lock();
				db_fetch_playlist_items_tags(&edb,plt);
				deadbeef->plt_unref(plt);
				deadbeef->pl_unlock();
				deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0); //TODO: Is this required? When does the event fire? Before or after? Is the order undeterministic?
			}
		}	break;
	}
	return play_on_message(id,ctx,p1,p2);
}

static DB_plugin_action_t *get_actions(DB_playItem_t *it){
	return &rating_action_list;
}

DB_misc_t plugin = {
	.plugin.api_vmajor = DB_API_VERSION_MAJOR,
	.plugin.api_vminor = DB_API_VERSION_MINOR,
	.plugin.version_major = 1,
	.plugin.version_minor = 0,
	.plugin.type = DB_PLUGIN_MISC,
	.plugin.name = "extmeta",
	.plugin.descr = "Stores metadata externally.",
	.plugin.copyright = "For private use with no guarantees. Author: E.",
	.plugin.website = "",
	.plugin.start = on_start,
	.plugin.stop = on_stop,
	.plugin.connect = play_on_connect,
	.plugin.disconnect = play_on_disconnect,
	.plugin.message = on_message,
	.plugin.get_actions = get_actions,
	.plugin.flags = DDB_PLUGIN_FLAG_LOGGING,
};

DB_plugin_t *ddb_extmeta_load(DB_functions_t *api){
	deadbeef = api;
	return DB_PLUGIN(&plugin);
}
