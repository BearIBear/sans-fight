#include "battle.h"
#include "render.h"
#include "arena.h"
#include "audio.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

static uint32_t pixels[WIDTH * HEIGHT];
static const Input ok = {.ok = true}, back = {.back = true}, next = {.move = 1};

static void advance(Battle *b, int steps) {
    for (int i = 0; i < steps; ++i) {
        battle_step(b, (Input){0});
    }
}

static void read_group(Battle *b) {
    const int pages[] = {6, 3, 2, 1, 3};
    int turn = b->turn;
    for (int i = 0; i < pages[turn]; ++i) {
        const Speech *line = speech_at(turn, i);
        assert(line && b->phase == TALK && b->page == i && !b->revealed);
        advance(b, 1);
        assert(b->cues & (1u << S_SANS));
        battle_step(b, back);
        assert(b->revealed == (int)strlen(line->text));
        render(b, pixels);
        battle_step(b, ok);
    }
    assert(!speech_at(turn, pages[turn]));
    assert(b->phase == DODGE && b->turn == turn && b->wave == turn);
}

static void test_dialogues(void) {
    assert(!speech_at(-1, 0) && !speech_at(0, -1) && !speech_at(5, 0));
    for (int i = 0; i < SPEECH_COUNT; ++i) {
        Battle b;
        battle_init(&b);
        b.turn = i;
        battle_step(&b, ok);
        battle_step(&b, ok);
        advance(&b, 83);
        battle_step(&b, ok);
        advance(&b, SWING_TICKS);
        read_group(&b);
    }
}

static void test_menu(void) {
    Battle b;
    battle_init(&b);
    battle_step(&b, (Input){.move = -1});
    assert(b.choice == MERCY);
    battle_step(&b, ok);
    battle_step(&b, back);
    assert(b.phase == MENU);
    battle_step(&b, next);
    assert(b.choice == FIGHT);
    battle_step(&b, ok);
    battle_step(&b, ok);
    assert(b.phase == AIM);
    advance(&b, AIM_TICKS);
    assert(b.phase == RESULT && b.miss);
    advance(&b, SWING_TICKS);
    read_group(&b);
    assert(b.phase == DODGE && b.blue);
    advance(&b, WAVE_TICKS);
    assert(b.hp < MAX_HP && b.hp > 0 && b.turn == 1 && b.phase == MENU);
    b.choice = ACT;
    battle_step(&b, ok);
    battle_step(&b, ok);
    assert(b.phase == ACT_LIST);
    battle_step(&b, back);
    assert(b.phase == SELECT_ACTION);
    battle_step(&b, ok);
    battle_step(&b, ok);
    assert(b.phase == RESULT && !strcmp(b.message, "* Sans - 1 ATK 1 DEF\n  The easiest enemy."));
    battle_step(&b, ok);
    assert(b.phase == RESULT);
    battle_step(&b, ok);
    assert(!b.blue && b.phase == DODGE && b.wave == FILLER);
    advance(&b, FILLER_TICKS);
    assert(b.phase == MENU && b.turn == 1);
    b.choice = MERCY;
    battle_step(&b, ok);
    battle_step(&b, ok);
    assert(b.phase == DODGE && b.wave == FILLER && !(b.cues & (1u << S_SPARE)));
    advance(&b, FILLER_TICKS);
    assert(b.phase == MENU && b.turn == 1);
}

