#include "battle.h"
#include "arena.h"
#include "render.h"
#include "../assets/sprites.h"
#include "../assets/hud.h"
#include "../assets/fonts.h"
#include "../assets/dialogue.h"
#include <stdio.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#define RGB(r, g, b) (0xff000000u | ((b##u) << 16) | ((g##u) << 8) | (r##u))
#define WHITE RGB(255, 255, 255)
#define BLACK RGB(0, 0, 0)
#define GOLD RGB(255, 245, 0)
#define ORANGE RGB(255, 127, 39)
#define RED RGB(255, 0, 0)
#define BLUE RGB(0, 54, 255)
#define PINK RGB(255, 0, 203)
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define sprite(s, x, y, c) mask(s, COUNT(s), x, y, 1, c)

#ifdef USE_ASM
extern void fill32(uint32_t *dst, uint32_t color, size_t count);
#else
static void fill32(uint32_t *dst, uint32_t color, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        dst[i] = color;
    }
}
#endif

static uint32_t *frame;

static void rect(int x, int y, int w, int h, uint32_t c) {
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > WIDTH) {
        w = WIDTH - x;
    }
    if (y + h > HEIGHT) {
        h = HEIGHT - y;
    }
    if (w <= 0 || h <= 0) {
        return;
    }
    for (int i = 0; i < h; ++i) {
        fill32(frame + (y + i) * WIDTH + x, c, (size_t)w);
    }
}

static void outline(int x, int y, int w, int h, int stroke, uint32_t c) {
    rect(x, y, w, stroke, c);
    rect(x, y + h - stroke, w, stroke, c);
    rect(x, y + stroke, stroke, h - 2 * stroke, c);
    rect(x + w - stroke, y + stroke, stroke, h - 2 * stroke, c);
}

static void mask(const char *const *rows, int n, int x, int y, int scale, uint32_t c) {
    for (int i = 0; i < n; ++i) {
        for (int j = 0; rows[i][j]; ++j) {
            if (rows[i][j] == '#') {
                rect(x + j * scale, y + i * scale, scale, scale, c);
            }
        }
    }
}

static void soul(int x, int y, bool blue) {
    static const char *const heart[] = {
        "..##........##..", ".#####....#####.", "#######..#######", "#######..#######",
        "################", "################", "################", "################",
        "################", "################", "..############..", "..############..",
        "....########....", "....########....", "......####......", "......####......"};
    sprite(heart, x - 8, y - 8, blue ? RGB(0, 51, 255) : RED);
}

static float ease(float t) {
    if (t <= 0) {
        return 0;
    }
    if (t >= 1) {
        return 1;
    }
    return t * t * (3 - 2 * t);
}

static int dodge_offset(const Battle *b) {
    if (b->phase != RESULT || b->choice != FIGHT || !b->miss) {
        return 0;
    }
    float t = b->tick;
    return -(int)roundf(104 * (ease(t / 22) - ease((t - 89) / 55)));
}

static int enemy_opacity(const Battle *b) {
    if (b->phase == FADING) {
        return (int)roundf(255 * (1 - ease(b->tick / (float)FADE_TICKS)));
    }
    if (b->phase == WON && !b->enemy.hp) {
        return 0;
    }
    return 255;
}

static void sans(const Battle *b, int opacity) {
    if (!opacity) {
        return;
    }
    uint32_t color = BLACK + opacity * 0x10101u;
    unsigned clock = (b->phase == FADING || b->phase == WON) ? b->clock - b->tick : b->clock;
    float a = (clock % 276) * (6.2831853f / 276);
    int dx = (int)roundf(2 * sinf(a));
    int dy = (int)roundf(sinf(2 * a));
    int x = dodge_offset(b);
    mask(body + 26, 21, 266 + x, 191, 2, color);
    static const char *const *const faces[] = {[NORMAL] = face,         [SIDE] = side_face,
                                               [CLOSED] = closed_face,  [DARK] = dark_face,
                                               [WINK_LEFT] = wink_face, [WORRIED] = worried_face,
                                               [LOOK_LEFT] = left_face};
    const Speech *line = b->phase == TALK ? speech_at(b->turn, b->page) : NULL;
    if (line && line->arms_out) {
        mask(open_arms, 25, 248 + x + dx, 139 + dy, 2, color);
    } else {
        mask(body, 25, 266 + x + dx, 139 + dy, 2, color);
    }
    mask(faces[line ? line->face : NORMAL], 28, 290 + x + dx, 91 + dy, 2, color);
}

