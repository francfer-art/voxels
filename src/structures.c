#include "../include/types.h"
#include "../include/blocks.h"
#include "../include/noise.h"
#include "../include/terrain.h"
#include "../include/worldgen.h"

#define SALT_STRUCT      701
#define SALT_STRUCT_NOISE 702

// ============ METADATOS ============

static const struct { const char* name; int radius; } STRUCT_INFO[STRUCT_TYPE_COUNT] = {
    [STRUCT_NONE]          = {"Ninguna",          0},
    [STRUCT_VILLAGE]       = {"Aldea",       26},
    [STRUCT_HOUSE]         = {"Casa",         6},
    [STRUCT_CABIN]         = {"Cabana",         6},
    [STRUCT_WATCHTOWER]    = {"Atalaya",    5},
    [STRUCT_CASTLE]        = {"Castillo",        16},
    [STRUCT_RUINS]         = {"Ruinas",         8},
    [STRUCT_PYRAMID]       = {"Piramide",       12},
    [STRUCT_DESERT_WELL]   = {"Pozo desierto",   3},
    [STRUCT_IGLOO]         = {"Iglu",         6},
    [STRUCT_WITCH_HUT]     = {"Choza bruja",     6},
    [STRUCT_JUNGLE_TEMPLE] = {"Templo jungla", 10},
    [STRUCT_STONE_CIRCLE]  = {"Circulo piedras",  9},
    [STRUCT_LIGHTHOUSE]    = {"Faro",    5},
    [STRUCT_CAMP]          = {"Campamento",          5},
    [STRUCT_PAGODA]        = {"Pagoda",        7},
};

const char* structureName(StructureType type) { return STRUCT_INFO[type].name; }

bool structureCovers(const Structure* s, int wx, int wz, int margin) {
    int r = STRUCT_INFO[s->type].radius + margin;
    return abs(wx - s->x) <= r && abs(wz - s->z) <= r;
}

static inline float posNoise(int x, int y, int z) {
    return hashToUnit(hash3i(x, y, z, SALT_STRUCT_NOISE));
}

// ============ SISTEMA DE COORDENADAS LOCAL ============
// Cada estructura se describe en coordenadas locales (puerta mirando a -Z) y
// un Frame la traslada y rota (0..3 cuartos de vuelta) al mundo.

typedef struct { int ox, oy, oz, rot; } Frame;

static void frameXZ(const Frame* f, int lx, int lz, int* wx, int* wz) {
    switch (f->rot & 3) {
        case 0:  *wx = f->ox + lx; *wz = f->oz + lz; break;
        case 1:  *wx = f->ox - lz; *wz = f->oz + lx; break;
        case 2:  *wx = f->ox - lx; *wz = f->oz - lz; break;
        default: *wx = f->ox + lz; *wz = f->oz - lx; break;
    }
}

static Frame subFrame(const Frame* parent, int lx, int lz, int y, int rot) {
    Frame c;
    frameXZ(parent, lx, lz, &c.ox, &c.oz);
    c.oy  = y;
    c.rot = (parent->rot + rot) & 3;
    return c;
}

static int fterrain(const Frame* f, int lx, int lz) {
    int wx, wz;
    frameXZ(f, lx, lz, &wx, &wz);
    return terrainHeight(wx, wz);
}

static void fset(GenCtx* g, const Frame* f, int lx, int ly, int lz, int b) {
    int wx, wz;
    frameXZ(f, lx, lz, &wx, &wz);
    genSet(g, wx, f->oy + ly, wz, b);
}

static void fsoft(GenCtx* g, const Frame* f, int lx, int ly, int lz, int b) {
    int wx, wz;
    frameXZ(f, lx, lz, &wx, &wz);
    genSetSoft(g, wx, f->oy + ly, wz, b);
}

static void ffill(GenCtx* g, const Frame* f, int x0, int y0, int z0, int x1, int y1, int z1, int b) {
    for (int x = x0; x <= x1; x++)
        for (int y = y0; y <= y1; y++)
            for (int z = z0; z <= z1; z++)
                fset(g, f, x, y, z, b);
}

// Nivela el terreno: rellena por debajo con `foundation` y despeja por encima
static void fground(GenCtx* g, const Frame* f, int x0, int z0, int x1, int z1, int foundation, int clearH) {
    for (int x = x0; x <= x1; x++)
        for (int z = z0; z <= z1; z++) {
            int wx, wz;
            frameXZ(f, x, z, &wx, &wz);
            int th = terrainHeight(wx, wz);
            for (int y = th - 1; y < f->oy; y++) genSet(g, wx, y, wz, foundation);
            int top = f->oy + clearH;
            if (th + 2 > top) top = th + 2;
            for (int y = f->oy; y < top; y++) genSet(g, wx, y, wz, BLOCK_AIR);
        }
}

// Camino sobre el terreno (o puente si hay agua)
static void roadColumn(GenCtx* g, const Frame* f, int lx, int lz, int block) {
    int wx, wz;
    frameXZ(f, lx, lz, &wx, &wz);
    int th = terrainHeight(wx, wz);
    if (th < SEA_LEVEL) {
        genSet(g, wx, SEA_LEVEL - 1, wz, BLOCK_PLANKS);
        th = SEA_LEVEL;
    } else {
        genSet(g, wx, th - 1, wz, block);
    }
    genSet(g, wx, th, wz, BLOCK_AIR);
    genSet(g, wx, th + 1, wz, BLOCK_AIR);
}

static void lampPost(GenCtx* g, const Frame* f, int lx, int lz) {
    Frame p = subFrame(f, lx, lz, fterrain(f, lx, lz), 0);
    fset(g, &p, 0, -1, 0, BLOCK_COBBLESTONE);
    ffill(g, &p, 0, 0, 0, 0, 2, 0, BLOCK_OAK_LOG);
    fset(g, &p, 0, 3, 0, BLOCK_LANTERN);
}

// ============ CASAS ============

typedef struct {
    uint8_t wall, corner, trim, roof, floor, foundation;
    bool    flatRoof;
} HouseStyle;