static void test_items(void) {
    Battle b;
    const Input down = {.row = 1}, up = {.row = -1}, left = {.move = -1};
    battle_init(&b);
    b.choice = ITEM;
    battle_step(&b, ok);
    assert(b.item == 0);
    battle_step(&b, down);
    assert(b.item == 2);
    battle_step(&b, next);
    assert(b.item == 3);
    battle_step(&b, up);
    assert(b.item == 1);
    battle_step(&b, left);
    assert(b.item == 0);
    battle_step(&b, back);
    assert(b.phase == MENU && b.inventory == 15);
    b.hp = 11;
    b.karma = 4;
    battle_step(&b, ok);
    battle_step(&b, next);
    battle_step(&b, ok);
    assert(b.hp == 56 && b.healed == 45 && !b.karma && b.inventory == 13);
    assert(b.phase == RESULT && (b.cues & (1u << S_HEAL)));
    assert(item_at(&b, 0) == 0 && item_at(&b, 1) == 2 && item_at(&b, 2) == 3);
    assert(item_at(&b, 3) == -1);
    advance(&b, 2 * HZ - 1);
    assert(b.phase == RESULT);
    battle_step(&b, ok);
    assert(b.phase == DODGE);
    b.phase = MENU;
    battle_step(&b, ok);
    battle_step(&b, down);
    assert(b.item == 3);
    b.hp = 5;
    battle_step(&b, ok);
    assert(b.hp == 65 && b.healed == 60 && b.inventory == 5);
    b.phase = MENU;
    battle_step(&b, ok);
    battle_step(&b, ok);
    assert(b.hp == 92 && b.healed == 27 && b.inventory == 4);
    b.hp = 3;
    b.karma = 2;
    b.phase = MENU;
    battle_step(&b, ok);
    assert(b.item == 2);
    battle_step(&b, ok);
    assert(!b.inventory && b.hp == 92 && b.healed == 89 && !b.karma);
    b.phase = MENU;
    battle_step(&b, ok);
    render(&b, pixels);
    battle_step(&b, ok);
    assert(b.phase == MENU && b.hp == 92);
    for (unsigned mask = 1; mask < 16; ++mask) {
        battle_init(&b);
        b.inventory = mask;
        b.choice = ITEM;
        battle_step(&b, ok);
        for (int i = 0; i < 4; ++i) {
            assert(b.inventory & (1u << b.item));
            render(&b, pixels);
            battle_step(&b, i % 2 ? down : next);
        }
        battle_step(&b, ok);
        assert(b.healed == 0 && b.hp == 92);
        assert(b.inventory == (mask & ~(1u << b.item)));
    }
}

static void test_meal_text(void) {
    Battle b;
    battle_init(&b);
    b.choice = ITEM;
    b.hp = 77;
    battle_step(&b, ok);
    battle_step(&b, ok);
    assert(b.hp == 92 && b.healed == 15 && b.revealed == 1);
    assert(!strcmp(b.message, "* You ate the SnowPiece.\n* You recovered 15 HP."));
    render(&b, pixels);
    assert(pixels[278 * WIDTH + 84] == 0xff000000u);
    advance(&b, MEAL_SPEED + 1);
    assert(b.cues & (1u << S_TEXT));
    assert(b.revealed == 3);
    render(&b, pixels);
    assert(pixels[278 * WIDTH + 84] == 0xffffffffu);
    advance(&b, MEAL_SPEED);
    assert(b.revealed == 4);
    battle_step(&b, ok);
    assert(b.phase == RESULT && (int)strlen(b.message) == b.revealed);
    render(&b, pixels);
    assert(pixels[310 * WIDTH + 84] == 0xffffffffu);
    battle_step(&b, ok);
    assert(b.phase == DODGE && b.wave == FILLER && b.inventory == 14 && b.hp == 92);
}

static void test_health(void) {
    Health target = health_full(80);
    Damage d = health_damage(&target, 25);
    assert(d.before == 80 && d.after == 55 && d.amount == 25 && target.hp == 55);
    assert(health_display(d, -1, 50) == 80);
    assert(health_display(d, 20, 50) == 70);
    assert(health_display(d, 51, 50) == 55);
    assert(health_display(d, 0, 0) == 55);
    assert(health_damage(&target, -2).amount == 0 && target.hp == 55);
    assert(health_damage(&target, 0).amount == 0 && target.hp == 55);
    d = health_damage(&target, INT_MAX);
    assert(!target.hp && d.amount == 55);
    assert(health_damage(&target, 4).amount == 0);
    target = health_full(INT_MAX);
    d = health_damage(&target, INT_MAX);
    assert(health_display(d, 100, 200) == INT_MAX / 2 + 1);
}

