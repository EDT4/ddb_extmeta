#include <deadbeef/deadbeef.h>
#include "db.h"
#include "main.h"
#include "play.h"

/**
 * Register that the item (track) has been played for the given duration.
 * Must be used inside of an explicit pl_lock/unlock block.
 */
static int db_item_play_push(ext_db* edb,ddb_playItem_t *item,double play_duration){
	float duration = deadbeef->pl_get_item_duration(item);
	if(duration <= 0.0){ERROR("Duration on item is invalid: %f",duration); return 1;}

	sqlite3_stmt *stmt = db_item_mod_stmt(edb->plays_mod_stmt,item);
	if(!stmt){return 1;}
	sqlite3_bind_double(stmt,3,play_duration);
	sqlite3_bind_double(stmt,4,((double)play_duration)/(double)duration);

	int ret = sqlite3_step(stmt);
	switch(ret){
		case SQLITE_DONE: break;
		default: ERROR("Error when stepping play (%i): %s\n",ret,sqlite3_errmsg(edb->db));
	}

	sqlite3_reset(stmt);

	return 0;
}

void item_play_set(ddb_playItem_t *item,int play_count,int play_duration,int skip_count,const unsigned char *first_played,const unsigned char *last_played){
	deadbeef->pl_set_meta_int(item,":play_count"   ,play_count);
	deadbeef->pl_set_meta_int(item,":play_duration",play_duration);
	deadbeef->pl_set_meta_int(item,":skip_count"   ,skip_count);
	deadbeef->pl_replace_meta(item,":first_played" ,(const char*)first_played);
	deadbeef->pl_replace_meta(item,":last_played"  ,(const char*)last_played);
}

void item_play_unset(ddb_playItem_t *item){
	deadbeef->pl_delete_meta(item,":play_count");
	deadbeef->pl_delete_meta(item,":play_duration");
	deadbeef->pl_delete_meta(item,":skip_count");
	deadbeef->pl_delete_meta(item,":first_played");
	deadbeef->pl_delete_meta(item,":last_played");
}

typedef struct{
	//An identifier for the currently playing item.
	//In this case, the identifier is just the pointer to the item.
	//Note: For this to work, the assumption is that `((ddb_event_track_t *)ctx)->track` is different for each item.
	//Note: This would not be necessary if the events were fired reasonably, so if they are fired in the correct order, then the assumption above is not required.
	void* item_playing;

	//The number of frames played of the current item.
	unsigned long frames_played;
} play_data;

static play_data data;

//TODO: Not sure if connect is necessary here?
int play_on_connect(void){
	data.frames_played = 0;

	deadbeef->vis_waveform_listen(&data,play_on_waveform);
	return 0;
}

int play_on_disconnect(void){
	//TODO: Why not? With this, the program exits with "illegal hardware instruction".
	//deadbeef->vis_waveform_unlisten(&data);
	return 0;
}

//Note that this function does not use the audio waveform at all, only the number of frames.
void play_on_waveform(__attribute__ ((unused)) void *ctx,const ddb_audio_data_t *audio){
	//Add to the number of frames played.
	//Note that doing it this way can lead to the total frames played being longer than the duration of the song if the song is rewinded, and that is by design. This is attempting to record the total amount of time spent on a song.
	//TODO: What happens if one would speed up the song though? It does not really matter, but it could be of interest to document the behaviour.
	data.frames_played+= audio->nframes;
}

int play_on_message(uint32_t id,uintptr_t ctx,__attribute__ ((unused)) uint32_t p1,__attribute__ ((unused)) uint32_t p2){
	//TODO: Why are these events sometimes firing multiple times after a song has ended? Especially when there is a next song? At least they seem to be in the correct order. UPDATE: Seems to be a bug. See issue 3180.
	switch(id){
		case DB_EV_SONGSTARTED: {
			ddb_playItem_t *item = ((ddb_event_track_t *)ctx)->track;

			if(item && !data.item_playing){
				data.frames_played = 0;
				data.item_playing = (void*)item;
			}
		}	break;
		case DB_EV_SONGFINISHED: {
			ddb_playItem_t *item = ((ddb_event_track_t *)ctx)->track;
			if(!item) break;

			//A too short play time does not count.
			//The user could have meant to stop the song, which should not count towards any playtime.
			//The value is between 1-4 seconds depending on the sample rate and most often is around 2, which should be a reasonable window.
			//This also excludes the weird cases where multiple start and finish events are fired.
			if(data.frames_played < 100000){
				data.item_playing = NULL;
				break;
			}

			if(data.item_playing == (void*)item){
				deadbeef->pl_lock();
				data.item_playing = NULL;
				int sample_rate = deadbeef->pl_find_meta_int(item,":SAMPLERATE",0);
				if(sample_rate == 0){ERROR("Missing sample rate tag on item. Will not register play count."); break;}
				db_item_play_push(&edb,item,((double)data.frames_played) / (double)sample_rate);
				db_item_meta_fetch(&edb,item);
				deadbeef->pl_unlock();
				deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0);
				//TODO: Maybe use DB_EV_TRACKINFOCHANGED instead
			}
		}	break;
	}
	return 0;
}