static void buildHouse(GenCtx* g, const Frame* f, int hw, int hd, int floors, const HouseStyle* st, Rng* rng) {
    int wallH = 4 * floors;
    int roofH = st->flatRoof ? 2 : hd + 3;
    fground(g, f, -hw - 1, -hd - 2, hw + 1, hd + 1, st->foundation, wallH + roofH + 1);

    ffill(g, f, -hw, -1, -hd, hw, -1, hd, st->foundation);
    ffill(g, f, -hw + 1, -1, -hd + 1, hw - 1, -1, hd - 1, st->floor);

    for (int fl = 0; fl < floors; fl++) {
        int y0 = fl * 4;
        for (int x = -hw; x <= hw; x++)
            for (int z = -hd; z <= hd; z++)
                for (int y = y0; y <= y0 + 3; y++) {
                    bool ex = (x == -hw || x == hw), ez = (z == -hd || z == hd);
                    if (!ex && !ez) {
                        bool ceiling = (y == y0 + 3) && fl < floors - 1;
                        fset(g, f, x, y, z, ceiling ? st->floor : BLOCK_AIR);
                        continue;
                    }
                    int b = st->wall;
                    if (ex && ez)             b = st->corner;
                    else if (y == y0 + 3)     b = st->trim;
                    else if (y == y0 + 1 || y == y0 + 2) {
                        bool winZ = ez && abs(x) <= hw - 2 && (abs(x) % 2 == 1 || hw <= 2);
                        bool winX = ex && abs(z) <= hd - 2 && (abs(z) % 2 == 0);
                        if ((winZ && !(z == -hd && x == 0)) || winX) b = BLOCK_GLASS;
                    }
                    fset(g, f, x, y, z, b);
                }
    }

    // Puerta con farol encima y escalón de camino
    fset(g, f, 0, 0, -hd, BLOCK_AIR);
    fset(g, f, 0, 1, -hd, BLOCK_AIR);
    fset(g, f, 0, 2, -hd, BLOCK_LANTERN);
    fset(g, f, 0, -1, -hd - 1, BLOCK_PATH);

    // Interior
    fset(g, f, 0, wallH - 1, 0, BLOCK_LANTERN);
    if (rngChance(rng, 0.7f)) { fset(g, f, -hw + 1, 0, hd - 1, BLOCK_BOOKSHELF); fset(g, f, -hw + 1, 1, hd - 1, BLOCK_BOOKSHELF); }
    if (rngChance(rng, 0.7f)) { fset(g, f, hw - 1, 0, hd - 1, BLOCK_WOOL_RED);   fset(g, f, hw - 1, 0, hd - 2, BLOCK_WOOL_WHITE); }
    if (rngChance(rng, 0.4f))   fset(g, f, hw - 1, 0, -hd + 1, BLOCK_HAY);

    // Tejado
    if (st->flatRoof) {
        ffill(g, f, -hw, wallH, -hd, hw, wallH, hd, st->roof);
        for (int x = -hw; x <= hw; x++)
            for (int z = -hd; z <= hd; z++)
                if ((x == -hw || x == hw || z == -hd || z == hd) && ((x + z) & 1) == 0)
                    fset(g, f, x, wallH + 1, z, st->roof);
        return;
    }
    for (int k = 0; ; k++) {
        int zf = -hd - 1 + k, zb = hd + 1 - k, y = wallH + k;
        if (zf > zb) break;
        for (int x = -hw - 1; x <= hw + 1; x++) {
            fset(g, f, x, y, zf, st->roof);
            fset(g, f, x, y, zb, st->roof);
        }
        for (int z = zf + 1; z < zb; z++) {   // Hastiales
            fset(g, f, -hw, y, z, st->wall);
            fset(g, f,  hw, y, z, st->wall);
        }
        if (zf + 1 < zb && k == 1) fset(g, f, hw, y, 0, BLOCK_GLASS);  // Ventanuco del desván
    }
}

static HouseStyle randomVillageStyle(BiomeType biome, Rng* rng) {
    static const uint8_t ROOFS[3] = { BLOCK_ROOF_RED, BLOCK_ROOF_BLUE, BLOCK_ROOF_DARK };
    static const uint8_t WALLS[4] = { BLOCK_PLANKS, BLOCK_WOOL_WHITE, BLOCK_BRICK, BLOCK_PLANKS };
    HouseStyle s = { WALLS[rngRange(rng, 0, 3)], BLOCK_OAK_LOG, BLOCK_OAK_LOG,
                     ROOFS[rngRange(rng, 0, 2)], BLOCK_PLANKS, BLOCK_COBBLESTONE, false };
    if (biome == BIOME_DESERT || biome == BIOME_BADLANDS) {
        s = (HouseStyle){ BLOCK_SANDSTONE, BLOCK_SANDSTONE, BLOCK_TERRACOTTA_ORANGE,
                          BLOCK_SANDSTONE, BLOCK_PLANKS, BLOCK_SANDSTONE, true };
    } else if (biome == BIOME_SAVANNA) {
        s.wall = rngChance(rng, 0.5f) ? BLOCK_TERRACOTTA_ORANGE : BLOCK_TERRACOTTA_WHITE;
        s.corner = s.trim = BLOCK_ACACIA_LOG;
        s.roof = BLOCK_ROOF_DARK;
    } else if (biome == BIOME_TAIGA || biome == BIOME_SNOWY) {
        s = (HouseStyle){ BLOCK_SPRUCE_LOG, BLOCK_SPRUCE_LOG, BLOCK_SPRUCE_LOG,
                          BLOCK_ROOF_DARK, BLOCK_SPRUCE_PLANKS, BLOCK_COBBLESTONE, false };
    }
    return s;
}

static void buildFarm(GenCtx* g, const Frame* f, int hw, int hd, Rng* rng) {
    fground(g, f, -hw, -hd, hw, hd, BLOCK_DIRT, 3);
    int crop = rngChance(rng, 0.8f) ? BLOCK_WHEAT : BLOCK_PUMPKIN;
    for (int x = -hw; x <= hw; x++)
        for (int z = -hd; z <= hd; z++) {
            bool border = x == -hw || x == hw || z == -hd || z == hd;
            if (border)      { fset(g, f, x, -1, z, BLOCK_OAK_LOG); continue; }
            if (x == 0)      { fset(g, f, x, -1, z, BLOCK_WATER);   continue; }
            fset(g, f, x, -1, z, BLOCK_FARMLAND);
            if (crop == BLOCK_WHEAT || ((x + z) & 1)) fset(g, f, x, 0, z, crop);
        }
}

