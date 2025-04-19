//make && cp out/ddb_extmeta.so ~/.local/lib/deadbeef/ && deadbeef
#include <deadbeef/deadbeef.h>
#include <string.h>
#include "dynarray.h"
#include "db.h"

//TODO: Is it possible to enable the log for a plugin somewhere? Where?
#define ERROR(...) { deadbeef->log_detailed(&plugin.plugin,DDB_LOG_LAYER_DEFAULT,__VA_ARGS__); }

static DB_functions_t *deadbeef;
static DB_misc_t plugin;
static ext_db edb;

static int fileadded_listener_id = 0; //A valid id is positive as seen by playlist.c/listen_file_added.

/**
 * Handling the event where a file is added to a playlist.
 * Updates the track metadata by fetching it from the database.
 */
static int on_file_added(ddb_fileadd_data_t *data,void *user_data){
	if(data->visibility == 0){
		deadbeef->pl_lock();
		db_fetch_item_tags(&edb,deadbeef,data->track);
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
				db_fetch_playlist_items_tags(&edb,deadbeef,plt);
				deadbeef->plt_unref(plt);
				deadbeef->pl_unlock();
				deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0);
			}
		}	break;

		case DB_EV_SONGFINISHED:{
			//TODO: Why is this sometimes firing multiple times after a song has ended? Especially when there is a song next
        	ddb_playItem_t *item = ((ddb_event_track_t *)ctx)->track;
        	const char* uri = deadbeef->pl_find_meta(item,":URI");
			fprintf(stderr,"finish: %s %i %i\n",uri,p1,p2);
		}	break;
		default:
			fprintf(stderr,"event: %i %i %i\n",id,p1,p2);
			break;
	}
	return 0;
}

/*
static int update_duplicates(ddb_playlist_t *plt,ddb_playItem_t *item,void(*f)(ddb_playItem_t*,void*),void* user_data){
	//Get the track info for duplicate search.
	const char *item_uri = deadbeef->pl_find_meta(item,":URI");
	if(!item_uri){fprintf(stderr,"Error finding URI on track when finding duplicates. Aborting duplicates search.");return 1;}
	const char *item_subtrack = deadbeef->pl_find_meta(item,":TRACKNUM");
	if(!item_subtrack){fprintf(stderr,"Error finding subtrack on track when finding duplicates. Aborting duplicates search.");return 1;}

	ddb_playItem_t **items;
	size_t item_count = deadbeef->plt_get_items(plt,&items);
	if(items){
		for(size_t j=0; j<item_count; j++){
			const char *pitem_uri = deadbeef->pl_find_meta(items[j],":URI");
			if(!pitem_uri){fprintf(stderr,"Error finding URI on track when searching for duplicates. Ignoring.");continue;}
			const char *pitem_subtrack = deadbeef->pl_find_meta(items[j],":TRACKNUM");
			if(!pitem_subtrack){fprintf(stderr,"Error finding subtrack on track when searching for duplicates. Ignoring.");continue;}

			if(strcmp(item_uri,pitem_uri) == 0 && strcmp(item_subtrack,pitem_subtrack) == 0){
				f(items[j],user_data);
			}
			deadbeef->pl_item_unref(items[j]);
		}
		if(item_count > 0) free(items);
	}
	return 0;
}
*/

