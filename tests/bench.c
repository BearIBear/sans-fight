#define _POSIX_C_SOURCE 200809L
#include "battle.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef void Fill(uint32_t *, uint32_t, size_t);
extern Fill fill_o0, fill_o2, fill_o3;
#ifdef USE_ASM
extern Fill fill32;
#endif

static uint32_t pixels[WIDTH * HEIGHT + 2];

static double now(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) {
        perror("clock_gettime");
        exit(1);
    }
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

static void measure(const char *name, Fill *fill, size_t n) {
    int repeats = 12000000 / n;
    double samples[7];
    pixels[0] = pixels[n + 1] = 0;
    fill(pixels + 1, 0xabcdef01u, n);
    for (size_t i = 1; i <= n; ++i) {
        if (pixels[i] != 0xabcdef01u) {
            exit(1);
        }
    }
    for (int k = 0; k < 7; ++k) {
        double start = now();
        for (int i = 0; i < repeats; ++i) {
            fill(pixels + 1, 0xff000000u + i, n);
        }
        double elapsed = now() - start;
        if (pixels[0] || pixels[n + 1] || pixels[n] != 0xff000000u + repeats - 1) {
            exit(1);
        }
        int j = k;
        while (j && samples[j - 1] > elapsed) {
            samples[j] = samples[j - 1];
            --j;
        }
        samples[j] = elapsed;
    }
    printf("%-8s %7zu pixels %10.1f ns/call\n", name, n, samples[3] * 1e9 / repeats);
}

int main(void) {
    const size_t sizes[] = {637, WIDTH * HEIGHT};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        measure("C -O0", fill_o0, sizes[i]);
        measure("C -O2", fill_o2, sizes[i]);
        measure("C -O3", fill_o3, sizes[i]);
#ifdef USE_ASM
        measure("SSE2", fill32, sizes[i]);
#endif
    }
    return 0;
}
