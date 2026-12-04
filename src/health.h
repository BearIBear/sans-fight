#ifndef HEALTH_H
#define HEALTH_H

typedef struct {
    int hp, max_hp;
} Health;

typedef struct {
    int before, after, amount;
} Damage;

Health health_full(int max_hp);
Damage health_damage(Health *target, int amount);
int health_display(Damage hit, int elapsed, int duration);

#endif
