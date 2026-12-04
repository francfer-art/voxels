#include "../include/types.h"
#include "../include/blocks.h"
#include "../include/noise.h"
#include "../include/terrain.h"
#include "../include/worldgen.h"

// IMPORTANTE: cada generador debe consumir el Rng siempre igual, sin depender
// de qué bloques caen dentro del chunk actual; si no, el mismo árbol saldría
// distinto en cada chunk que lo dibuja. Para el "ruido" por bloque se usa un
// hash de la posición (posNoise) en lugar del Rng.

#define TREE_CELL   4      // Como máximo un árbol por celda de 4x4 columnas
#define TREE_MARGIN 8      // Radio máximo de una copa
#define SALT_TREE   501
#define SALT_LEAF   502

static const char* TREE_NAMES[TREE_KIND_COUNT] = {
    "Roble", "Roble grande", "Abedul", "Abedul alto", "Abeto", "Pino", "Arbol de jungla",
    "Arbusto de jungla", "Acacia", "Cerezo", "Palmera", "Roble de pantano", "Roble otonal",
    "Arbol seco", "Arbusto", "Seta gigante", "Cactus"
};

const char* treeName(TreeKind kind) { return TREE_NAMES[kind]; }

static inline float posNoise(int x, int y, int z) {
    return hashToUnit(hash3i(x, y, z, SALT_LEAF));
}

// ============ PIEZAS BÁSICAS ============

static void trunk(GenCtx* g, int x, int y, int z, int h, int log) {
    for (int i = 0; i < h; i++) genSet(g, x, y + i, z, log);
}

// Elipsoide de hojas con borde irregular
static void leafBlob(GenCtx* g, int cx, int cy, int cz, float rx, float ry, float rz, int leaf, float rough) {
    int ix = (int)ceilf(rx), iy = (int)ceilf(ry), iz = (int)ceilf(rz);
    for (int dx = -ix; dx <= ix; dx++)
        for (int dy = -iy; dy <= iy; dy++)
            for (int dz = -iz; dz <= iz; dz++) {
                float d = (dx * dx) / (rx * rx) + (dy * dy) / (ry * ry) + (dz * dz) / (rz * rz);
                if (d > 1.0f) continue;
                if (d > 1.0f - rough && posNoise(cx + dx, cy + dy, cz + dz) < 0.5f) continue;
                genSetSoft(g, cx + dx, cy + dy, cz + dz, leaf);
            }
}

// Capa plana de hojas con esquinas recortadas
static void leafDisc(GenCtx* g, int cx, int y, int cz, int r, int leaf, bool randomCorners) {
    for (int dx = -r; dx <= r; dx++)
        for (int dz = -r; dz <= r; dz++) {
            bool corner = abs(dx) == r && abs(dz) == r;
            if (corner && r > 0) {
                if (!randomCorners || posNoise(cx + dx, y, cz + dz) < 0.5f) continue;
            }
            if (r >= 3 && abs(dx) + abs(dz) > r + 1) continue;
            genSetSoft(g, cx + dx, y, cz + dz, leaf);
        }
}

// Línea de tronco entre dos puntos (ramas)
static void logLine(GenCtx* g, int x0, int y0, int z0, int x1, int y1, int z1, int log) {
    int steps = abs(x1 - x0);
    if (abs(y1 - y0) > steps) steps = abs(y1 - y0);
    if (abs(z1 - z0) > steps) steps = abs(z1 - z0);
    for (int i = 0; i <= steps; i++) {
        float t = steps ? (float)i / (float)steps : 0.0f;
        genSet(g, x0 + (int)lroundf((x1 - x0) * t),
                  y0 + (int)lroundf((y1 - y0) * t),
                  z0 + (int)lroundf((z1 - z0) * t), log);
    }
}