static void buildWell(GenCtx* g, const Frame* f) {
    fground(g, f, -2, -2, 2, 2, BLOCK_COBBLESTONE, 5);
    ffill(g, f, -2, -1, -2, 2, -1, 2, BLOCK_COBBLESTONE);
    ffill(g, f, -1, -4, -1, 1, -1, 1, BLOCK_COBBLESTONE);
    ffill(g, f,  0, -3,  0, 0, -1, 0, BLOCK_WATER);
    for (int x = -1; x <= 1; x++)
        for (int z = -1; z <= 1; z++)
            if (x || z) fset(g, f, x, 0, z, BLOCK_COBBLESTONE);
    int posts[4][2] = { {-1,-1}, {1,-1}, {-1,1}, {1,1} };
    for (int i = 0; i < 4; i++) ffill(g, f, posts[i][0], 1, posts[i][1], posts[i][0], 2, posts[i][1], BLOCK_OAK_LOG);
    ffill(g, f, -1, 3, -1, 1, 3, 1, BLOCK_ROOF_DARK);
    fset(g, f, 0, 4, 0, BLOCK_ROOF_DARK);
}

// ============ ALDEA ============

static void buildVillage(GenCtx* g, const Frame* f, BiomeType biome, Rng* rng) {
    const int ROAD = 22;
    int roadBlock = (biome == BIOME_DESERT || biome == BIOME_BADLANDS) ? BLOCK_SANDSTONE : BLOCK_PATH;

    // Caminos en cruz (3 de ancho)
    for (int d = -ROAD; d <= ROAD; d++)
        for (int w = -1; w <= 1; w++) {
            roadColumn(g, f, d, w, roadBlock);
            roadColumn(g, f, w, d, roadBlock);
        }

    // Parcelas: 4 por cuadrante, simétricas
    static const int PLOTS[4][2] = { {7, 7}, {16, 6}, {6, 16}, {16, 16} };
    static const int QUAD[4][2]  = { {1, 1}, {-1, 1}, {1, -1}, {-1, -1} };
    for (int q = 0; q < 4; q++) {
        for (int p = 0; p < 4; p++) {
            int px = PLOTS[p][0] * QUAD[q][0], pz = PLOTS[p][1] * QUAD[q][1];
            float roll = rngFloat(rng);
            HouseStyle st = randomVillageStyle(biome, rng);
            uint32_t sub = rngNext(rng);
            Rng prng = { sub };

            // Orientar la puerta hacia el camino más cercano
            int rot;
            if (abs(pz) <= abs(px)) rot = (pz > 0) ? 0 : 2;
            else                    rot = (px > 0) ? 3 : 1;

            Frame pf = subFrame(f, px, pz, fterrain(f, px, pz), rot);
            if (roll < 0.38f)       buildHouse(g, &pf, 2, 2, 1, &st, &prng);
            else if (roll < 0.55f)  buildHouse(g, &pf, 3, 2, 2, &st, &prng);
            else if (roll < 0.80f)  buildFarm(g, &pf, 3, 3, &prng);
            else if (roll < 0.90f) {
                fset(g, &pf, 0, 0, 0, BLOCK_HAY); fset(g, &pf, 1, 0, 0, BLOCK_HAY); fset(g, &pf, 0, 1, 0, BLOCK_HAY);
                fset(g, &pf, -2, 0, 1, BLOCK_PUMPKIN);
            }
        }
    }

    // Pozo central y farolas a lo largo de los caminos
    Frame wf = subFrame(f, 0, 0, fterrain(f, 0, 0), 0);
    buildWell(g, &wf);
    for (int d = 6; d <= ROAD; d += 8) {
        lampPost(g, f,  d,  2); lampPost(g, f, -d, -2);
        lampPost(g, f, -2,  d); lampPost(g, f,  2, -d);
    }
}

// ============ TORRES Y CASTILLO ============

static void roundTower(GenCtx* g, const Frame* f, int cx, int cz, int r, int h, int wall, int roof, bool door) {
    float rr = (float)r + 0.5f;
    fground(g, f, cx - r - 1, cz - r - 1, cx + r + 1, cz + r + 1, wall, h + r + 4);
    for (int x = -r - 1; x <= r + 1; x++)
        for (int z = -r - 1; z <= r + 1; z++) {
            float d = sqrtf((float)(x * x + z * z));
            if (d > rr + 1.0f) continue;
            if (d <= rr) fset(g, f, cx + x, -1, cz + z, wall);
            for (int y = 0; y < h; y++) {
                if (d > rr) continue;
                bool shell = d > rr - 1.0f;
                int  b = shell ? wall : BLOCK_AIR;
                if (shell && y % 5 == 2 && (x == 0 || z == 0)) b = BLOCK_GLASS;  // Ventanas
                if (!shell && y > 0 && y % 5 == 0) b = BLOCK_PLANKS;             // Pisos
                fset(g, f, cx + x, y, cz + z, b);
            }
            // Almenas: corona algo más ancha
            if (d > rr - 1.0f && d <= rr + 1.0f) {
                fset(g, f, cx + x, h, cz + z, wall);
                if (((x + z) & 1) == 0) fset(g, f, cx + x, h + 1, cz + z, wall);
            } else if (d <= rr - 1.0f) {
                fset(g, f, cx + x, h, cz + z, BLOCK_PLANKS);
            }
        }
    // Tejado cónico opcional
    if (roof != BLOCK_AIR) {
        for (int k = 0; k <= r + 1; k++) {
            float rk = rr - (float)k;
            for (int x = -r; x <= r; x++)
                for (int z = -r; z <= r; z++) {
                    float d = sqrtf((float)(x * x + z * z));
                    if (d <= rk && d > rk - 1.3f) fset(g, f, cx + x, h + 2 + k, cz + z, roof);
                }
        }
        fset(g, f, cx, h + 3 + r, cz, roof);
    }
    fset(g, f, cx, h + 1, cz, BLOCK_LANTERN);
    if (door) { fset(g, f, cx, 0, cz - r, BLOCK_AIR); fset(g, f, cx, 1, cz - r, BLOCK_AIR); }
}

