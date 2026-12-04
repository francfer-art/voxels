#pragma once
#include <stdint.h>

// Every function depends on the global `seed`.
// `salt` gives independent noise fields from the same seed.

uint32_t hashMix(uint32_t h);
uint32_t hash2i(int x, int z, uint32_t salt);
uint32_t hash3i(int x, int y, int z, uint32_t salt);

static inline float hashToUnit(uint32_t h) {          // [0, 1)
    return (float)(h & 0xFFFFFF) / 16777216.0f;
}

float perlin2(float x, float z, uint32_t salt);        // roughly [-1, 1]
float fbm2(float x, float z, int octaves, uint32_t salt);
float ridged2(float x, float z, int octaves, uint32_t salt);  // [0, 1], ridges at 1