// Lianas / ramas colgantes bajo una copa
static void hangingVines(GenCtx* g, int cx, int y, int cz, int r, int leaf, Rng* rng, int count) {
    for (int i = 0; i < count; i++) {
        int dx  = rngRange(rng, -r, r), dz = rngRange(rng, -r, r);
        int len = rngRange(rng, 1, 4);
        for (int k = 0; k < len; k++) genSetSoft(g, cx + dx, y - k, cz + dz, leaf);
    }
}

static const int DIRS[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };

// ============ TIPOS DE ÁRBOL ============

static void growClassic(GenCtx* g, int x, int y, int z, Rng* rng, int log, int leaf, int hmin, int hmax) {
    int h = rngRange(rng, hmin, hmax);
    for (int dy = h - 3; dy <= h; dy++) {
        int r = (dy >= h - 1) ? 1 : 2;
        leafDisc(g, x, y + dy, z, r, leaf, dy < h - 1);
    }
    trunk(g, x, y, z, h, log);
}

static void growBigOak(GenCtx* g, int x, int y, int z, Rng* rng) {
    int h = rngRange(rng, 8, 11);
    int branches = rngRange(rng, 3, 5);
    for (int i = 0; i < branches; i++) {
        float a   = (float)i / (float)branches * 6.283f + rngFloat(rng);
        int   by  = y + h / 2 + rngRange(rng, 0, h / 3);
        int   len = rngRange(rng, 3, 4);
        int   ex  = x + (int)lroundf(cosf(a) * (float)len);
        int   ez  = z + (int)lroundf(sinf(a) * (float)len);
        int   ey  = by + rngRange(rng, 1, 3);
        leafBlob(g, ex, ey + 1, ez, 2.6f, 1.8f, 2.6f, BLOCK_OAK_LEAVES, 0.35f);
        logLine(g, x, by, z, ex, ey, ez, BLOCK_OAK_LOG);
    }
    leafBlob(g, x, y + h, z, 3.2f, 2.4f, 3.2f, BLOCK_OAK_LEAVES, 0.3f);
    trunk(g, x, y, z, h, BLOCK_OAK_LOG);
}

static void growTallBirch(GenCtx* g, int x, int y, int z, Rng* rng) {
    int h = rngRange(rng, 9, 12);
    for (int dy = h - 5; dy <= h; dy++) {
        int r = (dy >= h - 1) ? 1 : 2;
        leafDisc(g, x, y + dy, z, r, BLOCK_BIRCH_LEAVES, true);
    }
    genSetSoft(g, x, y + h + 1, z, BLOCK_BIRCH_LEAVES);
    trunk(g, x, y, z, h, BLOCK_BIRCH_LOG);
}

static void growSpruce(GenCtx* g, int x, int y, int z, Rng* rng) {
    int h = rngRange(rng, 7, 11);
    int bottom = rngRange(rng, 1, 3);
    for (int dy = h; dy >= bottom; dy--) {
        int i = h - dy;
        int r = (i + 1) / 2;
        if (r > 3) r = 3;
        if (i % 3 == 2 && r > 1) r--;
        leafDisc(g, x, y + dy, z, r, BLOCK_SPRUCE_LEAVES, false);
    }
    genSetSoft(g, x, y + h + 1, z, BLOCK_SPRUCE_LEAVES);
    trunk(g, x, y, z, h, BLOCK_SPRUCE_LOG);
}

static void growPine(GenCtx* g, int x, int y, int z, Rng* rng) {
    int h = rngRange(rng, 11, 15);
    for (int dy = h; dy >= h - 5; dy--) {
        int i = h - dy;
        int r = (i < 1) ? 0 : (i < 3 ? 1 : 2);
        if (i == 5) r = 1;
        leafDisc(g, x, y + dy, z, r, BLOCK_SPRUCE_LEAVES, true);
    }
    genSetSoft(g, x, y + h + 1, z, BLOCK_SPRUCE_LEAVES);
    trunk(g, x, y, z, h, BLOCK_SPRUCE_LOG);
}

