#include <deadbeef/deadbeef.h>
#include <stdlib.h>
#include <string.h>
#include "db.h"
#include "deadbeef_util.h"
#include "rating.h"
#include "main.h"
#include "util.h"

///////////////////////////////////////////////////////////////////////////////
// Functions for setting/unsetting the rating of tracks.
//

/**
 * Sets (uploads) the rating of the given playlist item in the database.
 * Must be used inside of an explicit pl_lock/unlock block.
 * It will also set the id if it is not set yet.
 * @param  item
 * @param  rating
 * @return 0 if successful.
 */
static int db_item_rating_set(ext_db* edb,ddb_playItem_t *item,int rating){ //TODO: Why not get rating from the item? May have to reorder on_single after update_duplicates instead.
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
static int db_item_rating_unset(ext_db* edb,ddb_playItem_t *item){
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

void item_rating_set(ddb_playItem_t *item,int rating){
	bool rating_valid = is_rating_valid(rating);
	int rating_index = rating_valid? rating_star_index(rating) : 0;

	deadbeef->pl_replace_meta(item,":rating_stars_fixed",rating_stars_fixed[rating_index]);
	if(rating_valid){
		deadbeef->pl_set_meta_int(item,":rating",rating);
		deadbeef->pl_replace_meta(item,":rating_stars",rating_stars[rating_index]);
	}
}

void item_rating_unset(ddb_playItem_t *item){
	deadbeef->pl_delete_meta(item,":rating");
	deadbeef->pl_delete_meta(item,":rating_stars_fixed");
	deadbeef->pl_delete_meta(item,":rating_stars");
}

///////////////////////////////////////////////////////////////////////////////
// String data for displaying the rating as stars in track metadata.
//

const char* const rating_stars_fixed[11] = {
	"☆☆☆☆☆",
	"⯪☆☆☆☆",
	"★☆☆☆☆",
	"★⯪☆☆☆",
	"★★☆☆☆",
	"★★⯪☆☆",
	"★★★☆☆",
	"★★★⯪☆",
	"★★★★☆",
	"★★★★⯪",
	"★★★★★",
};

const char* const rating_stars[11] = {
	"",
	"⯪",
	"★",
	"★⯪",
	"★★",
	"★★⯪",
	"★★★",
	"★★★⯪",
	"★★★★",
	"★★★★⯪",
	"★★★★★",
};

///////////////////////////////////////////////////////////////////////////////
// Actions for the context menues.
//

static void rate_item_callback(ddb_playItem_t *item,void* rating){
	db_item_rating_set(&edb,item,*(int*)rating);
	item_rating_set(item,*(int*)rating);
}
static void unrate_item_callback(ddb_playItem_t *item,__attribute__ ((unused)) void* data){
	db_item_rating_unset(&edb,item);
	item_rating_unset(item);
}

static int action_remove_callback(__attribute__ ((unused)) DB_plugin_action_t *action,ddb_action_context_t ctx){return action_foreach_item(ctx,unrate_item_callback,NULL);}
static int action_rate5_callback (__attribute__ ((unused)) DB_plugin_action_t *action,ddb_action_context_t ctx){int r = RATING5_5; return action_foreach_item(ctx,rate_item_callback,&r);}
static int action_rate4_callback (__attribute__ ((unused)) DB_plugin_action_t *action,ddb_action_context_t ctx){int r = RATING4_5; return action_foreach_item(ctx,rate_item_callback,&r);}
static int action_rate3_callback (__attribute__ ((unused)) DB_plugin_action_t *action,ddb_action_context_t ctx){int r = RATING3_5; return action_foreach_item(ctx,rate_item_callback,&r);}
static int action_rate2_callback (__attribute__ ((unused)) DB_plugin_action_t *action,ddb_action_context_t ctx){int r = RATING2_5; return action_foreach_item(ctx,rate_item_callback,&r);}
static int action_rate1_callback (__attribute__ ((unused)) DB_plugin_action_t *action,ddb_action_context_t ctx){int r = RATING1_5; return action_foreach_item(ctx,rate_item_callback,&r);}

static int action_rate_global_state = 0; //TODO: An alternative would be nested function on an executable stack
static void action_rate_scale_set_param(__attribute__ ((unused)) const char *key,const char *value){
	action_rate_global_state = atoi(value); //str_to_uint_shift(value,1);
}
static void action_rate_scale_get_param(__attribute__ ((unused)) const char *key,char *value,__attribute__ ((unused)) int len,const char *def){strcpy(value,def);}
static int action_rate_scale_on_button(__attribute__ ((unused)) int button,__attribute__ ((unused)) void *ctx){return 0;}

static int action_rate_scale5_callback(__attribute__ ((unused)) DB_plugin_action_t *action,ddb_action_context_t ctx){
	//Get the item based on the action.
	DB_playItem_t *item = action_get_item(ctx);
	if(!item){return 1;}

	//Design the dialog.
	static const char layout_format[] = "property \"Rating (1-5)\" spinbtn[0,5,1] 0 %i;\n";
	char layout[sizeof(layout_format)];
	snprintf(layout,sizeof(layout),layout_format,RATING_5SCALE(deadbeef->pl_find_meta_int(item,":rating",0)));
	ddb_dialog_t dialog = {
		.title = "Rating (1-5)",
		.layout = layout,
		.set_param = action_rate_scale_set_param,
		.get_param = action_rate_scale_get_param,
		.parent = NULL
	};

	//Show the dialog using the GUI plugin.
	DB_gui_t *gui_plugin = deadbeef_get_gui_plugin();
	if(!gui_plugin){deadbeef->pl_item_unref(item); return 1;}
	if(gui_plugin->run_dialog(&dialog,1<<ddb_button_ok | 1<<ddb_button_cancel,&action_rate_scale_on_button,NULL) == ddb_button_ok){
		deadbeef->pl_lock();
		if(1 <= action_rate_global_state && action_rate_global_state <= 5){
			item_rating_set(item,RATING_FROM_5SCALE(action_rate_global_state));
		}else if(action_rate_global_state == 0){
			item_rating_unset(item);
		}
		deadbeef->pl_unlock();
		deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0);
	}

	deadbeef->pl_item_unref(item);
	return 0;
}

static int action_rate_scale100_callback(__attribute__ ((unused)) DB_plugin_action_t *action,ddb_action_context_t ctx){
	//Get the item based on the action.
	DB_playItem_t *item = action_get_item(ctx);
	if(!item){return 1;}

	//Design the dialog.
	static const char layout_format[] = "property \"Rating (1-100)\" spinbtn[0,100,1] 0 %i;\n";
	char layout[sizeof(layout_format)+2];
	snprintf(layout,sizeof(layout),layout_format,RATING_SCALE(deadbeef->pl_find_meta_int(item,":rating",0),50,100));
	ddb_dialog_t dialog = {
		.title = "Rating (1-100)",
		.layout = layout,
		.set_param = action_rate_scale_set_param,
		.get_param = action_rate_scale_get_param,
		.parent = NULL
	};

	//Show the dialog using the GUI plugin.
	DB_gui_t *gui_plugin = deadbeef_get_gui_plugin();
	if(!gui_plugin){deadbeef->pl_item_unref(item); return 1;}
	if(gui_plugin->run_dialog(&dialog,1<<ddb_button_ok | 1<<ddb_button_cancel,&action_rate_scale_on_button,NULL) == ddb_button_ok){
		deadbeef->pl_lock();
		if(1 <= action_rate_global_state && action_rate_global_state <= 100){
			item_rating_set(item,RATING_FROM_SCALE(action_rate_global_state,50,100));
		}else if(action_rate_global_state == 0){
			item_rating_unset(item);
		}
		deadbeef->pl_unlock();
		deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0);
	}

	deadbeef->pl_item_unref(item);
	return 0;
}