static void buildCastle(GenCtx* g, const Frame* f, Rng* rng) {
    const int R = 12, WALL_H = 6;
    int roof = rngChance(rng, 0.5f) ? BLOCK_ROOF_BLUE : BLOCK_ROOF_RED;
    fground(g, f, -R - 1, -R - 1, R + 1, R + 1, BLOCK_STONE_BRICKS, 16);
    ffill(g, f, -R, -1, -R, R, -1, R, BLOCK_COBBLESTONE);

    // Murallas con almenas
    for (int i = -R; i <= R; i++) {
        int ends[4][2] = { {i, -R}, {i, R}, {-R, i}, {R, i} };
        for (int e = 0; e < 4; e++) {
            int x = ends[e][0], z = ends[e][1];
            int b = (posNoise(x, 0, z) < 0.15f) ? BLOCK_MOSSY_STONE_BRICKS : BLOCK_STONE_BRICKS;
            ffill(g, f, x, 0, z, x, WALL_H - 1, z, b);
            if ((i & 1) == 0) fset(g, f, x, WALL_H, z, BLOCK_STONE_BRICKS);
        }
    }
    // Puerta principal
    ffill(g, f, -1, 0, -R, 1, 3, -R, BLOCK_AIR);
    fset(g, f, -2, 4, -R - 1, BLOCK_LANTERN);
    fset(g, f,  2, 4, -R - 1, BLOCK_LANTERN);
    for (int z = -R; z <= -3; z++) for (int x = -1; x <= 1; x++) fset(g, f, x, -1, z, BLOCK_STONE_BRICKS);

    // Torres en las esquinas
    int corners[4][2] = { {-R, -R}, {R, -R}, {-R, R}, {R, R} };
    for (int i = 0; i < 4; i++) roundTower(g, f, corners[i][0], corners[i][1], 3, 10, BLOCK_STONE_BRICKS, roof, false);

    // Torre del homenaje
    ffill(g, f, -4, 0, -2, 4, 13, 6, BLOCK_STONE_BRICKS);
    ffill(g, f, -3, 0, -1, 3, 12, 5, BLOCK_AIR);
    for (int y = 4; y <= 12; y += 4) ffill(g, f, -3, y, -1, 3, y, 5, BLOCK_PLANKS);
    for (int x = -4; x <= 4; x++)
        for (int z = -2; z <= 6; z++)
            if ((x == -4 || x == 4 || z == -2 || z == 6) && ((x + z) & 1) == 0)
                fset(g, f, x, 14, z, BLOCK_STONE_BRICKS);
    for (int y = 2; y <= 10; y += 4) {
        fset(g, f, -2, y, -2, BLOCK_GLASS); fset(g, f, 2, y, -2, BLOCK_GLASS);
        fset(g, f, -4, y, 2, BLOCK_GLASS);  fset(g, f, 4, y, 2, BLOCK_GLASS);
    }
    ffill(g, f, 0, 0, -2, 0, 2, -2, BLOCK_AIR);
    fset(g, f, 0, 3, -3, BLOCK_LANTERN);
    ffill(g, f, 0, 14, 2, 0, 18, 2, BLOCK_OAK_LOG);      // Mástil
    ffill(g, f, 1, 16, 2, 2, 18, 2, BLOCK_WOOL_RED);      // Estandarte
    fset(g, f, 0, 11, 2, BLOCK_LANTERN);
}

// ============ RUINAS ============

static void buildRuins(GenCtx* g, const Frame* f, Rng* rng) {
    int hw = rngRange(rng, 4, 6), hd = rngRange(rng, 3, 5);
    for (int x = -hw - 2; x <= hw + 2; x++)
        for (int z = -hd - 2; z <= hd + 2; z++) {
            int th = fterrain(f, x, z);
            Frame col = { f->ox, th, f->oz, f->rot };
            bool wall = (x == -hw || x == hw || z == -hd || z == hd);
            float n = posNoise(f->ox + x, 0, f->oz + z);
            if (wall) {
                int h = (int)(n * 5.0f);
                for (int y = -1; y < h; y++) {
                    float m = posNoise(f->ox + x, y, f->oz + z);
                    fset(g, &col, x, y, z, m < 0.4f ? BLOCK_MOSSY_COBBLESTONE : (m < 0.7f ? BLOCK_STONE_BRICKS : BLOCK_MOSSY_STONE_BRICKS));
                }
            } else if (abs(x) < hw && abs(z) < hd) {
                fset(g, &col, x, -1, z, n < 0.6f ? BLOCK_COBBLESTONE : BLOCK_MOSSY_COBBLESTONE);
                fset(g, &col, x, 0, z, BLOCK_AIR);
            } else if (n < 0.08f) {
                fset(g, &col, x, 0, z, BLOCK_MOSSY_COBBLESTONE);   // Escombros
            }
        }
    // Columnas sueltas
    int pillars = rngRange(rng, 1, 3);
    for (int i = 0; i < pillars; i++) {
        int x = rngRange(rng, -hw + 1, hw - 1), z = rngRange(rng, -hd + 1, hd - 1), h = rngRange(rng, 2, 5);
        Frame col = { f->ox, fterrain(f, x, z), f->oz, f->rot };
        ffill(g, &col, x, 0, z, x, h - 1, z, BLOCK_STONE_BRICKS);
    }
}

// ============ DESIERTO ============

static void buildPyramid(GenCtx* g, const Frame* f) {
    const int R = 10;
    fground(g, f, -R, -R, R, R, BLOCK_SANDSTONE, 3);
    for (int k = 0; k <= R; k++) {
        int r = R - k;
        int b = (k == 3 || k == 7) ? BLOCK_TERRACOTTA_ORANGE : BLOCK_SANDSTONE;
        ffill(g, f, -r, k, -r, r, k, r, b);
    }
    fset(g, f, 0, R + 1, 0, BLOCK_GOLD_ORE);
    // Entrada y cámara interior
    ffill(g, f, -1, 0, -R, 1, 2, -2, BLOCK_AIR);
    ffill(g, f, -3, 0, -3, 3, 4, 3, BLOCK_AIR);
    ffill(g, f, -3, -1, -3, 3, -1, 3, BLOCK_TERRACOTTA_ORANGE);
    fset(g, f, 0, -1, 0, BLOCK_TERRACOTTA_WHITE);
    fset(g, f, -2, 3, -2, BLOCK_LANTERN); fset(g, f, 2, 3, 2, BLOCK_LANTERN);
    fset(g, f, -2, 0, 2, BLOCK_GOLD_ORE); fset(g, f, 2, 0, -2, BLOCK_DIAMOND_ORE);
    // Marco de la puerta
    ffill(g, f, -2, 0, -R - 1, -2, 3, -R - 1, BLOCK_TERRACOTTA_ORANGE);
    ffill(g, f,  2, 0, -R - 1,  2, 3, -R - 1, BLOCK_TERRACOTTA_ORANGE);
    ffill(g, f, -2, 3, -R - 1,  2, 3, -R - 1, BLOCK_TERRACOTTA_ORANGE);
}

