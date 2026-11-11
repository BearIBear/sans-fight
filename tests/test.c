#include "battle.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static uint32_t pixels[WIDTH*HEIGHT];
static const Input ok={.ok=true}, back={.back=true}, next={.move=1};

static void advance(Battle *b, int steps) {
    for (int i=0;i<steps;++i) battle_step(b,(Input){0});
}

static void test_menu(void) {
    Battle b;
    battle_init(&b);
    battle_step(&b,(Input){.move=-1});
    assert(b.choice==MERCY);
    battle_step(&b,ok);
    battle_step(&b,back);
    assert(b.phase==MENU);
    battle_step(&b,next);
    assert(b.choice==FIGHT);
    battle_step(&b,ok);
    battle_step(&b,ok);
    assert(b.phase==AIM);
    advance(&b,AIM_TICKS);
    assert(b.phase==RESULT && b.miss);
    advance(&b,110);
    assert(b.phase==DODGE && b.blue);
    advance(&b,WAVE_TICKS);
    assert(b.hp<MAX_HP && b.hp>0 && b.turn==1 && b.phase==MENU);
    b.choice=ACT;
    battle_step(&b,ok);
    battle_step(&b,ok);
    advance(&b,110);
    assert(!b.blue && b.phase==DODGE);
}

static void test_items(void) {
    Battle b;
    battle_init(&b);
    b.hp=11;
    b.karma=4;
    b.choice=ITEM;
    battle_step(&b,ok);
    battle_step(&b,next);
    battle_step(&b,ok);
    assert(b.hp==47 && !b.karma && b.inventory==5);
    b.phase=MENU;
    battle_step(&b,ok);
    battle_step(&b,next);
    assert(b.item==2);
    battle_step(&b,ok);
    assert(b.hp==MAX_HP && b.inventory==1);
    b.phase=MENU;
    battle_step(&b,ok);
    battle_step(&b,ok);
    assert(!b.inventory);
    b.phase=MENU;
    battle_step(&b,ok);
    battle_step(&b,ok);
    assert(b.phase==MENU);
}

static void test_endings(void) {
    Battle b;
    battle_init(&b);
    b.phase=RESULT;
    b.hp=1;
    advance(&b,110+WAVE_TICKS);
    assert(b.phase==DEAD && b.hp==0);
    battle_step(&b,ok);
    assert(b.phase==MENU && b.hp==MAX_HP);
    b.turn=4;
    b.choice=MERCY;
    battle_step(&b,ok);
    battle_step(&b,ok);
    assert(b.phase==WON);
    advance(&b,40);
    battle_step(&b,ok);
    assert(b.phase==MENU && b.turn==0);
}

static void test_collision(void) {
    Battle b;
    battle_init(&b);
    b.phase=DODGE;
    b.wave=1;
    b.blue=false;
    b.x=300;
    b.y=350;
    b.pool.count=1;
    b.pool.data[0]=(Object){295,338,10,40,0,0,false};
    advance(&b,1);
    assert(b.hp==89 && b.karma==2);
    advance(&b,24);
    assert(b.hp==89);
    advance(&b,1);
    assert(b.hp==86 && b.karma==4);
    b.pool.count=0;
    advance(&b,16);
    assert(b.hp==86);
    advance(&b,1);
    assert(b.hp==85 && b.karma==3);
}

static void stress(void) {
    Battle b;
    battle_init(&b);
    srand(131);
    for (int i=0;i<100000;++i) {
        Input in={.dx=rand()%3-1,.dy=rand()%3-1,.move=rand()%3-1,
                  .ok=rand()%8==0,.back=rand()%12==0,.jump=rand()%32==0};
        battle_step(&b,in);
        assert(b.hp>=0 && b.hp<=MAX_HP && b.karma>=0 && b.karma<=b.hp);
        assert(b.pool.count>=0 && b.pool.count<CAPACITY);
        if (b.phase==DODGE) {
            assert(b.x>=LEFT+8 && b.x<=RIGHT-8);
            assert(b.y>=TOP+8 && b.y<=FLOOR_Y-8);
        }
        if (i%43==0) render(&b,pixels);
    }
}
#ifdef USE_ASM
extern void fill32(uint32_t *dst, uint32_t c, size_t count);
static void test_fill(void) {
    for (int offset=0;offset<4;++offset) for (int n=0;n<257;++n) {
        uint32_t a[264]={0};
        fill32(a+offset+1,0xdeadbeef,n);
        for (int j=0;j<264;++j)
            assert(a[j]==(j>offset && j<=offset+n ? 0xdeadbeef : 0));
    }
}
#endif
int main(void) {
#ifdef USE_ASM
    test_fill();
#endif
    test_menu();
    test_items();
    test_endings();
    test_collision();
    stress();
    puts("Tests passed");
    return 0;
}