static void growJungle(GenCtx* g, int x, int y, int z, Rng* rng) {
    int h = rngRange(rng, 11, 17);
    bool thick = h >= 14;

    // Ramas laterales con pequeñas copas
    int branches = rngRange(rng, 1, 3);
    for (int i = 0; i < branches; i++) {
        const int* d = DIRS[rngRange(rng, 0, 3)];
        int by = y + rngRange(rng, h / 2, h - 4);
        int ex = x + d[0] * 3, ez = z + d[1] * 3;
        leafBlob(g, ex, by + 2, ez, 2.2f, 1.2f, 2.2f, BLOCK_JUNGLE_LEAVES, 0.3f);
        logLine(g, x, by, z, ex, by + 1, ez, BLOCK_JUNGLE_LOG);
    }
    // Copa principal y lianas
    leafBlob(g, x, y + h, z, 4.2f, 2.2f, 4.2f, BLOCK_JUNGLE_LEAVES, 0.3f);
    hangingVines(g, x, y + h - 2, z, 4, BLOCK_JUNGLE_LEAVES, rng, 7);

    trunk(g, x, y, z, h, BLOCK_JUNGLE_LOG);
    if (thick) {
        trunk(g, x + 1, y, z,     h, BLOCK_JUNGLE_LOG);
        trunk(g, x,     y, z + 1, h, BLOCK_JUNGLE_LOG);
        trunk(g, x + 1, y, z + 1, h, BLOCK_JUNGLE_LOG);
    }
}

static void growJungleBush(GenCtx* g, int x, int y, int z, Rng* rng) {
    (void)rng;
    leafBlob(g, x, y + 1, z, 2.4f, 1.4f, 2.4f, BLOCK_JUNGLE_LEAVES, 0.4f);
    genSet(g, x, y, z, BLOCK_JUNGLE_LOG);
}

static void growAcacia(GenCtx* g, int x, int y, int z, Rng* rng) {
    int h    = rngRange(rng, 4, 6);
    int dir  = rngRange(rng, 0, 3);
    int lean = rngRange(rng, 2, 3);

    trunk(g, x, y, z, h, BLOCK_ACACIA_LOG);
    int tx = x, ty = y + h - 1, tz = z;
    for (int i = 0; i < lean; i++) {   // Tramo diagonal
        tx += DIRS[dir][0]; tz += DIRS[dir][1]; ty++;
        genSet(g, tx, ty, tz, BLOCK_ACACIA_LOG);
    }
    leafDisc(g, tx, ty + 1, tz, 3, BLOCK_ACACIA_LEAVES, true);
    leafDisc(g, tx, ty + 2, tz, 2, BLOCK_ACACIA_LEAVES, true);

    // Segunda rama más baja en dirección opuesta
    if (rngChance(rng, 0.6f)) {
        int od = dir ^ 1;
        int bx = x, by = y + h - 2, bz = z;
        for (int i = 0; i < 2; i++) {
            bx += DIRS[od][0]; bz += DIRS[od][1]; by++;
            genSet(g, bx, by, bz, BLOCK_ACACIA_LOG);
        }
        leafDisc(g, bx, by + 1, bz, 2, BLOCK_ACACIA_LEAVES, true);
        leafDisc(g, bx, by + 2, bz, 1, BLOCK_ACACIA_LEAVES, false);
    }
}

static void growCherry(GenCtx* g, int x, int y, int z, Rng* rng) {
    int h   = rngRange(rng, 3, 5);
    int dir = rngRange(rng, 0, 1) * 2;   // Eje X o Z
    trunk(g, x, y, z, h, BLOCK_CHERRY_LOG);

    for (int side = 0; side < 2; side++) {
        const int* d = DIRS[dir + side];
        int len = rngRange(rng, 2, 4), rise = rngRange(rng, 2, 3);
        int ex = x + d[0] * len, ey = y + h - 1 + rise, ez = z + d[1] * len;
        leafBlob(g, ex, ey + 1, ez, 3.4f, 1.9f, 3.4f, BLOCK_CHERRY_LEAVES, 0.3f);
        hangingVines(g, ex, ey - 1, ez, 3, BLOCK_CHERRY_LEAVES, rng, 4);
        logLine(g, x, y + h - 1, z, ex, ey, ez, BLOCK_CHERRY_LOG);
    }
}