static void buildDesertWell(GenCtx* g, const Frame* f) {
    fground(g, f, -2, -2, 2, 2, BLOCK_SANDSTONE, 5);
    ffill(g, f, -2, -1, -2, 2, -1, 2, BLOCK_SANDSTONE);
    for (int x = -1; x <= 1; x++)
        for (int z = -1; z <= 1; z++)
            fset(g, f, x, 0, z, (x == 0 && z == 0) ? BLOCK_WATER : BLOCK_SANDSTONE);
    ffill(g, f, 0, -3, 0, 0, -1, 0, BLOCK_WATER);
    int posts[4][2] = { {-1,-1}, {1,-1}, {-1,1}, {1,1} };
    for (int i = 0; i < 4; i++) ffill(g, f, posts[i][0], 1, posts[i][1], posts[i][0], 2, posts[i][1], BLOCK_SANDSTONE);
    ffill(g, f, -1, 3, -1, 1, 3, 1, BLOCK_SANDSTONE);
    fset(g, f, 0, 3, 0, BLOCK_TERRACOTTA_ORANGE);
}

// ============ NIEVE / PANTANO / JUNGLA ============

static void buildIgloo(GenCtx* g, const Frame* f) {
    const float R = 4.3f;
    fground(g, f, -5, -7, 5, 5, BLOCK_SNOW, 6);
    ffill(g, f, -4, -1, -4, 4, -1, 4, BLOCK_SNOW);
    for (int x = -5; x <= 5; x++)
        for (int y = 0; y <= 5; y++)
            for (int z = -5; z <= 5; z++) {
                float d = sqrtf((float)(x * x + y * y * 1.3f + z * z));
                if (d > R) continue;
                fset(g, f, x, y, z, d > R - 1.0f ? BLOCK_SNOW : BLOCK_AIR);
            }
    ffill(g, f, -3, -1, -3, 3, -1, 3, BLOCK_WOOL_WHITE);       // Alfombra
    fset(g, f, 0, 3, 0, BLOCK_LANTERN);
    fset(g, f, 4, 1, 0, BLOCK_PACKED_ICE); fset(g, f, -4, 1, 0, BLOCK_PACKED_ICE);  // Ventanas
    // Túnel de entrada
    for (int z = -6; z <= -3; z++) {
        fset(g, f, -1, 0, z, BLOCK_SNOW); fset(g, f, 1, 0, z, BLOCK_SNOW);
        fset(g, f, -1, 1, z, BLOCK_SNOW); fset(g, f, 1, 1, z, BLOCK_SNOW);
        fset(g, f, 0, 2, z, BLOCK_SNOW);
        fset(g, f, 0, 0, z, BLOCK_AIR);   fset(g, f, 0, 1, z, BLOCK_AIR);
    }
}

static void buildWitchHut(GenCtx* g, const Frame* f) {
    const int P = 3;  // Altura de la plataforma
    // Pilotes hasta el fondo del pantano
    int stilts[4][2] = { {-2, -3}, {2, -3}, {-2, 3}, {2, 3} };
    for (int i = 0; i < 4; i++) {
        int th = fterrain(f, stilts[i][0], stilts[i][1]);
        for (int y = th - 1 - f->oy; y < P; y++) fset(g, f, stilts[i][0], y, stilts[i][1], BLOCK_OAK_LOG);
    }
    ffill(g, f, -3, P, -4, 3, P, 4, BLOCK_SPRUCE_PLANKS);
    ffill(g, f, -2, P + 1, -2, 2, P + 3, 3, BLOCK_SPRUCE_PLANKS);
    ffill(g, f, -1, P + 1, -1, 1, P + 3, 2, BLOCK_AIR);
    for (int y = P + 1; y <= P + 3; y++) {
        int cs[4][2] = { {-2, -2}, {2, -2}, {-2, 3}, {2, 3} };
        for (int i = 0; i < 4; i++) fset(g, f, cs[i][0], y, cs[i][1], BLOCK_OAK_LOG);
    }
    fset(g, f, 0, P + 1, -2, BLOCK_AIR); fset(g, f, 0, P + 2, -2, BLOCK_AIR);
    fset(g, f, -2, P + 2, 1, BLOCK_GLASS); fset(g, f, 2, P + 2, 1, BLOCK_GLASS);
    // Tejado a dos aguas
    for (int k = 0; k <= 2; k++) {
        ffill(g, f, -3 + k, P + 4 + k, -3, -3 + k, P + 4 + k, 4, BLOCK_ROOF_DARK);
        ffill(g, f,  3 - k, P + 4 + k, -3,  3 - k, P + 4 + k, 4, BLOCK_ROOF_DARK);
    }
    ffill(g, f, 0, P + 6, -3, 0, P + 6, 4, BLOCK_ROOF_DARK);
    for (int k = 0; k <= 1; k++) for (int x = -2 + k; x <= 2 - k; x++) {
        fset(g, f, x, P + 4 + k, -2, BLOCK_SPRUCE_PLANKS);
        fset(g, f, x, P + 4 + k,  3, BLOCK_SPRUCE_PLANKS);
    }
    // Caldero, farol y setas
    fset(g, f, 1, P + 1, 2, BLOCK_COBBLESTONE);
    fset(g, f, 0, P + 3, 1, BLOCK_LANTERN);
    fset(g, f, -1, P + 1, 2, BLOCK_MUSHROOM_RED);
    fset(g, f, 2, P + 1, -4, BLOCK_PUMPKIN);
}

