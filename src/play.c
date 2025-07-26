#include <deadbeef/deadbeef.h>
#include "db.h"
#include "main.h"
#include "play.h"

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
void play_on_waveform(void *ctx,const ddb_audio_data_t *audio){
	//Add to the number of frames played.
	//Note that doing it this way can lead to the total frames played being longer than the duration of the song if the song is rewinded, and that is by design. This is attempting to record the total amount of time spent on a song.
	//TODO: What happens if one would speed up the song though? It does not really matter in long run, but it could be of interest to document the behaviour.
	data.frames_played+= audio->nframes;
}

int play_on_message(uint32_t id, uintptr_t ctx, uint32_t p1, uint32_t p2){
	//TODO: Why are these events sometimes firing multiple times after a song has ended? Especially when there is a next song? At least they seem to be in the correct order.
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
				db_push_item_play(&edb,item,((double)data.frames_played) / (double)sample_rate);
				db_fetch_item_tags(&edb,item);
				deadbeef->pl_unlock();
				deadbeef->sendmessage(DB_EV_PLAYLISTCHANGED,0,DDB_PLAYLIST_CHANGE_CONTENT,0);
				//TODO: Maybe use DB_EV_TRACKINFOCHANGED instead
			}
		}	break;
	}
	return 0;
}
