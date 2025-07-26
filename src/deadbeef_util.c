#include <deadbeef/deadbeef.h>
#include <stdlib.h>
#include "main.h"

DB_gui_t* deadbeef_get_gui_plugin(){
	struct DB_plugin_s **plugin_list;
	for(plugin_list = deadbeef->plug_get_list(); *plugin_list && (*plugin_list)->type != DB_PLUGIN_GUI; plugin_list++);
	if(!*plugin_list){return NULL;}
	return (DB_gui_t *)*plugin_list;
}

//TODO: Doing it this way makes it difficult for other plugins to change the values. Here are the actions handling all the work of uploading to the db and duplicates. An alternative would be to listen to changes on the metas. It is probably the correct way, but maybe that would be a bit much? Also, how would one differentiate updates made by this plugin and other sources?
//TODO: See DB_EV_TRACKINFOCHANGED/DB_EV_PLAYLISTCHANGED for the approach above. Maybe listen on the tags without colon (:), if there is one, then overwrite the colon tag and upload.
int action_foreach_item(ddb_action_context_t ctx,void(*on_item)(ddb_playItem_t*,void*),void* user_data){
	switch(ctx){
		case DDB_ACTION_CTX_NOWPLAYING: {
			//Update the currently playing track.
			DB_playItem_t *item = deadbeef->streamer_get_playing_track();
			if(item){
				deadbeef->pl_lock();
				on_item(item,user_data);

				deadbeef->pl_item_unref(item);
				deadbeef->pl_unlock();
				deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0);
				//TODO: Maybe use DB_EV_TRACKINFOCHANGED instead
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
					on_item(items[i],user_data);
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

DB_playItem_t* action_get_item(ddb_action_context_t ctx){
	switch(ctx){
		case DDB_ACTION_CTX_NOWPLAYING: { //The currently playing track.
			DB_playItem_t *item = deadbeef->streamer_get_playing_track();
			if(!item){return NULL;}
			return item;
		}
		case DDB_ACTION_CTX_SELECTION: { //The selection (if only a single track).
			ddb_playlist_t *plt = deadbeef->plt_get_curr();
			if(!plt){return NULL;}
			ddb_playItem_t **items;
			size_t item_count = deadbeef->plt_get_selected_items(plt,&items);
			if(item_count != 1){for(size_t i=0; i<item_count; i+=1){deadbeef->pl_item_unref(items[i]);} return NULL;}
			return items[0];
		}
		default: return NULL;
	}
}