static DB_plugin_action_t action_rate = {
	.title = "External Metadata/Rate (1-100)..",
	.name = "extmeta_rate_scale100",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK,
	.callback2 = action_rate_scale100_callback,
	.next = NULL
};

static DB_plugin_action_t action_rate_scale5 = {
	.title = "External Metadata/Rate (1-5)..",
	.name = "extmeta_rate_scale5",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK,
	.callback2 = action_rate_scale5_callback,
	.next = &action_rate
};

static DB_plugin_action_t action_rate5 = {
	.title = "External Metadata/Rate 5 ★★★★★",
	.name = "extmeta_rate5",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate5_callback,
	.next = &action_rate_scale5
};

static DB_plugin_action_t action_rate4 = {
	.title = "External Metadata/Rate 4 ★★★★☆",
	.name = "extmeta_rate4",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate4_callback,
	.next = &action_rate5
};

static DB_plugin_action_t action_rate3 = {
	.title = "External Metadata/Rate 3 ★★★☆☆",
	.name = "extmeta_rate3",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate3_callback,
	.next = &action_rate4
};

static DB_plugin_action_t action_rate2 = {
	.title = "External Metadata/Rate 2 ★★☆☆☆",
	.name = "extmeta_rate2",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate2_callback,
	.next = &action_rate3
};

static DB_plugin_action_t action_rate1 = {
	.title = "External Metadata/Rate 1 ★☆☆☆☆",
	.name = "extmeta_rate1",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate1_callback,
	.next = &action_rate2
};

DB_plugin_action_t rating_action_list = {
	.title = "External Metadata/Unrate ☆☆☆☆☆",
	.name = "extmeta_unrate",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_remove_callback,
	.next = &action_rate1
};