// Отрицательная ширина означает, что полосы на экране нет
static void check_bar(const Battle *b, int green) {
    render(b, pixels);
    for (int y = 60; y < 72; ++y) {
        for (int x = 0; x < 164; ++x) {
            uint32_t color = green < 0 ? 0xff000000u : x < green ? 0xff00ff00u : 0xff0000ffu;
            assert(pixels[y * WIDTH + 238 + x] == color);
        }
    }
}

static void center_attack(Battle *b) {
    assert(b->phase == MENU && b->choice == FIGHT);
    check_bar(b, -1);
    battle_step(b, ok);
    check_bar(b, -1);
    battle_step(b, ok);
    check_bar(b, -1);
    advance(b, AIM_TICKS / 2 - 1);
    battle_step(b, ok);
    assert(b->phase == RESULT && b->aim_x == WIDTH / 2);
}

static void test_custom_battle(void) {
    Battle b;
    BattleRules rules = {.enemy_hp = 40, .attack_power = 15, .dodge_turns = 0, .hit_window = 3};
    assert(!battle_start(&b, (BattleRules){0}));
    BattleRules invalid = rules;
    invalid.story = true;
    assert(!battle_start(&b, invalid));
    invalid = rules;
    invalid.hit_window = -1;
    assert(!battle_start(&b, invalid));
    assert(battle_start(&b, rules));
    for (int i = 0; i < 3; ++i) {
        int initial = 40 - 15 * i;
        center_attack(&b);
        assert(b.hit && b.enemy.hp == initial);
        advance(&b, IMPACT_TICK);
        assert(b.last_hit.amount == (i == 2 ? 10 : 15));
        int left = initial - b.last_hit.amount;
        check_bar(&b, 164 * initial / 40);
        advance(&b, BAR_DELAY + BAR_TICKS);
        check_bar(&b, 164 * left / 40);
        advance(&b, SWING_TICKS - b.tick);
        assert(b.enemy.hp == left);
        check_bar(&b, -1);
        if (!left) {
            break;
        }
        assert(b.phase == DODGE && !(b.cues & (1u << S_VAPORIZE)));
        advance(&b, WAVE_TICKS);
        assert(b.phase == MENU && b.enemy.hp == left);
    }
    assert(b.phase == FADING && !b.enemy.hp);
    advance(&b, FADE_TICKS + 31);
    assert(b.phase == WON);
    battle_step(&b, ok);
    assert(b.phase == MENU && b.enemy.hp == 40 && b.rules.attack_power == 15);
}

static void test_defeat(void) {
    Battle b;
    battle_init(&b);
    b.turn = WAVE_COUNT;
    center_attack(&b);
    advance(&b, IMPACT_TICK - 1);
    assert(b.enemy.hp == 999);
    check_bar(&b, -1);
    advance(&b, 1);
    assert(!b.enemy.hp && b.last_hit.amount == 999 && b.cues == (1u << S_HIT));
    check_bar(&b, 164);
    advance(&b, BAR_DELAY + BAR_TICKS / 2);
    check_bar(&b, 82);
    assert(pixels[20 * WIDTH + 320] == 0xff0000ffu);
    advance(&b, BAR_TICKS / 2);
    check_bar(&b, 0);
    advance(&b, SWING_TICKS - b.tick);
    assert(b.phase == FADING && b.cues == (1u << S_VAPORIZE));
    check_bar(&b, -1);
    assert(pixels[96 * WIDTH + 320] == 0xffffffffu);
    for (int i = 0; i < FADE_TICKS / 2; ++i) {
        advance(&b, 1);
        assert(!(b.cues & (1u << S_VAPORIZE)));
    }
    render(&b, pixels);
    assert(pixels[96 * WIDTH + 320] == 0xff808080u);
    while (b.phase == FADING && b.tick < FADE_TICKS) {
        advance(&b, 1);
        assert(!(b.cues & (1u << S_VAPORIZE)));
    }
    render(&b, pixels);
    assert(b.phase == WON && !b.enemy.hp && pixels[96 * WIDTH + 320] == 0xff000000u);
    advance(&b, 31);
    battle_step(&b, ok);
    assert(b.enemy.hp == 999 && b.phase == MENU && !b.last_hit.amount);
}

