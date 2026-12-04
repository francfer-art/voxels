#pragma once
#include <stdint.h>

// Todas las funciones dependen de la semilla global `seed`.
// `salt` permite tener campos de ruido independientes con la misma semilla.

uint32_t hashMix(uint32_t h);
uint32_t hash2i(int x, int z, uint32_t salt);
uint32_t hash3i(int x, int y, int z, uint32_t salt);

static inline float hashToUnit(uint32_t h) {          // [0, 1)
    return (float)(h & 0xFFFFFF) / 16777216.0f;
}

float perlin2(float x, float z, uint32_t salt);        // [-1, 1] aprox.
float fbm2(float x, float z, int octaves, uint32_t salt);
float ridged2(float x, float z, int octaves, uint32_t salt);  // [0, 1], crestas en 1