static void strip(const char *const *sheet, int rows, int offset, int width, int x, int y,
                  int scale, uint32_t color) {
    for (int i = 0; i < rows; ++i) {
        for (int j = 0; j < width; ++j) {
            if (sheet[i][offset + j] == '#') {
                rect(x + j * scale, y + i * scale, scale, scale, color);
            }
        }
    }
}

static int glyph(char c) {
    return (c >= 32 && c <= 126 ? c : '?') - 32;
}

static void text(const char *s, int x, int y, int count, uint32_t color) {
    int start = x;
    for (int i = 0; s[i] && i < count; ++i) {
        if (s[i] == '\n') {
            x = start;
            y += 32;
            continue;
        }
        int j = glyph(s[i]);
        int w = maintext_offset[j + 1] - maintext_offset[j];
        strip(maintext, 16, maintext_offset[j], w, x, y, 2, color);
        x += 16;
    }
}

static void line(const char *s, int x, int y, uint32_t color) {
    text(s, x, y, (int)strlen(s), color);
}

static int comic_width(char c) {
    int j = glyph(c);
    return comicsans_offset[j + 1] - comicsans_offset[j];
}

// Считаем переносы по всей реплике, чтобы при печати слова не прыгали.
static int layout_speech(const char *s, int top, int count) {
    int x = 0, row = 0;
    for (int i = 0; s[i]; ++i) {
        if (s[i] == '\n') {
            ++row;
            x = 0;
            continue;
        }
        if (s[i] == ' ') {
            if (x) {
                x += 7;
            }
            continue;
        }
        if (i == 0 || s[i - 1] == ' ') {
            int word = 0;
            for (int j = i; s[j] && s[j] != ' ' && s[j] != '\n'; ++j) {
                word += comic_width(s[j]) + 2;
            }
            if (x && x + word > 188) {
                ++row;
                x = 0;
            }
        }
        int w = comic_width(s[i]);
        if (x + w > 188) {
            ++row;
            x = 0;
        }
        if (i < count) {
            strip(comicsans, 19, comicsans_offset[glyph(s[i])], w, 422 + x, top + row * 20, 1,
                  BLACK);
        }
        x += w + 2;
    }
    return row + 1;
}

static void speech(const Battle *b) {
    const Speech *page = speech_at(b->turn, b->page);
    if (!page) {
        return;
    }
    int rows = layout_speech(page->text, 0, 0);
    int h = rows > 3 ? rows * 20 + 30 : 100;
    int y = 159 - h / 2;
    const int inset[16] = {12, 9, 7, 6, 5, 4, 3, 2, 2, 1, 1, 1, 0, 0, 0, 0};
    for (int i = 0; i < h; ++i) {
        int edge = i < 16 ? inset[i] : i >= h - 16 ? inset[h - 1 - i] : 0;
        rect(412 + edge, y + i, 208 - 2 * edge, 1, WHITE);
    }
    int length = page->arms_out ? 16 : 25;
    for (int i = 0; i < length; ++i) {
        int half = (i * 8 + 9) / length;
        rect(412 - length + i, 143 - half, 1, 2 * half + 1, WHITE);
    }
    layout_speech(page->text, y + 10, b->revealed);
    if (!page->text[b->revealed]) {
        for (int i = 0; i < 5; ++i) {
            rect(592 + i, y + h - 14 + i, 10 - 2 * i, 1, BLACK);
        }
    }
}

static void panel_text(const char *text, int x, int y, int scale, uint32_t color) {
    static const char glyphs[] = "LAJEVHPKR0123456789";
    for (; *text; ++text) {
        const char *glyph = strchr(glyphs, *text);
        if (!glyph) {
            continue;
        }
        int offset = 5 * (int)(glyph - glyphs);
        strip(panel_font, 5, offset, 5, x, y, scale, color);
        x += scale == 2 ? 13 : 15;
    }
}