static void test_endings(void) {
    Battle b;
    battle_init(&b);
    b.phase = DODGE;
    b.x = 320;
    b.y = FLOOR_Y - 8;
    b.hp = 1;
    for (int i = 0; i < SWING_TICKS + WAVE_TICKS; ++i) {
        advance(&b, 1);
        assert(!(b.cues & (1u << S_VAPORIZE)));
    }
    assert(b.phase == DEAD && b.hp == 0);
    battle_step(&b, ok);
    assert(b.phase == MENU && b.hp == MAX_HP);
    b.turn = WAVE_COUNT;
    b.choice = MERCY;
    battle_step(&b, next);
    assert(b.choice == FIGHT);
    battle_step(&b, ok);
    battle_step(&b, ok);
    advance(&b, AIM_TICKS + SWING_TICKS);
    assert(b.phase == MENU && final_choice(&b));
    battle_step(&b, next);
    assert(b.choice == MERCY);
    battle_step(&b, ok);
    battle_step(&b, ok);
    assert(b.phase == WON && b.enemy.hp == 999);
    assert(b.cues == (1u << S_SPARE));
    advance(&b, 1);
    assert(!b.cues);
    assert(!(b.cues & (1u << S_VAPORIZE)));
    check_bar(&b, -1);
    render(&b, pixels);
    assert(pixels[96 * WIDTH + 320] == 0xffffffffu);
    advance(&b, 40);
    battle_step(&b, ok);
    assert(b.phase == MENU && b.turn == 0);
}

static void test_hurt_audio(void) {
    enum { BLOCK = SAMPLE_RATE / HZ };

    int16_t block[BLOCK];
    HurtPlayer p = {0};
    Clip clip = clips[S_HURT];

    // Короткое касание должно проиграть исходный звук целиком
    for (unsigned i = 0; i < clip.length + BLOCK; i += BLOCK) {
        hurt_render(&p, i == 0, i == 0, block, BLOCK);
        for (unsigned j = 0; j < BLOCK; ++j) {
            int16_t expected = i + j < clip.length ? (int16_t)(clip.samples[i + j] * clip.gain) : 0;
            assert(block[j] == expected);
        }
    }
    assert(!p.current.active);

    // Запрос на старт сохраняется, даже если на момент вывода уже нет контакта
    hurt_render(&p, true, false, block, BLOCK);
    assert(p.current.active && p.current.pos == BLOCK);
    hurt_render(&p, true, true, block, BLOCK);
    for (int i = 0; i < 3 * HZ; ++i) {
        hurt_render(&p, false, true, block, BLOCK);
        int peak = 0;
        for (int j = 0; j < BLOCK; ++j) {
            if (abs(block[j]) > peak) {
                peak = abs(block[j]);
            }
        }
        assert(peak > 100 && p.current.active);
    }
    hurt_render(&p, false, false, block, BLOCK);
    assert(p.current.active);
    for (int i = 0; i < HZ; ++i) {
        hurt_render(&p, false, false, block, BLOCK);
    }
    assert(!p.current.active);
    for (int j = 0; j < BLOCK; ++j) {
        assert(!block[j]);
    }

    // Отпускаем в середине склейки и проверяем повторный вход
    p = (HurtPlayer){0};
    for (int i = 0; i < 16; ++i) {
        hurt_render(&p, i == 0, true, block, BLOCK);
    }
    assert(p.current.blending);
    hurt_render(&p, false, false, block, BLOCK);
    assert(!p.current.blending && p.current.active);
    hurt_render(&p, true, true, block, BLOCK);
    assert(!p.fade && p.current.pos == BLOCK);
}