static void growPalm(GenCtx* g, int x, int y, int z, Rng* rng) {
    int h   = rngRange(rng, 6, 9);
    int dir = rngRange(rng, 0, 3);
    float lean = (float)rngRange(rng, 1, 3);

    int tx = x, tz = z;
    for (int i = 0; i < h; i++) {   // Tronco curvado
        float t = (float)i / (float)h;
        tx = x + DIRS[dir][0] * (int)lroundf(t * t * lean);
        tz = z + DIRS[dir][1] * (int)lroundf(t * t * lean);
        genSet(g, tx, y + i, tz, BLOCK_PALM_LOG);
    }
    int top = y + h;
    genSetSoft(g, tx, top, tz, BLOCK_PALM_LEAVES);
    // Ocho hojas que salen del centro y caen hacia los extremos
    static const int FRONDS[8][2] = { {1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,-1},{1,-1},{-1,1} };
    for (int f = 0; f < 8; f++) {
        int len = (f < 4) ? 4 : 3;
        for (int k = 1; k <= len; k++) {
            int droop = (k >= len - 1) ? 1 : 0;
            if (k == len && len == 4) droop = 2;
            genSetSoft(g, tx + FRONDS[f][0] * k, top - droop, tz + FRONDS[f][1] * k, BLOCK_PALM_LEAVES);
        }
    }
}

static void growSwampOak(GenCtx* g, int x, int y, int z, Rng* rng) {
    int h = rngRange(rng, 5, 7);
    leafDisc(g, x, y + h - 2, z, 3, BLOCK_WILLOW_LEAVES, true);
    leafDisc(g, x, y + h - 1, z, 3, BLOCK_WILLOW_LEAVES, true);
    leafDisc(g, x, y + h,     z, 2, BLOCK_WILLOW_LEAVES, true);
    leafDisc(g, x, y + h + 1, z, 1, BLOCK_WILLOW_LEAVES, false);
    hangingVines(g, x, y + h - 3, z, 3, BLOCK_WILLOW_LEAVES, rng, 10);
    trunk(g, x, y, z, h, BLOCK_OAK_LOG);
}

static void growAutumn(GenCtx* g, int x, int y, int z, Rng* rng) {
    static const int LEAVES[3] = { BLOCK_AUTUMN_LEAVES_ORANGE, BLOCK_AUTUMN_LEAVES_RED, BLOCK_AUTUMN_LEAVES_YELLOW };
    int leaf = LEAVES[rngRange(rng, 0, 2)];
    int h    = rngRange(rng, 5, 7);
    leafBlob(g, x, y + h - 1, z, 2.8f, 2.6f, 2.8f, leaf, 0.35f);
    trunk(g, x, y, z, h, BLOCK_OAK_LOG);
}

static void growDead(GenCtx* g, int x, int y, int z, Rng* rng) {
    int h = rngRange(rng, 3, 6);
    trunk(g, x, y, z, h, BLOCK_ACACIA_LOG);
    int branches = rngRange(rng, 1, 3);
    for (int i = 0; i < branches; i++) {
        const int* d = DIRS[rngRange(rng, 0, 3)];
        int by = y + rngRange(rng, 1, h - 1);
        int len = rngRange(rng, 1, 2);
        logLine(g, x, by, z, x + d[0] * len, by + len, z + d[1] * len, BLOCK_ACACIA_LOG);
    }
}

static void growBush(GenCtx* g, int x, int y, int z, Rng* rng) {
    (void)rng;
    leafBlob(g, x, y, z, 1.6f, 1.3f, 1.6f, BLOCK_OAK_LEAVES, 0.4f);
    genSet(g, x, y, z, BLOCK_OAK_LOG);
}

