#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>
#include <stdbool.h>

void init_pwm_song(void);
uint32_t get_song_time_ms(void);
bool is_song_finished(void);

#endif