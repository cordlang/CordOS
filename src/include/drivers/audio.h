#ifndef CORDOS_AUDIO_H
#define CORDOS_AUDIO_H

#include "types.h"

void audio_init(void);
bool audio_present(void);
/* 0–100. Applied to the AC97 master mixer when the codec is live. */
void audio_set_volume(u32 pct);
u32 audio_volume(void);
void audio_set_mute(bool mute);
bool audio_muted(void);
/* Play a short tone. AC97 PCM if present, else the PC speaker. */
void audio_beep(void);

#endif
