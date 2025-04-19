#ifndef __DDB_EXTMETA_PLAY_H
#define __DDB_EXTMETA_PLAY_H

#include <deadbeef/deadbeef.h>

int play_on_connect(void);
int play_on_disconnect(void);
void play_on_waveform(void *ctx,const ddb_audio_data_t *data);
int play_on_message(uint32_t id,uintptr_t ctx,uint32_t p1,uint32_t p2);

#endif