static void health_bar(int center, int y, const Health *target, int shown) {
    const int width = 164, height = 12;
    int x = center - width / 2;
    int fill = (int)((int64_t)shown * width / target->max_hp);
    if (shown && !fill) {
        fill = 1;
    }
    rect(x, y, width, height, RED);
    rect(x, y, fill, height, RGB(0, 255, 0));
}

static void damage_number(int amount, int center, int age) {
    if (age < 0 || age >= SWING_TICKS - IMPACT_TICK) {
        return;
    }
    char digits[16];
    snprintf(digits, sizeof digits, "%d", amount);
    int width = 0;
    for (int i = 0; digits[i]; ++i) {
        width += digits[i] == '1' ? 21 : 33;
    }
    int x = center - (width - 4) / 2;
    int y = 19 - (int)roundf(15 * sinf(3.141593f * ease(age / 42.f)));
    int red = (int)roundf(255 * (1 - ease((age - 105) / 30.f)));
    for (int i = 0; digits[i]; ++i) {
        int n = digits[i] - '0';
        int w = n == 1 ? 21 : 33;
        strip(damage_digits, 32, 33 * n - (n > 1 ? 12 : 0), w, x, y, 1, BLACK + (uint32_t)red);
        x += w;
    }
}

static void hp_number(int n, int x, uint32_t color) {
    char digits[3] = {(char)('0' + n / 10), (char)('0' + n % 10), 0};
    panel_text(digits, x, 404, 3, color);
}

static void hud(const Battle *b) {
    panel_text("LAJE", 29, 404, 3, WHITE);
    panel_text("LV", 116, 404, 3, WHITE);
    panel_text("19", 155, 404, 3, WHITE);
    panel_text("HP", 223, 406, 2, WHITE);
    panel_text("KR", 374, 406, 2, WHITE);
    rect(254, 401, 111, 21, RGB(185, 0, 0));
    rect(254, 401, b->hp * 111 / MAX_HP, 21, PINK);
    rect(254, 401, (b->hp - b->karma) * 111 / MAX_HP, 21, GOLD);
    uint32_t c = b->karma ? RGB(235, 0, 255) : WHITE;
    hp_number(b->hp, 414, c);
    for (int i = 0; i < 4; ++i) {
        rect(454 + 3 * i, 416 - 3 * i, 3, 3, c);
    }
    hp_number(MAX_HP, 477, c);
    const int xs[] = {31, 184, 344, 499};
    for (int i = 0; i < 4; ++i) {
        int x = xs[i];
        bool selected = b->phase == MENU && (int)b->choice == i;
        c = selected ? RGB(255, 255, 0) : ORANGE;
        if (final_choice(b) && (i == ACT || i == ITEM)) {
            c = RGB(83, 68, 58);
        }
        outline(x, 433, 110, 42, 2, c);
        int start = selected ? 29 : 4;
        for (int k = 6; k <= 34; ++k) {
            for (int j = start; j < 108; ++j) {
                if (buttons[k + 1][x - 30 + j] == '#') {
                    frame[(433 + k) * WIDTH + x + j] = c;
                }
            }
        }
        if (selected) {
            soul(x + 16, 455, b->blue);
        }
    }
}

