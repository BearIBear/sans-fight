#ifndef PLAYBACK_H
#define PLAYBACK_H

#include <stdbool.h>

void start_audio(void);
void play_cues(unsigned cues, bool touching);
void update_audio(bool pause, bool toggle_music);
void restart_audio(void);
void close_audio(void);

#endif
