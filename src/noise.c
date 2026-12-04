#include "../include/types.h"
#include "../include/noise.h"

// ============ HASHES ============

uint32_t hashMix(uint32_t h) {
    h ^= h >> 16; h *= 0x7feb352dU;
    h ^= h >> 15; h *= 0x846ca68bU;
    h ^= h >> 16;
    return h;
}

uint32_t hash2i(int x, int z, uint32_t salt) {
    uint32_t h = hashMix(seed * 0x9E3779B9U + salt * 0x85EBCA6BU);
    h = hashMix(h ^ (uint32_t)x * 0x8DA6B343U);
    h = hashMix(h ^ (uint32_t)z * 0xD8163841U);
    return h;
}

uint32_t hash3i(int x, int y, int z, uint32_t salt) {
    uint32_t h = hash2i(x, z, salt);
    return hashMix(h ^ (uint32_t)y * 0xCB1AB31FU);
}

// ============ 2D PERLIN NOISE ============

static const float GRAD2[16][2] = {
    { 1.000f, 0.000f}, { 0.924f, 0.383f}, { 0.707f, 0.707f}, { 0.383f, 0.924f},
    { 0.000f, 1.000f}, {-0.383f, 0.924f}, {-0.707f, 0.707f}, {-0.924f, 0.383f},
    {-1.000f, 0.000f}, {-0.924f,-0.383f}, {-0.707f,-0.707f}, {-0.383f,-0.924f},
    { 0.000f,-1.000f}, { 0.383f,-0.924f}, { 0.707f,-0.707f}, { 0.924f,-0.383f},
};

static inline float fade(float t) {
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

static inline float gradDot(int ix, int iz, float dx, float dz, uint32_t salt) {
    const float* g = GRAD2[hash2i(ix, iz, salt) & 15];
    return g[0] * dx + g[1] * dz;
}

float perlin2(float x, float z, uint32_t salt) {
    int   ix = (int)floorf(x), iz = (int)floorf(z);
    float fx = x - (float)ix,  fz = z - (float)iz;
    float u  = fade(fx),       v  = fade(fz);

    float n00 = gradDot(ix,     iz,     fx,        fz,        salt);
    float n10 = gradDot(ix + 1, iz,     fx - 1.0f, fz,        salt);
    float n01 = gradDot(ix,     iz + 1, fx,        fz - 1.0f, salt);
    float n11 = gradDot(ix + 1, iz + 1, fx - 1.0f, fz - 1.0f, salt);

    return 1.41f * lerpf(lerpf(n00, n10, u), lerpf(n01, n11, u), v);
}

float fbm2(float x, float z, int octaves, uint32_t salt) {
    float total = 0.0f, amp = 1.0f, norm = 0.0f;
    for (int i = 0; i < octaves; i++) {
        total += perlin2(x, z, salt + (uint32_t)i * 101U) * amp;
        norm  += amp;
        amp   *= 0.5f;
        x *= 2.03f; z *= 2.03f;
    }
    return total / norm;
}

float ridged2(float x, float z, int octaves, uint32_t salt) {
    float total = 0.0f, amp = 1.0f, norm = 0.0f;
    for (int i = 0; i < octaves; i++) {
        float n = 1.0f - fabsf(perlin2(x, z, salt + (uint32_t)i * 131U));
        total += n * n * amp;
        norm  += amp;
        amp   *= 0.5f;
        x *= 2.0f; z *= 2.0f;
    }
    return total / norm;
}
