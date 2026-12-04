#pragma once
#include "types.h"
#include "blocks.h"

// ============ CONTEXTO DE GENERACIÓN ============
// Los árboles y estructuras se describen en coordenadas de mundo y pueden
// ocupar varios chunks. Al generar un chunk se "dibujan" todas las
// características cercanas, pero solo se escriben los bloques que caen dentro
// del chunk actual. Así nunca quedan árboles ni casas cortados en los bordes.

typedef struct {
    Chunk* chunk;
    int    x0, z0;   // Origen del chunk en coordenadas de mundo
} GenCtx;

static inline bool genInside(const GenCtx* g, int wx, int wy, int wz) {
    return wy >= 0 && wy < WORLD_HEIGHT &&
           wx >= g->x0 && wx < g->x0 + CHUNK_SIZE &&
           wz >= g->z0 && wz < g->z0 + CHUNK_SIZE;
}

static inline int genGet(const GenCtx* g, int wx, int wy, int wz) {
    if (!genInside(g, wx, wy, wz)) return BLOCK_AIR;
    return g->chunk->blocks[wx - g->x0][wy][wz - g->z0];
}

// Escribe siempre
static inline void genSet(GenCtx* g, int wx, int wy, int wz, int type) {
    if (genInside(g, wx, wy, wz))
        g->chunk->blocks[wx - g->x0][wy][wz - g->z0] = (uint8_t)type;
}

// Escribe solo sobre aire o plantas (hojas, decoraciones)
static inline void genSetSoft(GenCtx* g, int wx, int wy, int wz, int type) {
    if (genInside(g, wx, wy, wz)) {
        uint8_t* b = &g->chunk->blocks[wx - g->x0][wy][wz - g->z0];
        if (isReplaceable(*b)) *b = (uint8_t)type;
    }
}

static inline void genFill(GenCtx* g, int x0, int y0, int z0, int x1, int y1, int z1, int type) {
    for (int x = x0; x <= x1; x++)
        for (int y = y0; y <= y1; y++)
            for (int z = z0; z <= z1; z++)
                genSet(g, x, y, z, type);
}

// Pequeño generador pseudoaleatorio determinista (xorshift)
typedef struct { uint32_t s; } Rng;

static inline uint32_t rngNext(Rng* r) {
    uint32_t x = r->s ? r->s : 0x9E3779B9U;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return r->s = x;
}
static inline int   rngRange(Rng* r, int lo, int hi) { return lo + (int)(rngNext(r) % (uint32_t)(hi - lo + 1)); }
static inline float rngFloat(Rng* r)                 { return (float)(rngNext(r) & 0xFFFFFF) / 16777216.0f; }
static inline bool  rngChance(Rng* r, float p)       { return rngFloat(r) < p; }