static void test_pool(void) {
    Battle b;
    battle_init(&b);
    b.phase = DODGE;
    arena_start(&b, WAVE_GAPS);

    // Обе вышедшие кости должны исчезнуть за один шаг
    b.pool.count = 3;
    b.pool.data[0] = (Object){LEFT - 20, TOP, 10, 40, -120, 0, false};
    b.pool.data[1] = (Object){200, TOP, 10, 40, 120, 0, false};
    b.pool.data[2] = (Object){RIGHT + 20, TOP, 10, 40, 120, 0, false};
    battle_step(&b, (Input){0});
    assert(b.pool.count == 1 && b.pool.data[0].x == 201);

    // На шаге 100 появится пара, а свободных мест нет
    for (int i = 0; i < CAPACITY; ++i) {
        b.pool.data[i] = (Object){200, TOP, 10, 40, 0, 0, false};
    }
    b.pool.count = CAPACITY;
    b.tick = 99;
    battle_step(&b, (Input){0});
    assert(b.pool.count == CAPACITY);
    assert(b.pool.data[CAPACITY - 1].x == 200);
}

static void test_last_tick(void) {
    Battle b;
    battle_init(&b);
    b.phase = DODGE;
    arena_start(&b, WAVE_GAPS);
    b.tick = WAVE_TICKS - 1;
    b.hp = 1;
    b.pool.count = 1;
    b.pool.data[0] = (Object){b.x - 5, b.y - 10, 10, 20, 0, 0, false};
    battle_step(&b, (Input){0});
    assert(b.phase == DEAD && b.turn == 0 && b.hp == 0);
}

static void test_collision(void) {
    Battle b;
    battle_init(&b);
    b.phase = DODGE;
    b.wave = WAVE_GAPS;
    b.tick = 601; // последняя пара костей уже прошла, новых не будет
    b.blue = false;
    b.x = 300;
    b.y = 350;
    b.pool.count = 1;
    b.pool.data[0] = (Object){295, 338, 10, 40, 0, 0, false};
    advance(&b, 1);
    assert(b.hp == 91 && b.karma == 4 && (b.cues & (1u << S_HURT)));
    assert(b.touching && b.kr_heat == KR_FADE);
    advance(&b, 11);
    assert(b.touching && b.hp == 89 && b.karma == 7);
    assert(!(b.cues & (1u << S_HURT)));
    b.pool.count = 0;
    int last = 0, gap = 0, drops = 0;
    for (int i = 1; i <= 3 * HZ; ++i) {
        int hp = b.hp;
        advance(&b, 1);
        assert(!b.touching && !(b.cues & (1u << S_HURT)));
        assert(b.kr_heat == (i < KR_FADE ? KR_FADE - i : 0));
        if (b.hp < hp) {
            assert(i - last >= gap);
            gap = i - last;
            last = i;
            ++drops;
        }
    }
    assert(gap == HZ / KR_SLOW && drops == 7 && b.hp == 82 && b.karma == 0);
    b.phase = MENU;
    b.karma = 4;
    advance(&b, HZ / 2);
    assert(b.hp == 81 && b.karma == 3 && !(b.cues & (1u << S_HURT)));
    b.phase = DODGE;
    b.pool.data[0] = (Object){295, 338, 10, 40, 0, 0, false};
    b.pool.count = 1;
    advance(&b, 1);
    assert(b.touching && b.kr_heat == KR_FADE && (b.cues & (1u << S_HURT)));
}

static float jump_height(int hold, bool press_again) {
    Battle b;
    battle_init(&b);
    b.phase = DODGE;
    b.wave = WAVE_JUMPS;
    b.x = 320;
    b.y = FLOOR_Y - 8;
    b.grounded = true;
    float height = 0;
    for (int t = 0; t < HZ; ++t) {
        bool again = press_again && t >= hold + 1;
        battle_step(&b, (Input){.dy = (t < hold || again) ? -1 : 0,
                                .jump = t == 0 || (again && t == hold + 1)});
        if (FLOOR_Y - 8 - b.y > height) {
            height = FLOOR_Y - 8 - b.y;
        }
        if (b.grounded) {
            return height;
        }
    }
    assert(0);
    return 0;
}