//TODO: Doing it this way makes it difficult for other plugins to change the values. Here are the actions handling all the work of uploading to the db and duplicates. An alternative would be to listen to changes on the metas. It is probably the correct way, but maybe that would be a bit much? Also, how would one differentiate updates made by this plugin and other sources?
static int action_on_items(DB_plugin_action_t *action,ddb_action_context_t ctx,void(*on_single)(ddb_playItem_t*,void*),void(*on_every)(ddb_playItem_t*,void*),void* user_data){
	switch(ctx){
		case DDB_ACTION_CTX_NOWPLAYING: {
			//Update the currently playing track.
			DB_playItem_t *item = deadbeef->streamer_get_playing_track();
			if(item){
				deadbeef->pl_lock();
				on_every(item,user_data); //TODO: Duplicated call in update_duplicates if executed
				on_single(item,user_data);

				//TODO: Is it worth thinking about duplicates? It is such an edge case and it will be synced correctly anyways when changing playlists.
				//ddb_playlist_t *plt = deadbeef->plt_get_curr();
				//if(plt){
				//	update_duplicates(plt,item,on_every,user_data);
				//	deadbeef->plt_unref(plt);
				//}

				deadbeef->pl_item_unref(item);
				deadbeef->pl_unlock();
				deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0);
			}
			}break;
		case DDB_ACTION_CTX_SELECTION: {
			ddb_playlist_t *plt = deadbeef->plt_get_curr();
			if(plt){
				ddb_playItem_t **items;
				size_t item_count = deadbeef->plt_get_selected_items(plt,&items);

				deadbeef->pl_lock();
				db_transaction_begin(&edb); //For performance. A write transaction writes to disc, so it is faster to delay the disc IO until all the data has been transferred.
				for(size_t i=0; i<item_count; i+=1){
					on_every(items[i],user_data);
					on_single(items[i],user_data);
					//TODO: Probably a bad idea. O(n^2) at worst.
					//if(update_duplicates(plt,items[i],on_every,user_data)){//TODO: Duplicated calls when playlist contains duplicates
					//	on_every(items[i],user_data); //Only for when update_duplicates errors on getting track info.
					//}
					deadbeef->pl_item_unref(items[i]);
				}
				db_transaction_commit(&edb);
				deadbeef->pl_unlock();

				if(item_count > 0) free(items);
				deadbeef->plt_unref(plt);
			}
			}break;
		default: break;
	}
	return 0;
}

void rate_item_every_callback(ddb_playItem_t *item,void* rating){deadbeef->pl_set_meta_int(item,":rating",*(int*)rating);}
void rate_item_single_callback(ddb_playItem_t *item,void* rating){db_push_item_tags(&edb,deadbeef,item,*(int*)rating);}

static int action_remove_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){int r = 0; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
static DB_plugin_action_t action_remove = {
	.title = "External Metadata/Unrate",
	.name = "extmeta_unrate",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_remove_callback,
	.next = NULL
};

static int action_rate5_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){int r = 5; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
static DB_plugin_action_t action_rate5 = {
	.title = "External Metadata/Rate 5 ★★★★★",
	.name = "extmeta_rate5",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate5_callback,
	.next = &action_remove
};

static int action_rate4_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){int r = 4; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
static DB_plugin_action_t action_rate4 = {
	.title = "External Metadata/Rate 4 ★★★★☆",
	.name = "extmeta_rate4",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate4_callback,
	.next = &action_rate5
};

static int action_rate3_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){int r = 3; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
static DB_plugin_action_t action_rate3 = {
	.title = "External Metadata/Rate 3 ★★★☆☆",
	.name = "extmeta_rate3",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate3_callback,
	.next = &action_rate4
};

static int action_rate2_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){int r = 2; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
static DB_plugin_action_t action_rate2 = {
	.title = "External Metadata/Rate 2 ★★☆☆☆",
	.name = "extmeta_rate2",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate2_callback,
	.next = &action_rate3
};

static int action_rate1_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){int r = 1; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
static DB_plugin_action_t action_rate1 = {
	.title = "External Metadata/Rate 1 ★☆☆☆☆",
	.name = "extmeta_rate1",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate1_callback,
	.next = &action_rate2
};

static int action_rate0_callback(DB_plugin_action_t *action, ddb_action_context_t ctx){int r = 0; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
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
	.plugin.start = on_start,
	.plugin.stop = on_stop,
	.plugin.message = on_message,
	.plugin.get_actions = get_actions,
};

DB_plugin_t *ddb_extmeta_load(DB_functions_t *api){
	deadbeef = api;
	return DB_PLUGIN(&plugin);
}
