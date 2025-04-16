#include <deadbeef/deadbeef.h>
#include <string.h>
#include <stdlib.h>

static DB_functions_t *deadbeef;
static DB_misc_t plugin;

int fileadded_listener_id;

int extmeta_add_file_info(ddb_fileadd_data_t *data, void *user_data){
	if(data->visibility == 0){
		deadbeef->pl_lock();
		//const char *fname = deadbeef->pl_find_meta(data->track, ":URI");
		deadbeef->pl_set_meta_int(data->track, ":rating",2);
		deadbeef->pl_unlock();
	}
	return 0;
}

static int extmeta_start(void){
	//ddb_playlist_t *(*plt_get_curr) (void);
	//ddb_playlist_t *(*plt_get_for_idx) (int idx);
	//int (*plt_get_count) (void);
	//size_t (*plt_get_items) (ddb_playlist_t *plt, ddb_playItem_t ***out_items);
	//DB_EV_PLAYLISTSWITCHED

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

	fileadded_listener_id = deadbeef->listen_file_added(extmeta_add_file_info, NULL);
	return 0;
}

static int extmeta_stop(void){
	deadbeef->unlisten_file_added(fileadded_listener_id);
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
				printf("Count: %i",item_count);
				for(size_t j=0; j<item_count; j++){
					deadbeef->pl_set_meta_int(items[j],":rating",3);
				    deadbeef->pl_item_unref(items[j]);
				}
				free(items);
				deadbeef->pl_unlock();
				deadbeef->plt_unref(plt);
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
