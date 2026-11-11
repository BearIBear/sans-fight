#include "battle.h"
#include "../assets/sprites.h"
#include "../assets/hud.h"
#include <math.h>
#include <stddef.h>

#define RGB(r,g,b) (0xff000000u | ((b##u)<<16) | ((g##u)<<8) | (r##u))
#define WHITE RGB(255,255,255)
#define BLACK RGB(0,0,0)
#define GOLD RGB(255,245,0)
#define ORANGE RGB(255,127,39)
#define RED RGB(255,0,0)
#define BLUE RGB(0,54,255)
#define PINK RGB(255,0,203)
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define sprite(s,x,y,c) mask(s,COUNT(s),x,y,1,c)

#ifdef USE_ASM
extern void fill32(uint32_t *dst, uint32_t color, size_t count);
#else
static void fill32(uint32_t *dst, uint32_t color, size_t count) {
    for (size_t i=0; i<count; ++i) dst[i] = color;
}
#endif

static uint32_t *frame;

static void rect(int x, int y, int w, int h, uint32_t c) {
    if (x<0) { w+=x; x=0; }
    if (y<0) { h+=y; y=0; }
    if (x+w>WIDTH) w=WIDTH-x;
    if (y+h>HEIGHT) h=HEIGHT-y;
    if (w<=0 || h<=0) return;
    for (int i=0; i<h; ++i)
        fill32(frame + (y+i)*WIDTH+x, c, (size_t)w);
}

static void outline(int x, int y, int w, int h, int stroke, uint32_t c) {
    rect(x,y,w,stroke,c);
    rect(x,y+h-stroke,w,stroke,c);
    rect(x,y+stroke,stroke,h-2*stroke,c);
    rect(x+w-stroke,y+stroke,stroke,h-2*stroke,c);
}

static void mask(const char *const *rows, int n, int x, int y, int scale, uint32_t c) {
    for (int i=0; i<n; ++i)
        for (int j=0; rows[i][j]; ++j)
            if (rows[i][j]=='#') rect(x+j*scale,y+i*scale,scale,scale,c);
}

static void soul(int x, int y, bool blue) {
    static const char *const heart[] = {
        ".##..##.", "########", "########", "########",
        ".######.", "..####..", "...##..."
    };
    mask(heart,7,x-8,y-7,2,blue ? BLUE : RED);
}

static void sans(unsigned tick) {
    float a = tick*(6.2831853f/(HZ*2.15f));
    int dx = 2*(int)roundf(1.7f*sinf(a));
    int dy = 2*(int)roundf(cosf(a*2));
    mask(body+26,21,266,189,2,WHITE);
    mask(body,25,266+dx,137+dy,2,WHITE);
    mask(face,28,290+dx,89+dy,2,WHITE);
}

// Т Е К С _ и цифры
static const unsigned char glyphs[][7] = {
    {31,4,4,4,4,4,4}, {31,16,16,30,16,16,31},
    {17,18,20,24,20,18,17}, {14,17,16,16,16,17,14}, {0,0,0,0,0,0,31},
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14}, {4,21,14,31,14,21,4}, {0,1,2,4,8,16,0},
    {0,4,4,31,4,4,0}
};

static void glyph(int id, int x, int y, int size, int weight, uint32_t color) {
    for (int i=0;i<7;++i) for (int j=0;j<5;++j)
        if (glyphs[id][i] & (16>>j)) rect(x+j*size,y+i*size,size+weight,size,color);
}

static void number(int n, int x, int y, int size, int bold, uint32_t c) {
    glyph(5+n/10,x,y,size,bold,c);
    glyph(5+n%10,x+6*size+bold,y,size,bold,c);
}

static void label(int id, int x, int y, uint32_t color) {
    const int prefix[] = {0,1,2,3,0,4};
    for (int i=0;i<6;++i) glyph(prefix[i],x+18*i,y,3,0,color);
    if (id>=10) number(id,x+108,y,3,0,color);
    else glyph(5+id,x+108,y,3,0,color);
}

static void hp_number(int n, int x, uint32_t color) {
    static const unsigned char digits[][5] = {
        {15,9,9,9,15}, {6,14,6,6,15}, {15,3,15,12,15}, {15,3,7,3,15}, {9,9,15,3,3},
        {15,12,15,3,15}, {15,12,15,9,15}, {15,3,6,6,6}, {15,9,15,9,15}, {15,9,15,3,3}
    };
    for (int d=0; d<2; ++d) {
        int digit=d?n%10:n/10;
        for (int i=0;i<5;++i) for (int j=0;j<4;++j)
            if (digits[digit][i] & (8>>j)) rect(x+d*15+j*3,403+i*3,3,3,color);
    }
}

static void hud(const Battle *b) {
    sprite(status,28,401,WHITE);
    sprite(hp,222,402,WHITE);
    sprite(kr,374,402,WHITE);
    rect(255,400,111,21,RGB(194,0,0));
    rect(255,400,b->hp*111/MAX_HP,21,PINK);
    rect(255,400,(b->hp-b->karma)*111/MAX_HP,21,GOLD);
    hp_number(b->hp,416,b->karma?PINK:WHITE);
    glyph(16,454,404,2,1,WHITE);
    hp_number(MAX_HP,479,WHITE);
    const int xs[] = {30,184,345,501};
    for (int i=0;i<4;++i) {
        bool selected = b->phase == MENU && (int)b->choice==i;
        uint32_t c = selected ? RGB(255,255,0) : ORANGE;
        outline(xs[i],432,111,42,2,c);
        switch (i) {
        case FIGHT: sprite(fight,60,440,c); if (!selected) sprite(sword,40,439,c); break;
        case ACT: sprite(act,217,440,c); if (!selected) sprite(talk,195,439,c); break;
        case ITEM: sprite(item,374,440,c); if (!selected) sprite(bag,352,439,c); break;
        case MERCY: sprite(mercy,529,440,c); if (!selected) sprite(crossed,509,439,c); break;
        }
        if (selected) soul(xs[i]+16,454,b->blue);
    }
}


