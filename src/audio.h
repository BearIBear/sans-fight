#ifndef AUDIO_H
#define AUDIO_H
#include <stdint.h>
#include <stdbool.h>

enum { SAMPLE_RATE = 24000 };

typedef enum {
    S_MOVE,
    S_OK,
    S_SWING,
    S_HIT,
    S_HEAL,
    S_HURT,
    S_SANS,
    S_BLASTER,
    S_CRACK,
    S_BREAK,
    S_TEXT,
    S_VAPORIZE,
    S_SPARE,
    S_COUNT
} Cue;

typedef struct {
    const int16_t *samples;
    unsigned length;
    float gain;
} Clip;

extern const Clip clips[S_COUNT];

typedef struct {
    unsigned pos;
    bool active, blending, looped;
} HurtVoice;

typedef struct {
    HurtVoice current, previous;
    unsigned fade;
} HurtPlayer;

void hurt_render(HurtPlayer *p, bool start, bool held, int16_t *out, unsigned count);
#endif
