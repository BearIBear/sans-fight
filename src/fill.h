#ifndef FILL_H
#define FILL_H
#include <stddef.h>
#include <stdint.h>

static void fill32(uint32_t *dst, uint32_t color, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        dst[i] = color;
    }
}
#endif
