#ifndef BATTLE_H
#define BATTLE_H
#include <stdbool.h>
#include <stdint.h>
#include "dialogue.h"
#include "health.h"

enum {
    WIDTH = 640,
    HEIGHT = 480,
    HZ = 120,
    LEFT = 136,
    RIGHT = 504,
    TOP = 254,
    FLOOR_Y = 385,
    MAX_HP = 92,
    CAPACITY = 96,
    WAVE_COUNT = SPEECH_COUNT,
    FILLER = WAVE_COUNT,
    FILLER_TICKS = 540,
    AIM_TICKS = 168,
    WAVE_TICKS = 840,
    SWING_TICKS = 156,
    SHOT_TICKS = 280,
    IMPACT_TICK = 21,
    BAR_DELAY = 12,
    BAR_TICKS = 72,
    FADE_TICKS = 132,
    MEAL_SPEED = 3,
    MEAL_TICKS = 2 * HZ,
    CHARGE_TICKS = 90,
    FIRE_TICKS = 72,
    BEAM_PEAK = 18,
    KR_FADE = HZ / 2,
    KR_FAST = 10,
    KR_SLOW = 2
};

typedef enum { MENU, SELECT_ACTION, ACT_LIST, AIM, RESULT, TALK, DODGE, FADING, DEAD, WON } Phase;

typedef enum { FIGHT, ACT, ITEM, MERCY } Command;

typedef struct {
    int dx, dy;    // зажатые направления, от -1 до 1
    int move, row; // нажатия по горизонтали и вертикали
    bool ok, back, jump, focus;
} Input;

typedef struct {
    float x, y, w, h, vx, vy;
    bool platform;
} Object;

typedef struct {
    Object data[CAPACITY];
    int count;
} Pool;

typedef struct {
    int enemy_hp, attack_power;
    int dodge_turns, hit_window;
    bool story;
} BattleRules;

typedef struct {
    BattleRules rules;
    Health enemy;
    Damage last_hit;
    char message[96];
    int revealed, page;
    Phase phase;
    int tick, turn, wave, item, hp, healed, karma, cooldown, drain;
    unsigned clock, inventory, cues;
    int beam_y, kr_heat;
    Command choice;
    float x, y, vy;
    int grace, jump_buffer, jump_boost, aim_x;
    bool touching, jump_cut, grounded, blue, hit, miss;
    Pool pool;
} Battle;

typedef struct {
    int radius, opacity;
} Beam;

Beam beam_at(int tick);
bool final_choice(const Battle *b);
int item_at(const Battle *b, int slot);
bool battle_start(Battle *b, BattleRules rules);
void battle_init(Battle *b);
void battle_step(Battle *b, Input in);
void render(const Battle *b, uint32_t *pixels);
#endif
