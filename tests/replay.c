#include "battle.h"
#include "render.h"
#include "audio.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

static int direction(float d) {
    return d > 1 ? 1 : d < -1 ? -1 : 0;
}

// Повтор управляет игрой через обычные нажатия кнопок
static Input play(const Battle *b, bool demo, bool spare, bool checked) {
    int t = b->tick;
    Input in = {0};
    switch (b->phase) {
        case MENU: {
            Command target = FIGHT;
            if (final_choice(b)) {
                target = spare ? MERCY : FIGHT;
            } else if (demo && b->turn == 1 && (b->inventory & 4)) {
                target = ITEM;
            } else if (demo && b->turn == 2 && !checked) {
                target = ACT;
            }
            if (t >= 45 && t % 22 == 1 && b->choice != target) {
                in.move = 1;
            }
            in.ok = t == (demo ? 222 : 110);
            break;
        }
        case ACT_LIST:
            in.ok = t == 90;
            break;
        case RESULT:
            if (b->choice == ACT) {
                in.ok = t == 295;
            }
            break;
        case TALK:
            in.ok = t >= (int)strlen(speech_at(b->turn, b->page)->text) * SPEECH_SPEED +
                             (demo ? 145 : 4);
            break;
        case SELECT_ACTION:
            if (b->choice == ITEM && t == 38) {
                in.row = 1;
            }
            in.ok = t == 78;
            break;
        case AIM:
            in.ok = t == 83;
            break;
        case DODGE:
            switch (b->wave) {
                case FILLER: {
                    const int ys[] = {310, 350, 291, 323};
                    int idx = t > 120 ? 1 + (t - 121) / 100 : 0;
                    in.dy = direction(ys[idx > 3 ? 3 : idx] - b->y);
                    break;
                }
                case WAVE_JUMPS:
                    if (demo && t >= 113 && t < 180) {
                        in.dx = -1;
                    }
                    if (demo && t >= 182 && t < 249) {
                        in.dx = 1;
                    }
                    in.jump = t % 120 == 80 && t < 720 && (!demo || t > 240);
                    in.dy = t % 120 >= 80 || t % 120 < 33 ? -1 : 0;
                    break;
                case WAVE_GAPS: {
                    const int ys[] = {320, 285, 347, 310, 350, 286, 324};
                    int idx = t > 130 ? 1 + (t - 131) / 100 : 0;
                    in.dy = direction(ys[idx > 6 ? 6 : idx] - b->y);
                    break;
                }
                case WAVE_PLATFORMS:
                    in.dy = -1;
                    in.jump = t % 155 == 80 && t < 780;
                    in.dx = b->grounded ? 0 : direction(299 - b->x);
                    break;
                case WAVE_BLASTERS:
                    if (t % SHOT_TICKS > 47) {
                        in.dy = direction((t / SHOT_TICKS == 1 ? 277 : 361) - b->y);
                    }
                    break;
                case WAVE_CROSSING:
                    in.dy = direction((t < 245 ? 284 : t < 470 ? 350 : 307) - b->y);
                    in.dx = direction((t < 116 ? 320 : t < 240 ? 380 : t < 500 ? 262 : 330) - b->x);
                    break;
            }
            break;
        default:
            break;
    }
    return in;
}

static void mix(FILE *file, unsigned cues, bool touching) {
    static unsigned cursor[S_COUNT];
    static bool active[S_COUNT];
    static HurtPlayer player;
    int16_t block[SAMPLE_RATE / HZ];
    hurt_render(&player, cues & (1u << S_HURT), touching, block, SAMPLE_RATE / HZ);
    for (int i = 0; i < S_COUNT; ++i) {
        if (i != S_HURT && (cues & (1u << i))) {
            active[i] = true;
            cursor[i] = 0;
        }
    }
    for (int k = 0; k < SAMPLE_RATE / HZ; ++k) {
        float s = block[k];
        for (int i = 0; i < S_COUNT; ++i) {
            if (active[i]) {
                s += clips[i].samples[cursor[i]++] * clips[i].gain;
                if (cursor[i] >= clips[i].length) {
                    active[i] = false;
                }
            }
        }
        block[k] = (int16_t)fmaxf(-32768, fminf(32767, s));
    }
    if (fwrite(block, 1, sizeof block, file) != sizeof block) {
        exit(2);
    }
}

int main(int argc, char **argv) {
    static uint32_t pixels[WIDTH * HEIGHT];
    Battle b;
    battle_init(&b);
    int peak = 0, frames = 0;
    bool checked = false, spare = !strcmp(argv[argc - 1], "--spare");
    int lines = 0, fillers = 0;
    bool record = argc >= 3 && !strcmp(argv[1], "--video");
    bool demo = record || spare || (argc == 2 && !strcmp(argv[1], "--demo"));
    FILE *audio = record ? fopen(argv[2], "wb") : NULL;
    if (record && !audio) {
        return 2;
    }
    unsigned cues = 0;
    for (int i = 0; i < 200 * HZ; ++i) {
        if (record && i % 4 == 0) {
            render(&b, pixels);
            if (fwrite(pixels, 1, sizeof pixels, stdout) != sizeof pixels) {
                return 2;
            }
            ++frames;
        }
        if (b.phase == ACT_LIST) {
            checked = true;
        }
        if (!b.tick) {
            if (b.phase == TALK) {
                ++lines;
            }
            if (b.phase == DODGE && b.wave == FILLER) {
                ++fillers;
            }
            if (record) {
                fprintf(stderr, "%.2f s, turn %d phase %d page %d\n", i / (float)HZ, b.turn + 1,
                        b.phase, b.page);
            }
        }
        battle_step(&b, play(&b, demo, spare, checked));
        if (record) {
            mix(audio, b.cues, b.touching);
        }
        if (b.pool.count > peak) {
            peak = b.pool.count;
        }
        cues |= b.cues;
        if (b.cues & ((1u << S_HURT) | (1u << S_HEAL) | (1u << S_BLASTER) | (1u << S_HIT) |
                      (1u << S_VAPORIZE))) {
            fprintf(stderr, "%.2f s, wave %d, hp %d, kr %d, cues %x\n", i / (float)HZ, b.turn + 1,
                    b.hp, b.karma, b.cues);
        }
        if (b.phase == WON && b.tick == 180) {
            if (audio) {
                fclose(audio);
            }
            fprintf(stderr, "won: %d HP, peak %d objects, %d ticks, %d frames, cues %x\n", b.hp,
                    peak, i + 1, frames, cues);
            unsigned expected = ((1u << S_COUNT) - 1) & ~((1u << S_CRACK) | (1u << S_BREAK));
            expected &= spare ? ~((1u << S_HIT) | (1u << S_VAPORIZE)) : ~(1u << S_SPARE);
            if (demo && (cues != expected || b.inventory != 11 || !checked)) {
                return 1;
            }
            if (lines != 15 || fillers != (demo ? 2 : 0) || b.hp != MAX_HP ||
                b.turn != WAVE_COUNT) {
                return 1;
            }
            if (spare) {
                return b.enemy.hp != b.rules.enemy_hp || b.last_hit.amount != 0;
            }
            return b.enemy.hp != 0 || b.last_hit.amount != b.rules.attack_power;
        }
    }
    return 1;
}
