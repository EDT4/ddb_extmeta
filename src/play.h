#ifndef __DDB_EXTMETA_PLAY_H
#define __DDB_EXTMETA_PLAY_H

#include <deadbeef/deadbeef.h>

/**
 * Sets (uploads) the metadata related to the play count of the given playlist item in the database.
 * Must be used inside of an explicit pl_lock/unlock block.
 * It will also set the id if it is not set yet.
 * @param  item
 * @param  rating
 * @return 0 if successful.
 */
void item_play_set(ddb_playItem_t *item,int play_count,int play_duration,int skip_count,const unsigned char *first_played,const unsigned char *last_played);

/**
 * Removes the metadata related to the play count of the given playlist item in the database.
 * Must be used inside of an explicit pl_lock/unlock block.
 * @param  item
 * @return 0 if successful.
 */
void item_play_unset(ddb_playItem_t *item);

int play_on_connect(void);
int play_on_disconnect(void);
void play_on_waveform(void *ctx,const ddb_audio_data_t *data);
int play_on_message(uint32_t id,uintptr_t ctx,uint32_t p1,uint32_t p2);

#endif