static void buildJungleTemple(GenCtx* g, const Frame* f) {
    fground(g, f, -8, -8, 8, 7, BLOCK_MOSSY_COBBLESTONE, 14);
    static const int TIERS[3][3] = { {7, 6, 4}, {5, 4, 4}, {3, 2, 3} };  // hw, hd, altura
    int y = 0;
    for (int t = 0; t < 3; t++) {
        int hw = TIERS[t][0], hd = TIERS[t][1], h = TIERS[t][2];
        for (int x = -hw; x <= hw; x++)
            for (int z = -hd; z <= hd; z++)
                for (int k = 0; k < h; k++) {
                    float n = posNoise(f->ox + x, f->oy + y + k, f->oz + z);
                    int b = n < 0.45f ? BLOCK_MOSSY_COBBLESTONE : (n < 0.85f ? BLOCK_COBBLESTONE : BLOCK_MOSS);
                    fset(g, f, x, y + k, z, b);
                }
        y += h;
    }
    // Escalinata frontal y cámaras
    for (int k = 0; k < y; k++) ffill(g, f, -1, k, -8 + k, 1, k, -8 + k, BLOCK_COBBLESTONE);
    for (int k = 0; k < y; k++) ffill(g, f, -1, k + 1, -8 + k, 1, k + 3, -8 + k, BLOCK_AIR);
    ffill(g, f, -5, 0, -4, 5, 2, 4, BLOCK_AIR);
    ffill(g, f, -1, 0, -6, 1, 2, -5, BLOCK_AIR);
    fset(g, f, -4, 2, 3, BLOCK_LANTERN); fset(g, f, 4, 2, 3, BLOCK_LANTERN);
    fset(g, f, 0, 0, 3, BLOCK_GOLD_ORE);
    ffill(g, f, -1, 8, -1, 1, 10, 1, BLOCK_AIR);
    fset(g, f, 0, 8, 0, BLOCK_LANTERN);
    // Lianas colgando por las paredes
    for (int i = -7; i <= 7; i += 2) {
        int len = 1 + (int)(posNoise(f->ox + i, 77, f->oz) * 4.0f);
        for (int k = 0; k < len; k++) fsoft(g, f, i, 3 - k, -7, BLOCK_JUNGLE_LEAVES);
    }
}

// ============ OTROS ============

static void buildStoneCircle(GenCtx* g, const Frame* f, Rng* rng) {
    const int N = 10;
    const float R = 7.0f;
    int prevX = 0, prevZ = 0, prevH = 0;
    for (int i = 0; i < N; i++) {
        float a = (float)i / (float)N * 6.2832f;
        int x = (int)lroundf(cosf(a) * R), z = (int)lroundf(sinf(a) * R);
        int h = rngRange(rng, 3, 5);
        bool lintel = rngChance(rng, 0.4f);
        Frame col = { f->ox, fterrain(f, x, z), f->oz, f->rot };
        for (int y = -1; y < h; y++)
            fset(g, &col, x, y, z, posNoise(f->ox + x, y, f->oz + z) < 0.3f ? BLOCK_MOSSY_COBBLESTONE : BLOCK_STONE);
        if (i > 0 && lintel && prevH >= 3 && h >= 3) {
            int top = col.oy + (h < prevH ? h : prevH);
            Frame lf = { f->ox, top, f->oz, f->rot };
            int steps = abs(x - prevX) > abs(z - prevZ) ? abs(x - prevX) : abs(z - prevZ);
            for (int s = 0; s <= steps; s++) {
                float t = steps ? (float)s / (float)steps : 0.0f;
                fset(g, &lf, prevX + (int)lroundf((x - prevX) * t), 0, prevZ + (int)lroundf((z - prevZ) * t), BLOCK_STONE);
            }
        }
        prevX = x; prevZ = z; prevH = h;
    }
    Frame center = subFrame(f, 0, 0, fterrain(f, 0, 0), 0);
    ffill(g, &center, -1, -1, -1, 1, 0, 1, BLOCK_STONE_BRICKS);
    fset(g, &center, 0, 1, 0, BLOCK_LANTERN);
}

static void buildLighthouse(GenCtx* g, const Frame* f) {
    const int H = 16;
    fground(g, f, -4, -4, 4, 4, BLOCK_COBBLESTONE, H + 8);
    for (int x = -4; x <= 4; x++)
        for (int z = -4; z <= 4; z++) {
            float d = sqrtf((float)(x * x + z * z));
            if (d <= 4.3f) ffill(g, f, x, -1, z, x, 0, z, BLOCK_COBBLESTONE);
            if (d <= 2.6f) {
                for (int y = 1; y <= H; y++) {
                    int stripe = ((y - 1) / 3) & 1 ? BLOCK_WOOL_RED : BLOCK_WOOL_WHITE;
                    fset(g, f, x, y, z, d > 1.6f ? stripe : BLOCK_AIR);
                }
            }
            if (d <= 3.6f) fset(g, f, x, H + 1, z, BLOCK_STONE_BRICKS);   // Balcón
            if (d > 2.8f && d <= 3.6f) fset(g, f, x, H + 2, z, ((x + z) & 1) ? BLOCK_STONE_BRICKS : BLOCK_AIR);
            if (d <= 1.9f) {
                for (int y = H + 2; y <= H + 4; y++) fset(g, f, x, y, z, d > 0.9f ? BLOCK_GLASS : BLOCK_LANTERN);
                fset(g, f, x, H + 5, z, BLOCK_ROOF_RED);
            }
        }
    fset(g, f, 0, H + 6, 0, BLOCK_ROOF_RED);
    fset(g, f, 0, 1, -2, BLOCK_AIR); fset(g, f, 0, 2, -2, BLOCK_AIR);
    for (int y = 4; y < H; y += 5) fset(g, f, 2, y, 0, BLOCK_GLASS);
}