static void test_jump(void) {
    float tap = jump_height(2, false), short_jump = jump_height(6, false);
    float medium = jump_height(12, false), full = jump_height(60, false);
    assert(tap > 4 && tap < 8 && short_jump > 15 && short_jump < 21);
    assert(medium > 40 && medium < 52 && full > 75 && full < 84);
    assert(jump_height(6, true) == short_jump);
    assert(jump_height(0, false) > 0 && jump_height(0, false) < tap);
}

static void test_beam(void) {
    Battle b;
    battle_init(&b);
    b.phase = TALK;
    b.turn = 4;
    b.page = 2;
    b.revealed = (int)strlen(speech_at(4, 2)->text);
    battle_step(&b, ok);
    assert(b.wave == WAVE_BLASTERS && b.cues == (1u << S_BLASTER) && !b.blue);
    assert(clips[S_BLASTER].length == SHOT_TICKS * (SAMPLE_RATE / HZ));
    for (int i = 0; i < 3; ++i) {
        int start = i * SHOT_TICKS + CHARGE_TICKS;
        assert(!beam_at(start - 1).radius);
        assert(beam_at(start).radius == 2);
        assert(beam_at(start + BEAM_PEAK).radius == 19);
        for (int j = 1; j <= FIRE_TICKS; ++j) {
            Beam before = beam_at(start + j - 1), now = beam_at(start + j);
            if (j <= BEAM_PEAK) {
                assert(now.radius >= before.radius);
            } else {
                assert(now.radius <= before.radius);
            }
            assert(now.opacity <= before.opacity);
        }
        assert(!beam_at(start + FIRE_TICKS).opacity);
    }
    Battle edge = b;
    edge.y += 14;
    advance(&edge, CHARGE_TICKS);
    assert(!edge.touching);
    advance(&edge, BEAM_PEAK);
    assert(edge.touching);
    advance(&edge, FIRE_TICKS - BEAM_PEAK - 1);
    assert(!edge.touching);
    advance(&edge, SHOT_TICKS - CHARGE_TICKS - FIRE_TICKS + 1);
    assert(edge.cues == (1u << S_BLASTER));
    advance(&b, CHARGE_TICKS - 1);
    assert(b.hp == MAX_HP);
    battle_step(&b, (Input){0});
    assert(b.hp == MAX_HP - 1);
    assert(b.touching && b.cues == (1u << S_HURT));
    b.y = TOP + 10;
    advance(&b, HZ * 2);
    assert(!b.touching && !(b.cues & (1u << S_HURT)));
    assert(b.hp == MAX_HP - 5 && b.karma == 0);
}

static int head_center(const Battle *b) {
    render(b, pixels);
    for (int y = 85; y < 100; ++y) {
        for (int x = 100; x < 400; ++x) {
            if (pixels[y * WIDTH + x] == 0xffffffffu) {
                return x + 12;
            }
        }
    }
    return -1;
}

static void test_platform_edges(void) {
    Battle b;
    battle_init(&b);
    b.phase = DODGE;
    arena_start(&b, WAVE_PLATFORMS);
    b.pool.count = 2;
    b.pool.data[0] = (Object){LEFT - 40, 344, 88, 8, -108, 0, true};
    b.pool.data[1] = (Object){RIGHT - 40, 344, 88, 8, -108, 0, true};
    render(&b, pixels);
    for (int y = 344; y < 352; ++y) {
        assert(pixels[y * WIDTH + LEFT - 6] == 0xff000000u);
        assert(pixels[y * WIDTH + RIGHT + 5] == 0xff000000u);
    }
    assert(pixels[347 * WIDTH + LEFT] == 0xffffffffu);
    assert(pixels[347 * WIDTH + RIGHT - 1] == 0xffffffffu);
    assert(pixels[345 * WIDTH + LEFT] == 0xff000000u);
    assert(pixels[345 * WIDTH + RIGHT - 1] == 0xff000000u);
}