static void meter(int cursor) {
    uint32_t lime = RGB(186,221,0), green = RGB(0,154,65);
    const int heights[] = {55,52,48,45,43,43,42,41,41,41,39,37,35,34,32,31,29,27,25,24,21,18,14,9};
    for (int s=-1;s<=1;s+=2) {
        for (int j=0;j<COUNT(heights);++j) {
            int h = heights[j];
            int x = s>0 ? 320+11*j : 309-11*j;
            int thickness = 2+(j ? heights[j-1]-h : 0);
            rect(x,319-h-thickness+2,11,thickness,lime);
            rect(x,317+h,11,thickness,lime);
        }
        rect(320+s*266-9,311,18,16,lime);
        rect(320+s*256-5,305,10,28,lime);
        rect(320+s*211-5,295,10,48,RED);
        rect(320+s*99-5,278,10,82,GOLD);
        rect(320+s*22-6,275,12,88,lime);
        rect(320+s*14-6,278,12,82,green);
        for (int i=0;i<4;++i) {
            rect(320+s*14-6,282+i*5,12,2,lime);
            rect(320+s*14-6,339+i*5,12,2,lime);
        }
        for (int i=-2;i<=2;++i) for (int j=0;j<2;++j)
            rect(320+s*(45+28*j)-5,318+i*12,10,2,GOLD);
        for (int i=-1;i<=1;++i) for (int j=0;j<3;++j)
            rect(320+s*(125+28*j)-5,318+i*20,10,2,RED);
    }
    rect(311,263,18,112,lime);
    rect(312,278,16,82,BLACK);
    for (int i=0;i<2;++i) {
        int y = i ? 375 : 262;
        rect(245,y,150,2,lime);
        rect(216,y,11,2,lime);
        rect(413,y,11,2,lime);
    }
    rect(cursor-8,254,16,131,BLACK);
    outline(cursor-6,255,12,129,3,WHITE);
}

static void arena(const Battle *b) {
    for (int i=0;i<b->pool.count;++i) {
        Object o=b->pool.data[i];
        int x=(int)roundf(o.x), y=(int)roundf(o.y);
        if (o.platform) {
            if (x>=RIGHT || x+o.w<=LEFT) continue;
            outline(x,y,(int)o.w,(int)o.h,1,RGB(84,127,93));
            rect(x,y+3,(int)o.w,1,WHITE);
            continue;
        }
        bool vertical = o.w==10;
        int len=(int)(vertical ? o.h : o.w);
        // Меняем длину только у середины кости
        for (int k=0;k<len;++k) {
            int row = k<6 ? k : k>=len-6 ? 40-len+k : 12;
            for (int j=0;j<10;++j) {
                int px=x+(vertical ? j:k), py=y+(vertical ? k:j);
                if (px>=LEFT && px<RIGHT && py>=TOP && py<FLOOR_Y && bone[row][j]=='#')
                    frame[py*WIDTH+px] = WHITE;
            }
        }
    }
    outline(LEFT-5,TOP-5,RIGHT-LEFT+10,FLOOR_Y-TOP+10,5,WHITE);
    soul((int)roundf(b->x),(int)roundf(b->y),b->blue);
}

void render(const Battle *b, uint32_t *pixels) {
    frame = pixels;
    fill32(frame,BLACK,WIDTH*HEIGHT);
    sans(b->clock);
    hud(b);
    if (b->phase==DODGE) { arena(b); return; }
    outline(30,249,580,141,5,WHITE);
    switch (b->phase) {
    case MENU:
        glyph(15,51,279,3,0,WHITE);
        label(1+b->turn%WAVE_COUNT,82,277,WHITE);
        if (b->turn>=WAVE_COUNT) label(12,82,315,GOLD);
        break;
    case SELECT_ACTION:
        if (b->choice==ITEM && b->inventory) {
            const int heal[]={23,36,52};
            for (int i=0;i<3;++i) if (b->inventory & (1u<<i)) {
                if (i==b->item) soul(59,285+34*i,b->blue);
                label(7+i,82,275+34*i,WHITE);
                glyph(17,250,275+34*i,3,0,WHITE);
                number(heal[i],274,275+34*i,3,0,WHITE);
            }
        } else {
            if (b->choice!=ITEM) soul(59,287,b->blue);
            label(b->choice==ITEM?10:b->choice==MERCY?11:5+b->choice,82,277,WHITE);
        }
        break;
    case AIM: meter(b->aim_x); break;
    case RESULT:
        if (b->miss) { sprite(miss,262,34,RGB(198,198,198)); meter(b->aim_x); }
        else if (b->choice==ACT) {
            soul(59,287,b->turn%2==0);
            label(1+b->turn%WAVE_COUNT,82,277,WHITE);
        } else label(b->choice==ITEM?7+b->item:11,82,277,WHITE);
        break;
    case DEAD: label(13,248,309,RED); break;
    case WON: label(14,248,309,GOLD); break;
    case DODGE: break;
    }
}
