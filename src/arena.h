#ifndef ARENA_H
#define ARENA_H

#include "battle.h"

typedef struct {
    int radius, opacity;
} Beam;

Beam beam_at(int tick);
void arena_start(Battle *battle, int wave);
bool arena_step(Battle *battle, Input input);

#endif
