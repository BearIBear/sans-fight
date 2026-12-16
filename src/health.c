#include "health.h"
#include <stdint.h>

Health health_full(int max_hp) {
    if (max_hp < 1) {
        max_hp = 1;
    }
    return (Health){max_hp, max_hp};
}

Damage health_damage(Health *target, int amount) {
    int before = target->hp;
    if (amount > 0) {
        target->hp = amount >= before ? 0 : before - amount;
    }
    return (Damage){before, target->hp, before - target->hp};
}

// Логика уже учла удар. Только полоса догоняет новое значение.
int health_display(Damage hit, int elapsed, int duration) {
    if (duration <= 0 || elapsed >= duration) {
        return hit.after;
    }
    if (elapsed <= 0) {
        return hit.before;
    }
    return hit.before - (int)((int64_t)hit.amount * elapsed / duration);
}
