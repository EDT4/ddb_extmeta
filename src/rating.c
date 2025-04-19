#include <deadbeef/deadbeef.h>
#include <stdlib.h>
#include "db.h"
#include "rating.h"
#include "main.h"

static void rate_item_every_callback(ddb_playItem_t *item,void* rating){deadbeef->pl_set_meta_int(item,":rating",*(int*)rating);}
static void rate_item_single_callback(ddb_playItem_t *item,void* rating){db_push_item_tags(&edb,item,*(int*)rating);}

static int action_remove_callback(DB_plugin_action_t *action,ddb_action_context_t ctx){int r = 0; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
static int action_rate5_callback (DB_plugin_action_t *action,ddb_action_context_t ctx){int r = 5; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
static int action_rate4_callback (DB_plugin_action_t *action,ddb_action_context_t ctx){int r = 4; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
static int action_rate3_callback (DB_plugin_action_t *action,ddb_action_context_t ctx){int r = 3; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
static int action_rate2_callback (DB_plugin_action_t *action,ddb_action_context_t ctx){int r = 2; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
static int action_rate1_callback (DB_plugin_action_t *action,ddb_action_context_t ctx){int r = 1; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}
static int action_rate0_callback (DB_plugin_action_t *action,ddb_action_context_t ctx){int r = 0; return action_on_items(action,ctx,rate_item_single_callback,rate_item_every_callback,&r);}

static DB_plugin_action_t action_remove = {
	.title = "External Metadata/Unrate",
	.name = "extmeta_unrate",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_remove_callback,
	.next = NULL
};

static DB_plugin_action_t action_rate5 = {
	.title = "External Metadata/Rate 5 ★★★★★",
	.name = "extmeta_rate5",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate5_callback,
	.next = &action_remove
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
	.title = "External Metadata/Rate 0 ☆☆☆☆☆",
	.name = "extmeta_rate0",
	.flags = DB_ACTION_ADD_MENU | DB_ACTION_SINGLE_TRACK | DB_ACTION_MULTIPLE_TRACKS,
	.callback2 = action_rate0_callback,
	.next = &action_rate1
};
