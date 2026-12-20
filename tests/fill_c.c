#include "fill.h"

// Каждая версия компилируется отдельно со своим уровнем оптимизации
void FILL_NAME(uint32_t *dst, uint32_t color, size_t count) {
    fill32(dst, color, count);
}
