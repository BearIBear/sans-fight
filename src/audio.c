#include "audio.h"
#include "../assets/pcm.h"

#define SAMPLE(i, volume) {pcm##i, sizeof(pcm##i) / sizeof(int16_t), volume}
const Clip clips[S_COUNT] = {
    [S_MOVE] = SAMPLE(0, 0.82f),   [S_OK] = SAMPLE(1, 1.00f),      [S_SWING] = SAMPLE(2, 0.85f),
    [S_HIT] = SAMPLE(3, 0.84f),    [S_HEAL] = SAMPLE(4, 0.82f),    [S_HURT] = SAMPLE(5, 0.53f),
    [S_SANS] = SAMPLE(6, 0.58f),   [S_BLASTER] = SAMPLE(7, 0.65f), [S_CRACK] = SAMPLE(10, 0.90f),
    [S_BREAK] = SAMPLE(11, 0.83f), [S_TEXT] = SAMPLE(12, 1.00f),   [S_VAPORIZE] = SAMPLE(13, 1.00f),
    [S_SPARE] = SAMPLE(14, 1.00f)};

// Границы подобраны по форме волны snd_hurt1 при 24 кГц.
enum { LOOP_IN = 1104, LOOP_OUT = 3112, BLEND = 192, RESTART_FADE = 96 };

_Static_assert(LOOP_OUT + BLEND < sizeof(pcm5) / sizeof(pcm5[0]), "Invalid hurt loop");

static float hurt_sample(HurtVoice *v, bool held) {
    if (!v->active) {
        return 0;
    }
    float sample = pcm5[v->pos];
    // После первого прохода приглушаем повтор. Концовка возвращается к исходной громкости.
    const float gain = 0.82f;
    if (v->looped && v->pos < LOOP_OUT + BLEND) {
        float tail = v->pos > LOOP_OUT && !v->blending ? (v->pos - LOOP_OUT) / (float)BLEND : 0;
        sample *= gain + (1 - gain) * tail;
    }
    if (v->pos == LOOP_OUT && held) {
        v->blending = true;
    }
    if (v->blending) {
        unsigned i = v->pos - LOOP_OUT;
        float t = (i + 1) / (float)BLEND;
        t = t * t * (3 - 2 * t);
        sample += (pcm5[LOOP_IN + i] * gain - sample) * t;
        if (i + 1 == BLEND) {
            v->pos = LOOP_IN + i;
            v->blending = false;
            v->looped = true;
        }
    }
    if (++v->pos == clips[S_HURT].length) {
        v->active = false;
    }
    return sample;
}

void hurt_render(HurtPlayer *p, bool start, bool held, int16_t *out, unsigned count) {
    if (start) {
        p->previous = p->current;
        p->fade = p->previous.active ? RESTART_FADE : 0;
        p->current = (HurtVoice){.active = true};
    }
    for (unsigned i = 0; i < count; ++i) {
        float s = hurt_sample(&p->current, held);
        if (p->fade) {
            float old = hurt_sample(&p->previous, false);
            s += (old - s) * (p->fade / (float)RESTART_FADE);
            --p->fade;
        }
        out[i] = (int16_t)(s * clips[S_HURT].gain);
    }
}