static void buildCamp(GenCtx* g, const Frame* f, Rng* rng) {
    static const uint8_t TENTS[4] = { BLOCK_WOOL_WHITE, BLOCK_WOOL_RED, BLOCK_WOOL_BLUE, BLOCK_WOOL_YELLOW };
    int wool = TENTS[rngRange(rng, 0, 3)];
    fground(g, f, -4, -4, 4, 4, BLOCK_DIRT, 4);
    // Tienda en A
    for (int z = 0; z <= 3; z++)
        for (int k = 0; k <= 2; k++) {
            fset(g, f, -2 + k, k, z, wool);
            fset(g, f,  2 - k, k, z, wool);
        }
    ffill(g, f, -1, 0, 3, 1, 1, 3, wool);
    fset(g, f, 0, 0, 2, BLOCK_WOOL_RED);
    // Hoguera con troncos para sentarse
    fset(g, f, 0, -1, -3, BLOCK_LANTERN);
    fset(g, f, -2, 0, -3, BLOCK_OAK_LOG); fset(g, f, 2, 0, -3, BLOCK_OAK_LOG);
    fset(g, f, 0, -1, -2, BLOCK_COBBLESTONE); fset(g, f, 0, -1, -4, BLOCK_COBBLESTONE);
    fset(g, f, -1, -1, -3, BLOCK_COBBLESTONE); fset(g, f, 1, -1, -3, BLOCK_COBBLESTONE);
    fset(g, f, 3, 0, 1, BLOCK_HAY); fset(g, f, 3, 0, 2, BLOCK_PLANKS);
}

static void pagodaRoof(GenCtx* g, const Frame* f, int y, int r) {
    for (int x = -r; x <= r; x++)
        for (int z = -r; z <= r; z++) {
            bool edge = abs(x) == r || abs(z) == r;
            fset(g, f, x, y, z, BLOCK_ROOF_DARK);
            if (edge && abs(x) == r && abs(z) == r) fset(g, f, x, y + 1, z, BLOCK_ROOF_DARK);  // Puntas
        }
    for (int x = -r + 1; x <= r - 1; x++)
        for (int z = -r + 1; z <= r - 1; z++)
            if (abs(x) == r - 1 || abs(z) == r - 1) fset(g, f, x, y + 1, z, BLOCK_ROOF_DARK);
    fset(g, f, -r, y - 1, -r, BLOCK_LANTERN); fset(g, f, r, y - 1, r, BLOCK_LANTERN);
    fset(g, f, -r, y - 1,  r, BLOCK_LANTERN); fset(g, f, r, y - 1, -r, BLOCK_LANTERN);
}

static void buildPagoda(GenCtx* g, const Frame* f) {
    fground(g, f, -5, -6, 5, 5, BLOCK_STONE_BRICKS, 16);
    ffill(g, f, -5, -1, -5, 5, 0, 5, BLOCK_STONE_BRICKS);
    ffill(g, f, -1, 0, -6, 1, 0, -6, BLOCK_STONE_BRICKS);
    int y = 1;
    static const int LEVELS[3] = { 3, 2, 1 };
    for (int l = 0; l < 3; l++) {
        int r = LEVELS[l];
        for (int x = -r; x <= r; x++)
            for (int z = -r; z <= r; z++)
                for (int k = 0; k < 3; k++) {
                    bool edge = abs(x) == r || abs(z) == r;
                    bool pillar = abs(x) == r && abs(z) == r;
                    int b = !edge ? BLOCK_AIR : (pillar ? BLOCK_WOOL_RED : (k == 1 ? BLOCK_GLASS : BLOCK_PLANKS));
                    fset(g, f, x, y + k, z, b);
                }
        if (l == 0) { fset(g, f, 0, y, -r, BLOCK_AIR); fset(g, f, 0, y + 1, -r, BLOCK_AIR); }
        pagodaRoof(g, f, y + 3, r + 2);
        y += 5;
    }
    ffill(g, f, 0, y - 1, 0, 0, y + 1, 0, BLOCK_OAK_LOG);
    fset(g, f, 0, y + 2, 0, BLOCK_LANTERN);
}

// ============ SELECCIÓN Y COLOCACIÓN ============

typedef struct { StructureType type; float weight; } StructChoice;

static const StructChoice BIOME_STRUCTS[BIOME_COUNT][6] = {
    [BIOME_PLAINS]        = {{STRUCT_VILLAGE, 0.45f}, {STRUCT_STONE_CIRCLE, 0.15f}, {STRUCT_CAMP, 0.15f},
                             {STRUCT_HOUSE, 0.10f}, {STRUCT_RUINS, 0.10f}, {STRUCT_WATCHTOWER, 0.05f}},
    [BIOME_FOREST]        = {{STRUCT_HOUSE, 0.30f}, {STRUCT_RUINS, 0.25f}, {STRUCT_WATCHTOWER, 0.20f}, {STRUCT_CAMP, 0.25f}},
    [BIOME_BIRCH_FOREST]  = {{STRUCT_HOUSE, 0.35f}, {STRUCT_RUINS, 0.25f}, {STRUCT_CAMP, 0.25f}, {STRUCT_STONE_CIRCLE, 0.15f}},
    [BIOME_AUTUMN_FOREST] = {{STRUCT_HOUSE, 0.35f}, {STRUCT_RUINS, 0.30f}, {STRUCT_CAMP, 0.35f}},
    [BIOME_CHERRY_GROVE]  = {{STRUCT_PAGODA, 0.75f}, {STRUCT_CAMP, 0.25f}},
    [BIOME_TAIGA]         = {{STRUCT_CABIN, 0.50f}, {STRUCT_WATCHTOWER, 0.25f}, {STRUCT_CAMP, 0.25f}},
    [BIOME_SNOWY]         = {{STRUCT_IGLOO, 0.80f}, {STRUCT_CABIN, 0.20f}},
    [BIOME_DESERT]        = {{STRUCT_PYRAMID, 0.45f}, {STRUCT_DESERT_WELL, 0.30f}, {STRUCT_VILLAGE, 0.25f}},
    [BIOME_BADLANDS]      = {{STRUCT_RUINS, 0.50f}, {STRUCT_DESERT_WELL, 0.50f}},
    [BIOME_SAVANNA]       = {{STRUCT_VILLAGE, 0.50f}, {STRUCT_CAMP, 0.30f}, {STRUCT_RUINS, 0.20f}},
    [BIOME_JUNGLE]        = {{STRUCT_JUNGLE_TEMPLE, 0.80f}, {STRUCT_RUINS, 0.20f}},
    [BIOME_SWAMP]         = {{STRUCT_WITCH_HUT, 1.0f}},
    [BIOME_MOUNTAINS]     = {{STRUCT_CASTLE, 0.60f}, {STRUCT_WATCHTOWER, 0.40f}},
    [BIOME_BEACH]         = {{STRUCT_LIGHTHOUSE, 0.35f}, {STRUCT_CAMP, 0.10f}},   /* resto: nada */
};

