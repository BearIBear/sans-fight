#include "battle.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

static int direction(float d) {
    return d > 1 ? 1 : d < -1 ? -1 : 0;
}

// Повтор подаёт только кнопки. Координаты и HP меняет сама игра.
static Input play(const Battle *b) {
    int t=b->tick;
    Input in={0};
    switch (b->phase) {
    case MENU:
        in.ok = t==100;
        break;
    case SELECT_ACTION:
        in.ok = t==70;
        break;
    case AIM:
        in.ok = t==83;
        break;
    case DODGE:
        switch (b->wave) {
        case 0:
            in.jump = t%120==80 && t<720;
            in.dy = t%120>=80 || t%120<33 ? -1 : 0;
            break;
        case 1: {
            const int ys[]={320,285,347,310,350,286,324};
            int idx=t>130 ? 1+(t-131)/100 : 0;
            in.dy=direction(ys[idx>6?6:idx]-b->y);
            break;
        }
        case 2:
            in.dy=-1;
            in.jump=t%155==80 && t<780;
            in.dx=b->grounded ? 0 : direction(299-b->x);
            break;
        case 4:
            if (t%SHOT_TICKS>47) in.dy=direction((t/SHOT_TICKS==1 ? 277 : 361)-b->y);
            break;
        case 3:
            in.dy=direction((t<245 ? 284 : t<470 ? 350 : 307)-b->y);
            in.dx=direction((t<116 ? 320 : t<240 ? 380 : t<500 ? 262 : 330)-b->x);
            break;
        }
        break;
    default: break;
    }
    return in;
}

int main(int argc, char **argv) {
    static uint32_t pixels[WIDTH*HEIGHT];
    Battle b;
    battle_init(&b);
    int peak=0,frames=0;
    bool record=argc==2 && !strcmp(argv[1],"--video");
    for (int i=0; i<60*HZ; ++i) {
        if (record && i%4==0) {
            render(&b,pixels);
            if (fwrite(pixels,1,sizeof pixels,stdout)!=sizeof pixels) return 2;
            ++frames;
        }
        int hp=b.hp;
        battle_step(&b,play(&b));
        if (b.pool.count>peak) peak=b.pool.count;
        if (b.hp!=hp && b.cooldown==24)
            fprintf(stderr,"damage wave %d tick %d (%g,%g) hp=%d\n",b.wave,b.tick,b.x,b.y,b.hp);
        if (b.phase==WON && b.tick==180) {
            fprintf(stderr,"won: %d HP, peak %d objects, %d ticks, %d frames\n",b.hp,peak,i+1,frames);
            return b.hp==MAX_HP && b.turn==WAVE_COUNT ? 0 : 1;
        }
    }
    return 1;
}
