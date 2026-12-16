#include "battle.h"
#include "audio.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static void enter(Battle *b, Phase phase) {
    b->phase = phase;
    b->tick = 0;
    b->revealed = 0;
}

bool battle_start(Battle *b, BattleRules rules) {
    if (rules.enemy_hp <= 0 || rules.attack_power <= 0 || rules.dodge_turns < 0 ||
        rules.hit_window < 0 || (rules.story && rules.dodge_turns != SPEECH_COUNT)) {
        return false;
    }
    *b = (Battle){.rules = rules,
                  .enemy = health_full(rules.enemy_hp),
                  .hp = MAX_HP,
                  .inventory = 15,
                  .blue = true};
    return true;
}

void battle_init(Battle *b) {
    const BattleRules sans = {.enemy_hp = 999,
                              .attack_power = 999,
                              .dodge_turns = WAVE_COUNT,
                              .hit_window = 29,
                              .story = true};
    battle_start(b, sans);
}

bool final_choice(const Battle *b) {
    return b->rules.story && b->turn >= SPEECH_COUNT;
}

static float clamp(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

// При удалении переносим последний объект на свободное место.
static void spawn(Battle *b, Object obj) {
    Pool *p = &b->pool;
    if (p->count < CAPACITY) {
        p->data[p->count++] = obj;
    }
}

static void pair(Battle *b, int center, int gap, int speed) {
    float x = speed < 0 ? RIGHT : LEFT - 10;
    float upper = center - gap / 2, lower = center + gap / 2;
    spawn(b, (Object){x, TOP - 12, 10, upper - TOP + 12, speed, 0, false});
    spawn(b, (Object){x, lower, 10, FLOOR_Y - lower + 12, speed, 0, false});
}

static void schedule(Battle *b) {
    int t = b->tick;
    switch (b->wave) {
        case FILLER: {
            const int gaps[] = {310, 350, 291, 323};
            if (t <= 300 && t % 100 == 0) {
                pair(b, gaps[t / 100], 64, -220);
            }
            break;
        }
        case 4:
            if (t >= WAVE_TICKS) {
                break;
            }
            if (t % SHOT_TICKS == 0) {
                b->beam_y = (int)clamp(roundf(b->y), TOP + 19, FLOOR_Y - 19);
                b->cues |= 1u << S_BLASTER;
            }
            break;
        case 0:
            if (t <= 600 && t % 120 == 0) {
                int n = t / 120;
                for (int i = 0; i <= n % 3; ++i) {
                    spawn(b, (Object){RIGHT + 15 * i, FLOOR_Y - 24 - 9 * (n % 2), 10, 48, -193, 0,
                                      false});
                }
            }
            break;
        case 1: {
            const int centers[] = {320, 285, 347, 310, 350, 286, 324};
            if (t <= 600 && t % 100 == 0) {
                pair(b, centers[t / 100], 52, -201);
            }
            break;
        }
        case 2:
            if (t == 0) {
                for (int i = 0; i < 10; ++i) {
                    spawn(b,
                          (Object){LEFT - 150 + i * 140, 344 - 18 * (i % 2), 88, 8, -108, 0, true});
                }
            }
            if (t <= 550 && t % 10 == 0) {
                spawn(b, (Object){RIGHT, FLOOR_Y - 30, 10, 44, -180, 0, false});
            }
            break;
        case 3: {
            const int holes[] = {284, 380, 350, 262, 307, 330};
            if (t > 600 || t % 120) {
                break;
            }
            int n = t / 120;
            if (n % 2 == 0) {
                pair(b, holes[n], 54, n == 2 ? 214 : -214);
            } else {
                int x = holes[n], v = n == 3 ? -118 : 118;
                int y = v < 0 ? FLOOR_Y : TOP - 10;
                spawn(b, (Object){LEFT - 12, y, x - LEFT - 32, 10, 0, v, false});
                spawn(b, (Object){x + 44, y, RIGHT - x - 32, 10, 0, v, false});
            }
            break;
        }
    }
}

static void begin_wave(Battle *b) {
    enter(b, DODGE);
    b->wave = b->choice == FIGHT ? b->turn % WAVE_COUNT : FILLER;
    b->blue = (b->wave == 0 || b->wave == 2);
    b->x = 320;
    b->y = 319;
    b->vy = 0;
    b->grace = b->jump_buffer = b->jump_boost = b->cooldown = b->pool.count = 0;
    b->grounded = false;
    schedule(b);
}

static void advance_objects(Battle *b) {
    Pool *p = &b->pool;
    for (int i = 0; i < p->count;) {
        Object *o = &p->data[i];
        o->x += o->vx / HZ;
        o->y += o->vy / HZ;
        if ((o->vx < 0 && o->x + o->w <= LEFT) || (o->vx > 0 && o->x >= RIGHT) ||
            (o->vy < 0 && o->y + o->h <= TOP) || (o->vy > 0 && o->y >= FLOOR_Y)) {
            *o = p->data[--p->count];
        } else {
            ++i;
        }
    }
}

static void move_soul(Battle *b, Input in) {
    float step = (in.focus ? 87.0f : 176.0f) / HZ;
    if (!b->blue && in.dx && in.dy) {
        step *= 0.707107f;
    }
    float x = b->x + step * in.dx;
    if (b->blue) {
        if (b->grounded) {
            b->grace = 8;
        } else if (b->grace) {
            --b->grace;
        }
        if (in.jump) {
            b->jump_buffer = 11;
        } else if (b->jump_buffer) {
            --b->jump_buffer;
        }
        if (b->jump_buffer && b->grace) {
            b->jump_buffer = b->grace = 0;
            b->vy = -110;
            b->jump_boost = HZ / 10;
            b->jump_cut = false;
        }
        // После отпускания повторное нажатие в воздухе не продлевает прыжок.
        if (in.dy >= 0 && b->vy < 0) {
            b->jump_boost = 0;
            b->jump_cut = true;
        }
        if (b->jump_boost) {
            b->vy -= 2400.0f / HZ;
            --b->jump_boost;
        } else {
            float gravity = b->vy < 0 && b->jump_cut ? 2500.0f : 1050.0f;
            b->vy += gravity / HZ;
        }
        float y = b->y + b->vy / HZ;
        b->grounded = false;
        // Снизу сквозь платформу можно прыгнуть.
        for (int i = 0; i < b->pool.count; ++i) {
            Object o = b->pool.data[i];
            if (o.platform && x + 5 > o.x && x - 5 < o.x + o.w && b->y + 8 <= o.y && y + 8 >= o.y &&
                b->vy >= 0) {
                y = o.y - 8;
                b->grounded = true;
                x += o.vx / HZ;
                break;
            }
        }
        if (y >= FLOOR_Y - 8) {
            b->grounded = true;
        }
        if (b->grounded || y < TOP + 8) {
            b->vy = 0;
            b->jump_boost = 0;
        }
        b->y = clamp(y, TOP + 8, FLOOR_Y - 8);
    } else {
        b->y = clamp(b->y + in.dy * step, TOP + 8, FLOOR_Y - 8);
    }
    b->x = clamp(x, LEFT + 8, RIGHT - 8);
}

static void update_karma(Battle *b) {
    if (b->touching) {
        b->kr_heat = KR_FADE;
    } else if (b->kr_heat) {
        --b->kr_heat;
    }
    if (!b->karma) {
        return;
    }

    // Храним доли урона, чтобы смена скорости не сбрасывала прогресс.
    b->drain += KR_SLOW * KR_FADE + (KR_FAST - KR_SLOW) * b->kr_heat;
    if (b->drain >= HZ * KR_FADE) {
        b->drain -= HZ * KR_FADE;
        --b->hp;
        --b->karma;
        if (!b->karma) {
            b->drain = 0;
        }
    }
}

static void contact(Battle *b) {
    --b->hp;
    b->karma = (int)clamp(b->karma + 4, 0, b->hp > 0 ? fminf(32, b->hp - 1) : 0);
    b->cooldown = 10;
    if (!b->hp) {
        b->cues |= 1u << S_CRACK;
        enter(b, DEAD);
    }
}

Beam beam_at(int tick) {
    int t = tick % SHOT_TICKS - CHARGE_TICKS;
    if (t < 0 || t >= FIRE_TICKS) {
        return (Beam){0};
    }
    if (t < BEAM_PEAK) {
        float u = t / (float)BEAM_PEAK;
        return (Beam){2 + (int)roundf(17 * u * (2 - u)), 255};
    }
    float u = (t - BEAM_PEAK) / (float)(FIRE_TICKS - BEAM_PEAK);
    float fade = 1 - u * u * (3 - 2 * u);
    int radius = (int)roundf(19 * (1 - u * u));
    return (Beam){radius, (int)roundf(255 * fade)};
}

static bool touches_attack(const Battle *b) {
    if (b->wave == 4) {
        Beam beam = beam_at(b->tick);
        if (beam.opacity >= 20 && fabsf(b->y - b->beam_y) < beam.radius + 5) {
            return true;
        }
    }
    for (int i = 0; i < b->pool.count; ++i) {
        Object o = b->pool.data[i];
        if (o.platform) {
            continue;
        }
        float dx = b->x - clamp(b->x, o.x + 1, o.x + o.w - 1);
        float dy = b->y - clamp(b->y, o.y + 1, o.y + o.h - 1);
        if (dx * dx + dy * dy < 25) {
            return true;
        }
    }
    return false;
}

// После использования оставшиеся предметы сдвигаются в начало списка.
int item_at(const Battle *b, int slot) {
    for (int i = 0; i < 4; ++i) {
        if ((b->inventory & (1u << i)) && slot-- == 0) {
            return i;
        }
    }
    return -1;
}

static void select_item(Battle *b, bool vertical) {
    for (int slot = 0; slot < 4; ++slot) {
        if (item_at(b, slot) != b->item) {
            continue;
        }
        int target = item_at(b, slot ^ (vertical ? 2 : 1));
        if (target >= 0) {
            b->item = target;
            b->cues |= 1u << S_MOVE;
        }
        return;
    }
}

static void reveal(Battle *b, const char *text, int speed, Cue voice) {
    char c = text[b->revealed];
    if (!c || (b->tick - 1) % speed) {
        return;
    }
    if (c != ' ' && c != '\n' && b->revealed % 2 == 0) {
        b->cues |= 1u << voice;
    }
    ++b->revealed;
}

static void start_result(Battle *b) {
    enter(b, RESULT);
    if (b->choice == ITEM) {
        snprintf(b->message, sizeof b->message, "* You ate the %s.\n* You recovered %d HP.",
                 food_names[b->item], b->healed);
    } else if (b->choice == ACT) {
        snprintf(b->message, sizeof b->message, "%s", check_text);
    }
    if (b->choice != FIGHT) {
        b->revealed = 1;
    }
}

static void update_message(Battle *b, Input in) {
    bool done = !b->message[b->revealed];
    if ((b->choice == ITEM && b->tick >= MEAL_TICKS) || (in.ok && done)) {
        begin_wave(b);
    } else if (in.ok || in.back) {
        b->revealed = (int)strlen(b->message);
    } else {
        reveal(b, b->message, MEAL_SPEED, S_TEXT);
    }
}

static void talk(Battle *b, Input in) {
    const Speech *line = speech_at(b->turn, b->page);
    if (!line) {
        begin_wave(b);
        return;
    }
    if ((in.ok || in.back) && line->text[b->revealed]) {
        b->revealed = (int)strlen(line->text);
    } else if (in.ok) {
        if (speech_at(b->turn, b->page + 1)) {
            ++b->page;
            enter(b, TALK);
        } else {
            begin_wave(b);
        }
    } else {
        reveal(b, line->text, SPEECH_SPEED, S_SANS);
    }
}

static void finish_swing(Battle *b) {
    if (!b->enemy.hp) {
        b->cues |= 1u << S_VAPORIZE;
        enter(b, FADING);
    } else if (final_choice(b)) {
        enter(b, MENU);
    } else if (b->rules.story) {
        b->page = 0;
        enter(b, TALK);
    } else {
        begin_wave(b);
    }
}

static void confirm(Battle *b) {
    b->miss = b->hit = false;
    b->last_hit = (Damage){0};
    switch (b->choice) {
        case FIGHT:
            b->aim_x = 43;
            enter(b, AIM);
            return;
        case ITEM: {
            const int heal[] = {45, 45, MAX_HP, 60};
            if (!b->inventory) {
                enter(b, MENU);
                return;
            }
            b->healed = (int)clamp(heal[b->item], 0, MAX_HP - b->hp);
            b->hp += b->healed;
            b->karma = b->drain = b->kr_heat = 0;
            b->inventory &= ~(1u << b->item);
            b->cues |= 1u << S_HEAL;
            break;
        }
        case MERCY:
            if (b->turn >= b->rules.dodge_turns) {
                b->cues = 1u << S_SPARE;
                enter(b, WON);
            } else {
                begin_wave(b);
            }
            return;
        case ACT:
            enter(b, ACT_LIST);
            return;
    }
    start_result(b);
}

void battle_step(Battle *b, Input in) {
    ++b->clock;
    ++b->tick;
    b->cues = 0;
    int move = in.move ? in.move : in.row;
    bool was_touching = b->touching;
    b->touching = false;
    switch (b->phase) {
        case MENU:
            if (move) {
                b->cues |= 1u << S_MOVE;
                if (final_choice(b)) {
                    b->choice = b->choice == MERCY ? FIGHT : MERCY;
                } else {
                    b->choice = (Command)(((int)b->choice + move + 4) % 4);
                }
            }
            reveal(b, menu_text(b->turn, final_choice(b)), MEAL_SPEED, S_TEXT);
            if (in.ok) {
                b->cues |= 1u << S_OK;
                b->item = b->inventory ? item_at(b, 0) : 0;
                enter(b, SELECT_ACTION);
            }
            break;
        case SELECT_ACTION:
            if (in.back) {
                b->cues |= 1u << S_MOVE;
                enter(b, MENU);
            } else if (in.ok) {
                b->cues |= 1u << S_OK;
                confirm(b);
            } else if (b->choice == ITEM && b->inventory && move) {
                select_item(b, !in.move);
            }
            break;
        case ACT_LIST:
            if (in.back) {
                b->cues |= 1u << S_MOVE;
                enter(b, SELECT_ACTION);
            } else if (in.ok) {
                b->cues |= 1u << S_OK;
                start_result(b);
            }
            break;
        case TALK:
            talk(b, in);
            break;
        case AIM:
            b->aim_x = 43 + b->tick * 554 / AIM_TICKS;
            if (in.ok || b->tick >= AIM_TICKS) {
                b->hit = abs(b->aim_x - WIDTH / 2) <= b->rules.hit_window &&
                         b->turn >= b->rules.dodge_turns;
                b->miss = !b->hit;
                b->cues |= 1u << S_SWING;
                enter(b, RESULT);
            }
            break;
        case RESULT:
            if (b->choice == FIGHT) {
                if (b->hit && b->tick == IMPACT_TICK) {
                    b->last_hit = health_damage(&b->enemy, b->rules.attack_power);
                    b->cues |= 1u << S_HIT;
                }
                if (b->tick >= SWING_TICKS) {
                    finish_swing(b);
                }
            } else {
                update_message(b, in);
            }
            break;
        case DODGE:
            schedule(b);
            advance_objects(b);
            move_soul(b, in);
            b->touching = touches_attack(b);
            if (b->touching && !was_touching) {
                b->cues |= 1u << S_HURT;
            }
            if (b->cooldown) {
                --b->cooldown;
            } else if (b->touching) {
                contact(b);
            }
            if (b->phase == DODGE && b->tick >= (b->wave == FILLER ? FILLER_TICKS : WAVE_TICKS)) {
                if (b->wave != FILLER) {
                    ++b->turn;
                }
                if (final_choice(b)) {
                    b->choice = MERCY;
                }
                b->pool.count = 0;
                enter(b, MENU);
            }
            break;
        case FADING:
            if (b->tick >= FADE_TICKS) {
                enter(b, WON);
            }
            break;
        case DEAD:
            if (b->tick == 45) {
                b->cues |= 1u << S_BREAK;
            }
            if (in.ok && b->tick > 60) {
                battle_start(b, b->rules);
            }
            break;
        case WON:
            if (in.ok && b->tick > 30) {
                battle_start(b, b->rules);
            }
            break;
    }
    if (b->phase != DODGE) {
        b->touching = false;
    }
    if (b->phase != DEAD && b->phase != WON && b->phase != FADING) {
        update_karma(b);
    }
}
