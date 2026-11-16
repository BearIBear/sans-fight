#ifndef AUDIO_H
#define AUDIO_H
#include <stdint.h>

enum { SAMPLE_RATE=24000 };
typedef enum {
    S_MOVE, S_OK, S_SWING, S_HIT, S_HEAL, S_HURT, S_SANS, S_CHARGE,
    S_BEAM, S_ROAR, S_CRACK, S_BREAK, S_TEXT, S_COUNT
} Cue;
typedef struct {
    const int16_t *samples;
    unsigned length;
    float gain;
} Clip;
extern const Clip clips[S_COUNT];
#endif