static void meter(int cursor) {
    const uint32_t lime = RGB(188, 220, 10), green = RGB(40, 163, 75);
    const uint32_t scarlet = RGB(229, 24, 30), yellow = RGB(255, 234, 0);
    // Расстояние от центра шкалы до каждой ступеньки
    static const int edge[][2] = {{0, 55},   {8, 52},   {20, 49},  {35, 46},  {57, 44},
                                  {93, 42},  {104, 40}, {122, 38}, {138, 36}, {151, 34},
                                  {168, 32}, {179, 30}, {194, 28}, {205, 25}, {216, 22},
                                  {223, 19}, {234, 16}, {245, 12}, {251, 8},  {273, 0}};
    for (int s = -1; s <= 1; s += 2) {
        for (int i = 0; i < COUNT(edge) - 1; ++i) {
            int a = edge[i][0], d = edge[i + 1][0], h = edge[i][1];
            int x = s < 0 ? 320 - d : 320 + a;
            if (i < 3 || i >= 17) {
                rect(x, 321 - h, d - a, 2 * h, lime);
            } else {
                rect(x, 321 - h, d - a, 2, lime);
                rect(x, 319 + h, d - a, 2, lime);
                int inner = edge[i + 1][1];
                int right = s < 0 ? x : x + d - a - 2;
                rect(right, 321 - h, 2, h - inner + 2, lime);
                rect(right, 319 + inner, 2, h - inner + 2, lime);
            }
        }
        rect(320 + s * 211 - 5, 297, 11, 48, scarlet);
        rect(320 + s * 99 - 5, 280, 11, 82, yellow);
        rect(320 + s * 14 - 6, 280, 12, 82, green);
        for (int i = -1; i <= 1; i += 2) {
            for (int j = 0; j < 4; ++j) {
                rect(320 + s * 14 - 6, 320 + i * (8 + j * 10), 12, 2, lime);
            }
        }
        for (int i = -2; i <= 2; ++i) {
            for (int j = 0; j < 2; ++j) {
                rect(320 + s * (43 + 28 * j) - 5, 318 + i * 12, 10, 2, yellow);
            }
        }
        for (int i = -1; i <= 1; ++i) {
            for (int j = 0; j < 3; ++j) {
                rect(320 + s * (125 + 28 * j) - 5, 318 + i * 20, 10, 2, scarlet);
            }
        }
    }
    rect(312, 280, 16, 82, BLACK);
    for (int i = 0; i < 2; ++i) {
        int y = i ? 376 : 264;
        rect(238, y, 164, 2, lime);
        rect(216, y, 11, 2, lime);
        rect(413, y, 11, 2, lime);
    }
    rect(cursor - 6, 256, 12, 130, BLACK);
    rect(cursor - 3, 259, 6, 124, WHITE);
}

static void blaster(const Battle *b, bool left) {
    static const char *const *const frames[] = {skull0, skull1, skull2, skull3, skull4, skull5};
    int t = b->tick % SHOT_TICKS;
    int delay = t - CHARGE_TICKS;
    if (delay >= FIRE_TICKS + 30) {
        return;
    }
    int slide = (int)roundf(125 * (1 - ease(t / 36.f) + ease((delay - FIRE_TICKS) / 30.f)));
    int cx = left ? 67 - slide : 573 + slide;
    int y = b->beam_y;
    int index = delay >= 0 ? 5 : t * 5 / CHARGE_TICKS;
    if (delay >= FIRE_TICKS) {
        index = 5 - (delay - FIRE_TICKS) / 6;
    }
    for (int i = 0; i < 57; ++i) {
        for (int j = 0; j < 43; ++j) {
            if (frames[index][i][j] == '#') {
                rect(cx + (left ? i - 28 : 28 - i) * 2, y + (j - 21) * 2, 2, 2, WHITE);
            }
        }
    }
}

static void arena(const Battle *b) {
    for (int i = 0; i < b->pool.count; ++i) {
        Object o = b->pool.data[i];
        int x = (int)roundf(o.x), y = (int)roundf(o.y);
        if (o.platform) {
            if (x >= RIGHT || x + o.w <= LEFT) {
                continue;
            }
            outline(x, y, (int)o.w, (int)o.h, 1, RGB(84, 127, 93));
            rect(x, y + 3, (int)o.w, 1, WHITE);
            continue;
        }
        bool vertical = o.w == 10;
        int len = (int)(vertical ? o.h : o.w);
        // Меняем длину только у середины кости
        for (int k = 0; k < len; ++k) {
            int row = k < 6 ? k : k >= len - 6 ? 40 - len + k : 12;
            for (int j = 0; j < 10; ++j) {
                int px = x + (vertical ? j : k), py = y + (vertical ? k : j);
                if (px >= LEFT && px < RIGHT && py >= TOP && py < FLOOR_Y && bone[row][j] == '#') {
                    frame[py * WIDTH + px] = WHITE;
                }
            }
        }
    }
    if (b->wave == 4) {
        int shot = b->tick / SHOT_TICKS;
        Beam beam = beam_at(b->tick);
        if (beam.opacity) {
            int start = shot == 1 ? LEFT : 89;
            int end = shot == 0 ? RIGHT : 551;
            // На чёрном фоне белый луч с прозрачностью даёт серый цвет.
            uint32_t color = BLACK + 0x10101u * beam.opacity;
            rect(start, b->beam_y - beam.radius, end - start, beam.radius * 2, color);
        }
        if (shot != 1) {
            blaster(b, true);
        }
        if (shot != 0) {
            blaster(b, false);
        }
    }
    outline(LEFT - 5, TOP - 5, RIGHT - LEFT + 10, FLOOR_Y - TOP + 10, 5, WHITE);
    soul((int)roundf(b->x), (int)roundf(b->y), b->blue);
}