static void test_idle(void) {
    Battle b;
    battle_init(&b);
    int left = 320, right = 320, top = 91, bottom = 91;
    for (b.clock = 0; b.clock < 276; ++b.clock) {
        int x = head_center(&b);
        int y = 85;
        while (y < 100 && pixels[y * WIDTH + x] != 0xffffffffu) {
            ++y;
        }
        if (x < left) {
            left = x;
        }
        if (x > right) {
            right = x;
        }
        if (y < top) {
            top = y;
        }
        if (y > bottom) {
            bottom = y;
        }
    }
    assert(left == 318 && right == 322 && top == 90 && bottom == 92);
}

static void test_swing(void) {
    Battle b;
    battle_init(&b);
    b.phase = AIM;
    b.tick = 83;
    battle_step(&b, ok);
    assert(b.miss && b.cues == (1u << S_SWING));
    assert(b.enemy.hp == b.enemy.max_hp && !b.last_hit.amount);
    assert(head_center(&b) == 320);
    advance(&b, 25);
    assert(head_center(&b) < 225);
    check_bar(&b, -1);
    advance(&b, 50);
    head_center(&b);
    uint32_t bright = pixels[55 * WIDTH + 262];
    advance(&b, 28);
    head_center(&b);
    uint32_t dim = pixels[55 * WIDTH + 262];
    assert(bright > dim && dim > 0xff000000u);
    advance(&b, 45);
    assert(head_center(&b) > 310 && pixels[55 * WIDTH + 262] == 0xff000000u);
}

static void stress(void) {
    Battle b;
    battle_init(&b);
    srand(131);
    for (int i = 0; i < 100000; ++i) {
        Input in = {.dx = rand() % 3 - 1,
                    .dy = rand() % 3 - 1,
                    .move = rand() % 3 - 1,
                    .row = rand() % 3 - 1,
                    .ok = rand() % 8 == 0,
                    .back = rand() % 12 == 0,
                    .jump = rand() % 32 == 0};
        battle_step(&b, in);
        assert(b.hp >= 0 && b.hp <= MAX_HP && b.karma >= 0 && b.karma <= b.hp);
        assert(b.enemy.hp >= 0 && b.enemy.hp <= b.enemy.max_hp);
        assert(b.pool.count >= 0 && b.pool.count < CAPACITY);
        if (b.phase == DODGE) {
            assert(b.x >= LEFT + 8 && b.x <= RIGHT - 8);
            assert(b.y >= TOP + 8 && b.y <= FLOOR_Y - 8);
        }
        if (i % 43 == 0) {
            render(&b, pixels);
        }
    }
}
#ifdef USE_ASM
extern void fill32(uint32_t *dst, uint32_t c, size_t count);

static void test_fill(void) {
    for (int offset = 0; offset < 4; ++offset) {
        for (int n = 0; n < 257; ++n) {
            uint32_t a[264] = {0};
            fill32(a + offset + 1, 0xdeadbeef, n);
            for (int j = 0; j < 264; ++j) {
                assert(a[j] == (j > offset && j <= offset + n ? 0xdeadbeef : 0));
            }
        }
    }
}
#endif
int main(void) {
#ifdef USE_ASM
    test_fill();
#endif
    test_dialogues();
    test_menu();
    test_items();
    test_meal_text();
    test_health();
    test_custom_battle();
    test_defeat();
    test_endings();
    test_hurt_audio();
    test_pool();
    test_last_tick();
    test_collision();
    test_jump();
    test_platform_edges();
    test_idle();
    test_beam();
    test_swing();
    stress();
    puts("Tests passed");
    return 0;
}
