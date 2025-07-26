#include <deadbeef/deadbeef.h>
#include <stdlib.h>
#include <string.h>
#include "db.h"
#include "deadbeef_util.h"
#include "rating.h"
#include "main.h"
#include "util.h"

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

static void rate_item_callback(ddb_playItem_t *item,void* rating){
	db_push_item_rating(&edb,item,*(int*)rating);
	item_rate(item,*(int*)rating);
}
static void unrate_item_callback(ddb_playItem_t *item,void* data){
	db_remove_item_rating(&edb,item);
	item_unrate(item);
}

static int action_remove_callback(DB_plugin_action_t *action,ddb_action_context_t ctx){return action_foreach_item(ctx,unrate_item_callback,NULL);}
static int action_rate5_callback (DB_plugin_action_t *action,ddb_action_context_t ctx){int r = RATING5; return action_foreach_item(ctx,rate_item_callback,&r);}
static int action_rate4_callback (DB_plugin_action_t *action,ddb_action_context_t ctx){int r = RATING4; return action_foreach_item(ctx,rate_item_callback,&r);}
static int action_rate3_callback (DB_plugin_action_t *action,ddb_action_context_t ctx){int r = RATING3; return action_foreach_item(ctx,rate_item_callback,&r);}
static int action_rate2_callback (DB_plugin_action_t *action,ddb_action_context_t ctx){int r = RATING2; return action_foreach_item(ctx,rate_item_callback,&r);}
static int action_rate1_callback (DB_plugin_action_t *action,ddb_action_context_t ctx){int r = RATING1; return action_foreach_item(ctx,rate_item_callback,&r);}

static int action_rate_global_state = 0; //TODO: An alternative would be nested function on an executable stack
static void action_rate_scale_set_param(const char *key,const char *value){
	action_rate_global_state = atoi(value); //str_to_uint_shift(value,1);
}
static void action_rate_scale_get_param(const char *key,char *value,int len,const char *def){strcpy(value,def);}
static int action_rate_scale_on_button(int button,void *ctx){return 0;}

static int action_rate_scale5_callback(DB_plugin_action_t *action,ddb_action_context_t ctx){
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
			item_rate(item,RATING_FROM_5SCALE(action_rate_global_state));
		}else if(action_rate_global_state == 0){
			item_unrate(item);
		}
		deadbeef->pl_unlock();
		deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0);
	}

	deadbeef->pl_item_unref(item);
	return 0;
}

static int action_rate_scale100_callback(DB_plugin_action_t *action,ddb_action_context_t ctx){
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
			item_rate(item,RATING_FROM_SCALE(action_rate_global_state,50,100));
		}else if(action_rate_global_state == 0){
			item_unrate(item);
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
