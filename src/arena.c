#include "arena.h"
#include "audio.h"
#include <math.h>

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

// Для попаданий используем круг поменьше, чтобы углы сердца не цеплялись за кости
enum { HEART_HALF = 8, HIT_RADIUS = 5, JUMP_GRACE = 8, JUMP_BUFFER = 11 };

static float clamp(float x, float lo, float hi) {
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

static void spawn(Battle *b, Object obj) {
    Pool *p = &b->pool;
    if (p->count == CAPACITY) {
        return;
    }
    p->data[p->count] = obj;
    ++p->count;
}

static void spawn_gap(Battle *b, int center, int gap, int speed) {
    float x = speed < 0 ? RIGHT : LEFT - 10;
    float upper = center - gap / 2, lower = center + gap / 2;
    spawn(b, (Object){x, TOP - 12, 10, upper - TOP + 12, speed, 0, false});
    spawn(b, (Object){x, lower, 10, FLOOR_Y - lower + 12, speed, 0, false});
}

// Время отсчитывается от начала волны, включая нулевой шаг
static void schedule(Battle *b) {
    int t = b->tick;
    switch (b->wave) {
        case FILLER: {
            const int gaps[] = {310, 350, 291, 323};
            if (t % 100 == 0 && t / 100 < COUNT(gaps)) {
                spawn_gap(b, gaps[t / 100], 64, -220);
            }
            break;
        }

        case WAVE_BLASTERS:
            if (t >= WAVE_TICKS) {
                break;
            }
            if (t % SHOT_TICKS == 0) {
                b->beam_y = (int)clamp(roundf(b->y), TOP + 19, FLOOR_Y - 19);
                b->cues |= 1u << S_BLASTER;
            }
            break;

        case WAVE_JUMPS:
            if (t <= 600 && t % 120 == 0) {
                int n = t / 120;
                for (int i = 0; i <= n % 3; ++i) {
                    spawn(b, (Object){RIGHT + 15 * i, FLOOR_Y - 24 - 9 * (n % 2), 10, 48, -193, 0,
                                      false});
                }
            }
            break;

        case WAVE_GAPS: {
            const int centers[] = {320, 285, 347, 310, 350, 286, 324};
            if (t % 100 == 0 && t / 100 < COUNT(centers)) {
                spawn_gap(b, centers[t / 100], 52, -201);
            }
            break;
        }

        case WAVE_PLATFORMS:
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

        case WAVE_CROSSING: {
            const int holes[] = {284, 380, 350, 262, 307, 330};
            if (t % 120 || t / 120 >= COUNT(holes)) {
                break;
            }
            int n = t / 120;
            if (n % 2 == 0) {
                spawn_gap(b, holes[n], 54, n == 2 ? 214 : -214);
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

void arena_start(Battle *b, int wave) {
    b->wave = wave;
    b->blue = wave == WAVE_JUMPS || wave == WAVE_PLATFORMS;
    b->x = (LEFT + RIGHT) / 2;
    b->y = (TOP + FLOOR_Y) / 2;
    b->vy = 0;
    b->grace = 0;
    b->jump_buffer = 0;
    b->jump_boost = 0;
    b->jump_cut = false;
    b->cooldown = 0;
    b->pool.count = 0;
    b->grounded = false;
    schedule(b);
}

// После удаления ещё раз проверяем тот же индекс, туда попал последний объект
static void advance_objects(Battle *b) {
    Pool *p = &b->pool;
    int i = 0;
    while (i < p->count) {
        Object *o = &p->data[i];
        o->x += o->vx / HZ;
        o->y += o->vy / HZ;
        if ((o->vx < 0 && o->x + o->w <= LEFT) || (o->vx > 0 && o->x >= RIGHT) ||
            (o->vy < 0 && o->y + o->h <= TOP) || (o->vy > 0 && o->y >= FLOOR_Y)) {
            --p->count;
            *o = p->data[p->count];
        } else {
            ++i;
        }
    }
}

static void update_jump(Battle *b, Input in) {
    if (b->grounded) {
        b->grace = JUMP_GRACE;
    } else if (b->grace) {
        --b->grace;
    }
    if (in.jump) {
        b->jump_buffer = JUMP_BUFFER;
    } else if (b->jump_buffer) {
        --b->jump_buffer;
    }
    if (b->jump_buffer && b->grace) {
        b->jump_buffer = b->grace = 0;
        b->vy = -110;
        b->jump_boost = HZ / 10;
        b->jump_cut = false;
    }
    // После отпускания повторное нажатие в воздухе не продлевает прыжок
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
}

static void move_soul(Battle *b, Input in) {
    float step = (in.focus ? 87.0f : 176.0f) / HZ;
    // У красного сердца по диагонали должна остаться та же скорость
    if (!b->blue && in.dx && in.dy) {
        step *= 0.707107f;
    }
    float x = b->x + step * in.dx;
    if (!b->blue) {
        b->x = clamp(x, LEFT + HEART_HALF, RIGHT - HEART_HALF);
        b->y = clamp(b->y + in.dy * step, TOP + HEART_HALF, FLOOR_Y - HEART_HALF);
        return;
    }
    update_jump(b, in);

    float y = b->y + b->vy / HZ;
    b->grounded = false;
    // Снизу сквозь платформу можно прыгнуть
    for (int i = 0; i < b->pool.count; ++i) {
        Object o = b->pool.data[i];
        if (!o.platform) {
            continue;
        }

        bool above = x + HIT_RADIUS > o.x && x - HIT_RADIUS < o.x + o.w;
        bool crossed = b->y + HEART_HALF <= o.y && y + HEART_HALF >= o.y;
        if (above && crossed && b->vy >= 0) {
            y = o.y - HEART_HALF;
            b->grounded = true;
            x += o.vx / HZ;
            break;
        }
    }
    if (y >= FLOOR_Y - HEART_HALF) {
        b->grounded = true;
    }
    if (b->grounded || y < TOP + HEART_HALF) {
        b->vy = 0;
        b->jump_boost = 0;
    }
    b->y = clamp(y, TOP + HEART_HALF, FLOOR_Y - HEART_HALF);
    b->x = clamp(x, LEFT + HEART_HALF, RIGHT - HEART_HALF);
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
    if (b->wave == WAVE_BLASTERS) {
        Beam beam = beam_at(b->tick);
        if (beam.opacity >= 20 && fabsf(b->y - b->beam_y) < beam.radius + HIT_RADIUS) {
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
        if (dx * dx + dy * dy < HIT_RADIUS * HIT_RADIUS) {
            return true;
        }
    }
    return false;
}

// Сначала двигаем объекты и сердце, затем проверяем контакт
bool arena_step(Battle *b, Input in) {
    schedule(b);
    advance_objects(b);
    move_soul(b, in);
    return touches_attack(b);
}
