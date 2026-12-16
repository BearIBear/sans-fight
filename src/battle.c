#include "battle.h"
#include "audio.h"
#include "arena.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

_Static_assert((int)WAVE_COUNT == (int)SPEECH_COUNT, "Each wave needs a dialogue");

const Food foods[ITEM_COUNT] = {
    {"SnowPiece", 45},
    {"SnowPiece", 45},
    {"Pie", MAX_HP},
    {"Steak", 60},
};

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
    *b = (Battle){
        .rules = rules,
        .enemy = health_full(rules.enemy_hp),
        .hp = MAX_HP,
        .inventory = (1u << ITEM_COUNT) - 1,
        .blue = true,
    };
    return true;
}

void battle_init(Battle *b) {
    const BattleRules sans = {
        .enemy_hp = 999,
        .attack_power = 999,
        .dodge_turns = WAVE_COUNT,
        .hit_window = 29,
        .story = true,
    };
    battle_start(b, sans);
}

bool final_choice(const Battle *b) {
    return b->rules.story && b->turn >= SPEECH_COUNT;
}

static void begin_wave(Battle *b) {
    int wave = b->choice == FIGHT ? b->turn % WAVE_COUNT : FILLER;
    enter(b, DODGE);
    arena_start(b, wave);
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

    // Храним доли урона, чтобы смена скорости не сбрасывала прогресс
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
    // Отложенный урон оставляет хотя бы 1 HP
    int limit = b->hp > 0 ? b->hp - 1 : 0;
    if (limit > 32) {
        limit = 32;
    }
    b->karma += 4;
    if (b->karma > limit) {
        b->karma = limit;
    }
    b->cooldown = 10;
    if (!b->hp) {
        b->cues |= 1u << S_CRACK;
        enter(b, DEAD);
    }
}

static void update_wave(Battle *b, Input in) {
    bool was_touching = b->touching;
    b->touching = arena_step(b, in);
    if (b->touching && !was_touching) {
        b->cues |= 1u << S_HURT;
    }

    if (b->cooldown) {
        --b->cooldown;
    } else if (b->touching) {
        contact(b);
    }

    int duration = b->wave == FILLER ? FILLER_TICKS : WAVE_TICKS;
    // Смертельное попадание на последнем шаге тоже завершает бой
    if (b->phase == DEAD || b->tick < duration) {
        return;
    }
    if (b->wave != FILLER) {
        ++b->turn;
    }
    if (final_choice(b)) {
        b->choice = MERCY;
    }
    b->pool.count = 0;
    enter(b, MENU);
}

// После использования оставшиеся предметы сдвигаются в начало списка
int item_at(const Battle *b, int slot) {
    for (int i = 0; i < ITEM_COUNT; ++i) {
        if (!(b->inventory & (1u << i))) {
            continue;
        }
        if (slot == 0) {
            return i;
        }
        --slot;
    }
    return -1;
}

static void select_item(Battle *b, bool vertical) {
    for (int slot = 0; slot < ITEM_COUNT; ++slot) {
        if (item_at(b, slot) != b->item) {
            continue;
        }
        // В сетке 2 на 2 младший бит задаёт столбец, следующий задаёт ряд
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

static void start_message(Battle *b) {
    enter(b, RESULT);
    if (b->choice == ITEM) {
        snprintf(b->message, sizeof b->message, "* You ate the %s.\n* You recovered %d HP.",
                 foods[b->item].name, b->healed);
    } else if (b->choice == ACT) {
        snprintf(b->message, sizeof b->message, "%s", check_text);
    }
    b->revealed = 1;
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

static void confirm_choice(Battle *b) {
    b->miss = false;
    b->hit = false;
    b->last_hit = (Damage){0};
    switch (b->choice) {
        case FIGHT:
            b->aim_x = AIM_MARGIN;
            enter(b, AIM);
            return;

        case ITEM: {
            if (!b->inventory) {
                enter(b, MENU);
                return;
            }
            int missing = MAX_HP - b->hp;
            int heal = foods[b->item].heal;
            b->healed = heal < missing ? heal : missing;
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
    start_message(b);
}

static void update_menu(Battle *b, Input in, int move) {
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
}

void battle_step(Battle *b, Input in) {
    ++b->clock;
    ++b->tick;
    b->cues = 0;
    int move = in.move ? in.move : in.row;

    switch (b->phase) {
        case MENU:
            update_menu(b, in, move);
            break;

        case SELECT_ACTION:
            if (in.back) {
                b->cues |= 1u << S_MOVE;
                enter(b, MENU);
            } else if (in.ok) {
                b->cues |= 1u << S_OK;
                confirm_choice(b);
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
                start_message(b);
            }
            break;

        case TALK:
            talk(b, in);
            break;

        case AIM:
            b->aim_x = AIM_MARGIN + b->tick * (WIDTH - 2 * AIM_MARGIN) / AIM_TICKS;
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
            update_wave(b, in);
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