static void growGiantMushroom(GenCtx* g, int x, int y, int z, Rng* rng) {
    int  h   = rngRange(rng, 5, 7);
    bool red = rngChance(rng, 0.5f);
    if (red) {
        // Sombrero en cúpula
        for (int dy = -2; dy <= 1; dy++) {
            int r = (dy == 1) ? 1 : 2;
            for (int dx = -r; dx <= r; dx++)
                for (int dz = -r; dz <= r; dz++) {
                    bool edge = abs(dx) == r || abs(dz) == r || dy == 1;
                    if (abs(dx) == r && abs(dz) == r && dy < 1) continue;
                    if (edge) genSetSoft(g, x + dx, y + h + dy, z + dz, BLOCK_MUSHROOM_CAP_RED);
                }
        }
    } else {
        // Sombrero plano y ancho
        leafDisc(g, x, y + h, z, 3, BLOCK_MUSHROOM_CAP_BROWN, false);
    }
    trunk(g, x, y, z, h, BLOCK_MUSHROOM_STEM);
}

static void growCactus(GenCtx* g, int x, int y, int z, Rng* rng) {
    trunk(g, x, y, z, rngRange(rng, 2, 4), BLOCK_CACTUS);
}

void growTree(GenCtx* g, TreeKind kind, int x, int y, int z, Rng* rng) {
    switch (kind) {
        case TREE_OAK:            growClassic(g, x, y, z, rng, BLOCK_OAK_LOG,   BLOCK_OAK_LEAVES,   4, 6); break;
        case TREE_BIG_OAK:        growBigOak(g, x, y, z, rng); break;
        case TREE_BIRCH:          growClassic(g, x, y, z, rng, BLOCK_BIRCH_LOG, BLOCK_BIRCH_LEAVES, 5, 7); break;
        case TREE_TALL_BIRCH:     growTallBirch(g, x, y, z, rng); break;
        case TREE_SPRUCE:         growSpruce(g, x, y, z, rng); break;
        case TREE_PINE:           growPine(g, x, y, z, rng); break;
        case TREE_JUNGLE:         growJungle(g, x, y, z, rng); break;
        case TREE_JUNGLE_BUSH:    growJungleBush(g, x, y, z, rng); break;
        case TREE_ACACIA:         growAcacia(g, x, y, z, rng); break;
        case TREE_CHERRY:         growCherry(g, x, y, z, rng); break;
        case TREE_PALM:           growPalm(g, x, y, z, rng); break;
        case TREE_SWAMP_OAK:      growSwampOak(g, x, y, z, rng); break;
        case TREE_AUTUMN:         growAutumn(g, x, y, z, rng); break;
        case TREE_DEAD:           growDead(g, x, y, z, rng); break;
        case TREE_BUSH:           growBush(g, x, y, z, rng); break;
        case TREE_GIANT_MUSHROOM: growGiantMushroom(g, x, y, z, rng); break;
        case TREE_CACTUS:         growCactus(g, x, y, z, rng); break;
        default: break;
    }
}

// ============ DISTRIBUCIÓN POR BIOMA ============

typedef struct { TreeKind kind; float weight; } TreeChoice;

typedef struct {
    float      density;      // Probabilidad de árbol por celda de 4x4
    TreeChoice choices[4];
} BiomeTrees;