static void strike(const Battle *b) {
    int t = b->tick;
    meter(b->aim_x);
    if (t >= 8 && t < 46) {
        int bottom = (int)(72 * ease((t - 8) / 17.f));
        int top = (int)(72 * ease((t - 23) / 23.f));
        for (int j = top; j < bottom; ++j) {
            int w = 1 + (int)(5 * sinf(j * 3.141593f / 72.f));
            int x = 337 - j / 2, y = 77 + 2 * j;
            rect(x - w, y, 2 * w, 2, RED);
        }
    }
    if (b->last_hit.amount > 0 && t >= IMPACT_TICK) {
        int age = t - IMPACT_TICK;
        int shown = health_display(b->last_hit, age - BAR_DELAY, BAR_TICKS);
        health_bar(WIDTH / 2, 60, &b->enemy, shown);
        damage_number(b->last_hit.amount, WIDTH / 2, age);
    }
    if (b->miss && t >= 19 && t < 130) {
        int age = t - 19;
        int y = 9 + (int)(46 * ease(age / 54.f));
        int v = (int)roundf(204 * (1 - ease((age - 54) / 57.f)));
        sprite(miss, 262, y, 0xff000000u + 0x10101u * v);
    }
}

static void items(const Battle *b) {
    for (int slot = 0; slot < 4; ++slot) {
        int id = item_at(b, slot);
        if (id < 0) {
            break;
        }
        int x = 99 + 240 * (slot % 2), y = 270 + 32 * (slot / 2);
        if (b->item == id) {
            soul(x - 28, y + 17, b->blue);
        }
        line("*", x, y, WHITE);
        line(foods[id].name, x + 32, y, WHITE);
    }
}

static void option(const Battle *b, const char *name) {
    soul(71, 287, b->blue);
    uint32_t color = final_choice(b) && b->choice == MERCY ? GOLD : WHITE;
    line("*", 99, 270, color);
    line(name, 131, 270, color);
}

void render(const Battle *b, uint32_t pixels[WIDTH * HEIGHT]) {
    frame = pixels;
    fill32(frame, BLACK, WIDTH * HEIGHT);
    sans(b, enemy_opacity(b));
    hud(b);
    if (b->phase == DODGE) {
        arena(b);
        return;
    }
    outline(31, 251, 576, 140, 5, WHITE);
    switch (b->phase) {
        case MENU:
            text(menu_text(b->turn, final_choice(b)), 51, 270, b->revealed, WHITE);
            break;
        case SELECT_ACTION:
            if (b->choice == ITEM) {
                if (b->inventory) {
                    items(b);
                } else {
                    line("* You have no items left.", 51, 270, WHITE);
                }
            } else {
                option(b, b->choice == MERCY ? "Spare" : "Sans");
            }
            break;
        case ACT_LIST:
            option(b, "Check");
            break;
        case AIM:
            meter(b->aim_x);
            break;
        case RESULT:
            if (b->choice == FIGHT) {
                strike(b);
            } else {
                text(b->message, 51, 270, b->revealed, WHITE);
            }
            break;
        case TALK:
            speech(b);
            break;
        case FADING:
            meter(b->aim_x);
            break;
        case DEAD:
            line("GAME OVER", 248, 304, RED);
            break;
        case WON:
            line("You won!", 256, 304, GOLD);
            break;
        case DODGE:
            break;
    }
}
