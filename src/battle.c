#include "battle.h"
#include "audio.h"
#include <math.h>
#include <stdlib.h>

static void enter(Battle *b, Phase phase) {
    b->phase = phase;
    b->tick = 0;
}

void battle_init(Battle *b) {
    *b = (Battle){ .hp = MAX_HP, .inventory = 7, .blue = true };
}

static float clamp(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

// При удалении переносим последний объект на свободное место.
static void spawn(Battle *b, Object obj) {
    Pool *p = &b->pool;
    if (p->count < CAPACITY) p->data[p->count++] = obj;
}

static void pair(Battle *b, int center, int gap, int speed) {
    float x = speed < 0 ? RIGHT : LEFT - 10;
    float upper = center - gap / 2, lower = center + gap / 2;
    spawn(b, (Object){ x, TOP-12, 10, upper-TOP+12, speed, 0, false });
    spawn(b, (Object){ x, lower, 10, FLOOR_Y-lower+12, speed, 0, false });
}

static void schedule(Battle *b) {
    int t = b->tick;
    switch (b->wave) {
    case 0:
        if (t <= 600 && t % 120 == 0) {
            int n = t / 120;
            for (int i=0; i<=n%3; ++i)
                spawn(b, (Object){ RIGHT+15*i, FLOOR_Y-24-9*(n%2), 10, 48, -193, 0, false });
        }
        break;
    case 1: {
        const int centers[] = {320, 285, 347, 310, 350, 286, 324};
        if (t <= 600 && t%100 == 0) pair(b, centers[t/100], 52, -201);
        break;
    }
    case 2:
        if (t == 0) {
            for (int i=0; i<10; ++i)
                spawn(b, (Object){ LEFT-150+i*140, 344-18*(i%2), 88, 8, -108, 0, true });
        }
        if (t <= 550 && t%10 == 0)
            spawn(b, (Object){ RIGHT, FLOOR_Y-30, 10, 44, -180, 0, false });
        break;
    case 3: {
        const int holes[] = { 284, 380, 350, 262, 307, 330 };
        if (t > 600 || t%120) break;
        int n = t/120;
        if (n%2 == 0) pair(b, holes[n], 54, n == 2 ? 214 : -214);
        else {
            int x = holes[n], v = n == 3 ? -118 : 118;
            int y = v < 0 ? FLOOR_Y : TOP-10;
            spawn(b, (Object){ LEFT-12, y, x-LEFT-32, 10, 0, v, false });
            spawn(b, (Object){ x+44, y, RIGHT-x-32, 10, 0, v, false });
        }
        break;
    }
    }
}

static void begin_wave(Battle *b) {
    enter(b, DODGE);
    b->wave = b->turn % WAVE_COUNT;
    b->blue = (b->wave%2 == 0);
    b->x = 320;
    b->y = 319;
    b->vy = 0;
    b->grace = b->jump_buffer = b->cooldown = b->pool.count = 0;
    b->grounded = false;
    schedule(b);
}

static void advance_objects(Battle *b) {
    Pool *p = &b->pool;
    for (int i = 0; i < p->count; ) {
        Object *o = &p->data[i];
        o->x += o->vx / HZ;
        o->y += o->vy / HZ;
        if ((o->vx < 0 && o->x+o->w <= LEFT) || (o->vx > 0 && o->x >= RIGHT) ||
            (o->vy < 0 && o->y+o->h <= TOP) || (o->vy > 0 && o->y >= FLOOR_Y))
            *o = p->data[--p->count];
        else ++i;
    }
}

static void move_soul(Battle *b, Input in) {
    float step = (in.focus ? 87.0f : 176.0f) / HZ;
    if (!b->blue && in.dx && in.dy) step *= 0.707107f;
    float x = b->x + step*in.dx;
    if (b->blue) {
        if (b->grounded) b->grace = 8;
        else if (b->grace) --b->grace;
        if (in.jump) b->jump_buffer = 11;
        else if (b->jump_buffer) --b->jump_buffer;
        if (b->jump_buffer && b->grace) {
            b->jump_buffer = b->grace = 0;
            b->vy = -358;
        }
        if (in.dy >= 0 && b->vy < -170) b->vy = -170;
        b->vy += 820.0f/HZ;
        float y = b->y + b->vy/HZ;
        b->grounded = false;
        // Снизу сквозь платформу можно прыгнуть.
        for (int i=0; i<b->pool.count; ++i) {
            Object o = b->pool.data[i];
            if (o.platform && x+5>o.x && x-5<o.x+o.w &&
                b->y+8 <= o.y && y+8 >= o.y && b->vy >= 0) {
                y = o.y-8;
                b->grounded = true;
                x += o.vx/HZ;
                break;
            }
        }
        if (y >= FLOOR_Y-8) b->grounded = true;
        if (b->grounded || y < TOP+8) b->vy = 0;
        b->y = clamp(y, TOP+8, FLOOR_Y-8);
    } else b->y = clamp(b->y + in.dy*step, TOP+8, FLOOR_Y-8);
    b->x = clamp(x, LEFT+8, RIGHT-8);
}

static void damage(Battle *b) {
    if (b->cooldown) { --b->cooldown; return; }
    for (int i=0; i<b->pool.count; ++i) {
        Object o = b->pool.data[i];
        if (o.platform) continue;
        float dx = b->x - clamp(b->x, o.x+1, o.x+o.w-1);
        float dy = b->y - clamp(b->y, o.y+1, o.y+o.h-1);
        if (dx*dx + dy*dy < 25) {
            b->hp = b->hp > 3 ? b->hp-3 : 0;
            b->karma = (int)clamp(b->karma+2, 0, b->hp > 0 ? b->hp-1 : 0);
            b->cooldown = 24;
            if (!b->hp) enter(b, DEAD);
            return;
        }
    }
}

static void select_item(Battle *b, int dir) {
    if (!b->inventory) return;
    do b->item = (b->item + dir + 3)%3;
    while (!(b->inventory & (1u << b->item)));
}

static void confirm(Battle *b) {
    b->miss = false;
    switch (b->choice) {
    case FIGHT:
        b->aim_x = 43;
        enter(b, AIM);
        return;
    case ITEM: {
        const int heal[] = {23, 36, 52};
        if (!b->inventory) { enter(b, MENU); return; }
        b->hp = (int)clamp(b->hp + heal[b->item], 0, MAX_HP);
        b->cues |= 1u << S_HEAL;
        b->karma = 0;
        b->inventory &= ~(1u << b->item);
        break;
    }
    case MERCY:
        if (b->turn >= WAVE_COUNT) { enter(b, WON); return; }
        break;
    case ACT: break;
    }
    enter(b, RESULT);
}

void battle_step(Battle *b, Input in) {
    b->cues = 0;
    ++b->clock;
    ++b->tick;
    if (b->karma && ++b->drain >= 42) {
        --b->karma;
        --b->hp;
        b->drain = 0;
    }
    switch (b->phase) {
    case MENU:
        if (in.move) b->cues |= 1u << S_MOVE;
        b->choice = (Command)(((int)b->choice + in.move + 4)%4);
        if (in.ok) {
            b->cues |= 1u << S_OK;
            b->item = 2;
            select_item(b, 1);
            enter(b, SELECT_ACTION);
        }
        break;
    case SELECT_ACTION:
        if (in.back) enter(b, MENU);
        else if (in.ok) confirm(b);
        else if (b->choice == ITEM && in.move) select_item(b, in.move);
        break;
    case AIM:
        b->aim_x = 43 + b->tick * 554 / AIM_TICKS;
        if (in.ok || b->tick >= AIM_TICKS) {
            b->hit = abs(b->aim_x-320) <= 29;
            b->cues |= 1u << S_SWING;
            b->miss = true;
            if (b->hit && b->turn >= WAVE_COUNT) enter(b, WON);
            else enter(b, RESULT);
        }
        break;
    case RESULT:
        if (b->tick >= 110 || (b->tick >= 20 && in.ok)) begin_wave(b);
        break;
    case DODGE:
        schedule(b);
        advance_objects(b);
        move_soul(b, in);
        damage(b);
        if (b->phase == DODGE && b->tick >= WAVE_TICKS) {
            ++b->turn;
            b->pool.count = 0;
            enter(b, MENU);
        }
        break;
    case DEAD: case WON:
        if (in.ok && b->tick > 30) battle_init(b);
        break;
    }
}