// Estructura (como mucho una) de una celda de la rejilla. Determinista.
static bool structureInCell(int cellX, int cellZ, Structure* out) {
    uint32_t h = hash2i(cellX, cellZ, SALT_STRUCT);
    if (hashToUnit(h) > 0.65f) return false;

    const int margin = STRUCT_MAX_RADIUS + 2;
    const int span   = STRUCT_CELL_SIZE - 2 * margin;
    uint32_t h2 = hashMix(h);
    int x = cellX * STRUCT_CELL_SIZE + margin + (int)(h2 % (uint32_t)span);
    int z = cellZ * STRUCT_CELL_SIZE + margin + (int)((h2 >> 12) % (uint32_t)span);

    Column c = sampleColumn(x, z);
    const StructChoice* choices = BIOME_STRUCTS[c.biome];
    float pick = hashToUnit(hashMix(h2)), acc = 0.0f;
    StructureType type = STRUCT_NONE;
    for (int i = 0; i < 6 && choices[i].weight > 0.0f; i++) {
        acc += choices[i].weight;
        if (pick < acc) { type = choices[i].type; break; }
    }
    if (type == STRUCT_NONE) return false;

    // Altura base: media del centro y cuatro puntos alrededor; descarta laderas muy bruscas
    int r = STRUCT_INFO[type].radius;
    if (type == STRUCT_VILLAGE) r = 12;
    int hs[5] = { c.height, terrainHeight(x - r, z - r), terrainHeight(x + r, z - r),
                  terrainHeight(x - r, z + r), terrainHeight(x + r, z + r) };
    int mn = hs[0], mx = hs[0], sum = 0;
    for (int i = 0; i < 5; i++) { sum += hs[i]; if (hs[i] < mn) mn = hs[i]; if (hs[i] > mx) mx = hs[i]; }

    bool hilly = type == STRUCT_CASTLE || type == STRUCT_WATCHTOWER;
    if (mx - mn > (hilly ? 24 : 9)) return false;
    if (type != STRUCT_WITCH_HUT && c.height < SEA_LEVEL) return false;

    out->type = type;
    out->x = x; out->z = z;
    out->y = (type == STRUCT_VILLAGE || type == STRUCT_WITCH_HUT) ? c.height : (sum + 2) / 5;
    if (out->y < SEA_LEVEL) out->y = SEA_LEVEL;
    out->rot = (int)((h2 >> 24) & 3);
    out->rnd = hashMix(h2 ^ 0x27d4eb2dU);
    return true;
}

int findStructures(int minX, int minZ, int maxX, int maxZ, Structure* out, int maxOut) {
    int n = 0;
    int c0x = floorDiv(minX - STRUCT_MAX_RADIUS, STRUCT_CELL_SIZE);
    int c0z = floorDiv(minZ - STRUCT_MAX_RADIUS, STRUCT_CELL_SIZE);
    int c1x = floorDiv(maxX + STRUCT_MAX_RADIUS, STRUCT_CELL_SIZE);
    int c1z = floorDiv(maxZ + STRUCT_MAX_RADIUS, STRUCT_CELL_SIZE);
    for (int cx = c0x; cx <= c1x; cx++)
        for (int cz = c0z; cz <= c1z; cz++) {
            Structure s;
            if (!structureInCell(cx, cz, &s)) continue;
            int r = STRUCT_INFO[s.type].radius;
            if (s.x + r < minX || s.x - r > maxX || s.z + r < minZ || s.z - r > maxZ) continue;
            if (n < maxOut) out[n++] = s;
        }
    return n;
}

void buildStructure(GenCtx* g, const Structure* s) {
    // Descarta rápido las estructuras que no tocan este chunk
    int r = STRUCT_INFO[s->type].radius + 1;
    if (s->x + r < g->x0 || s->x - r >= g->x0 + CHUNK_SIZE ||
        s->z + r < g->z0 || s->z - r >= g->z0 + CHUNK_SIZE) return;

    Frame f   = { s->x, s->y, s->z, s->rot };
    Rng   rng = { s->rnd };
    BiomeType biome = biomeAt(s->x, s->z);

    switch (s->type) {
        case STRUCT_VILLAGE:       buildVillage(g, &f, biome, &rng); break;
        case STRUCT_HOUSE: {
            HouseStyle st = randomVillageStyle(biome, &rng);
            buildHouse(g, &f, 3, 2, rngChance(&rng, 0.3f) ? 2 : 1, &st, &rng);
            break;
        }
        case STRUCT_CABIN: {
            HouseStyle st = randomVillageStyle(BIOME_TAIGA, &rng);
            buildHouse(g, &f, 3, 2, 1, &st, &rng);
            break;
        }
        case STRUCT_WATCHTOWER:    roundTower(g, &f, 0, 0, 3, 12 + rngRange(&rng, 0, 4), BLOCK_COBBLESTONE,
                                              rngChance(&rng, 0.5f) ? BLOCK_ROOF_DARK : BLOCK_AIR, true); break;
        case STRUCT_CASTLE:        buildCastle(g, &f, &rng); break;
        case STRUCT_RUINS:         buildRuins(g, &f, &rng); break;
        case STRUCT_PYRAMID:       buildPyramid(g, &f); break;
        case STRUCT_DESERT_WELL:   buildDesertWell(g, &f); break;
        case STRUCT_IGLOO:         buildIgloo(g, &f); break;
        case STRUCT_WITCH_HUT:     buildWitchHut(g, &f); break;
        case STRUCT_JUNGLE_TEMPLE: buildJungleTemple(g, &f); break;
        case STRUCT_STONE_CIRCLE:  buildStoneCircle(g, &f, &rng); break;
        case STRUCT_LIGHTHOUSE:    buildLighthouse(g, &f); break;
        case STRUCT_CAMP:          buildCamp(g, &f, &rng); break;
        case STRUCT_PAGODA:        buildPagoda(g, &f); break;
        default: break;
    }
}