static const BiomeTrees BIOME_TREES[BIOME_COUNT] = {
    [BIOME_PLAINS]        = {0.03f, {{TREE_OAK, 0.6f}, {TREE_BUSH, 0.25f}, {TREE_BIG_OAK, 0.15f}}},
    [BIOME_FOREST]        = {0.55f, {{TREE_OAK, 0.55f}, {TREE_BIRCH, 0.2f}, {TREE_BIG_OAK, 0.15f}, {TREE_BUSH, 0.1f}}},
    [BIOME_BIRCH_FOREST]  = {0.50f, {{TREE_BIRCH, 0.7f}, {TREE_TALL_BIRCH, 0.3f}}},
    [BIOME_AUTUMN_FOREST] = {0.50f, {{TREE_AUTUMN, 0.8f}, {TREE_BIRCH, 0.12f}, {TREE_BIG_OAK, 0.08f}}},
    [BIOME_CHERRY_GROVE]  = {0.28f, {{TREE_CHERRY, 0.9f}, {TREE_BUSH, 0.1f}}},
    [BIOME_TAIGA]         = {0.50f, {{TREE_SPRUCE, 0.65f}, {TREE_PINE, 0.3f}, {TREE_BUSH, 0.05f}}},
    [BIOME_SNOWY]         = {0.06f, {{TREE_SPRUCE, 1.0f}}},
    [BIOME_SAVANNA]       = {0.07f, {{TREE_ACACIA, 0.8f}, {TREE_BUSH, 0.2f}}},
    [BIOME_JUNGLE]        = {0.85f, {{TREE_JUNGLE, 0.35f}, {TREE_JUNGLE_BUSH, 0.55f}, {TREE_BIG_OAK, 0.10f}}},
    [BIOME_SWAMP]         = {0.22f, {{TREE_SWAMP_OAK, 0.85f}, {TREE_GIANT_MUSHROOM, 0.15f}}},
    [BIOME_DESERT]        = {0.08f, {{TREE_CACTUS, 0.85f}, {TREE_DEAD, 0.15f}}},
    [BIOME_BADLANDS]      = {0.05f, {{TREE_DEAD, 0.4f}, {TREE_CACTUS, 0.6f}}},
    [BIOME_BEACH]         = {0.06f, {{TREE_PALM, 1.0f}}},
    [BIOME_MOUNTAINS]     = {0.10f, {{TREE_SPRUCE, 0.7f}, {TREE_PINE, 0.3f}}},
};

static bool pickTree(const Column* col, float roll, float pick, TreeKind* out) {
    const BiomeTrees* bt = &BIOME_TREES[col->biome];
    if (roll >= bt->density) return false;
    if (col->biome == BIOME_MOUNTAINS && col->height > SEA_LEVEL + 38) return false;

    float acc = 0.0f;
    for (int i = 0; i < 4 && bt->choices[i].weight > 0.0f; i++) {
        acc += bt->choices[i].weight;
        if (pick < acc) { *out = bt->choices[i].kind; return true; }
    }
    *out = bt->choices[0].kind;
    return true;
}

void placeTrees(GenCtx* g, const Structure* structs, int numStructs) {
    int cx0 = floorDiv(g->x0 - TREE_MARGIN, TREE_CELL);
    int cz0 = floorDiv(g->z0 - TREE_MARGIN, TREE_CELL);
    int cx1 = floorDiv(g->x0 + CHUNK_SIZE + TREE_MARGIN, TREE_CELL);
    int cz1 = floorDiv(g->z0 + CHUNK_SIZE + TREE_MARGIN, TREE_CELL);

    for (int cx = cx0; cx <= cx1; cx++) {
        for (int cz = cz0; cz <= cz1; cz++) {
            uint32_t h    = hash2i(cx, cz, SALT_TREE);
            float    roll = hashToUnit(hashMix(h));
            if (roll > 0.9f) continue;   // Ninguna densidad supera 0.9: evita muestrear el bioma

            int wx = cx * TREE_CELL + (int)(h % TREE_CELL);
            int wz = cz * TREE_CELL + (int)((h >> 8) % TREE_CELL);
            Column col = sampleColumn(wx, wz);

            bool swampRoots = col.biome == BIOME_SWAMP && col.height >= SEA_LEVEL - 1;
            if (col.height < SEA_LEVEL && !swampRoots) continue;
            if (col.height >= WORLD_HEIGHT - 20) continue;

            TreeKind kind;
            if (!pickTree(&col, roll, hashToUnit(hashMix(h ^ 0x5bd1e995U)), &kind)) continue;

            bool blocked = false;
            for (int i = 0; i < numStructs && !blocked; i++)
                blocked = structureCovers(&structs[i], wx, wz, 6);
            if (blocked) continue;

            Rng rng = { hashMix(h ^ 0xA5A5A5A5U) };
            growTree(g, kind, wx, col.height, wz, &rng);
        }
    }
}
