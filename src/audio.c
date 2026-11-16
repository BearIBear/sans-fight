#include "audio.h"
#include "../assets/pcm.h"

#define SAMPLE(i,volume) {pcm##i, sizeof(pcm##i)/sizeof(int16_t), volume}
const Clip clips[S_COUNT] = {
    [S_MOVE]   = SAMPLE(0,0.82f),
    [S_OK]     = SAMPLE(1,1.00f),
    [S_SWING]  = SAMPLE(2,0.85f),
    [S_HIT]    = SAMPLE(3,0.84f),
    [S_HEAL]   = SAMPLE(4,0.82f),
    [S_HURT]   = SAMPLE(5,0.53f),
    [S_SANS]   = SAMPLE(6,0.58f),
    [S_CHARGE] = SAMPLE(7,0.47f),
    [S_BEAM]   = SAMPLE(8,0.42f),
    [S_ROAR]   = SAMPLE(9,0.32f),
    [S_CRACK]  = SAMPLE(10,0.90f),
    [S_BREAK]  = SAMPLE(11,0.83f),
    [S_TEXT]   = SAMPLE(12,1.00f)
};
