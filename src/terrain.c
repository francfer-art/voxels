#include "../include/types.h"
#include "../include/blocks.h"
#include "../include/noise.h"
#include "../include/terrain.h"
#include "../include/worldgen.h"

// Cada campo de ruido usa su propia "sal" para no correlacionarse con los demás
enum {
    SALT_CONT = 11, SALT_HILLS, SALT_MOUNT, SALT_RIDGE, SALT_RIVER,
    SALT_TEMP, SALT_HUMID, SALT_WEIRD, SALT_SURFACE, SALT_ORE,
    SALT_PLANT, SALT_FLOWERS, SALT_FLOWER_COLOR, SALT_BANDS
};

static inline float smooth01(float e0, float e1, float x) {
    float t = clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// ============ CLIMA Y ALTURA ============

typedef struct {
    float cont;    // "Continentalidad": < 0 océano, > 0 tierra
    float temp, humid, weird;
    float river, swamp, mountain;
} Climate;

static Climate climateAt(float x, float z) {
    Climate c;
    c.cont  = fbm2(x * 0.0028f, z * 0.0028f, 4, SALT_CONT) + 0.10f;
    c.temp  = fbm2(x * 0.0012f, z * 0.0012f, 3, SALT_TEMP);
    c.humid = fbm2(x * 0.0015f, z * 0.0015f, 3, SALT_HUMID);
    c.weird = fbm2(x * 0.0026f, z * 0.0026f, 2, SALT_WEIRD);

    float land  = smooth01(-0.05f, 0.12f, c.cont);
    c.mountain  = smooth01(0.02f, 0.26f, fbm2(x * 0.0030f, z * 0.0030f, 3, SALT_MOUNT)) * land;

    float r     = fabsf(fbm2(x * 0.0030f, z * 0.0030f, 3, SALT_RIVER));
    c.river     = (1.0f - smooth01(0.010f, 0.040f, r)) * land * (1.0f - c.mountain * 0.85f);

    c.swamp     = smooth01(0.12f, 0.24f, c.humid) *
                  smooth01(-0.06f, 0.02f, c.temp) * (1.0f - smooth01(0.16f, 0.24f, c.temp)) *
                  land * (1.0f - c.mountain);
    return c;
}

static int heightFromClimate(float x, float z, const Climate* c) {
    float land  = smooth01(-0.05f, 0.12f, c->cont);
    float base  = (float)SEA_LEVEL + 2.0f + c->cont * 30.0f;
    float hills = fbm2(x * 0.016f, z * 0.016f, 3, SALT_HILLS) * (2.0f + 7.0f * land);
    float ridge = ridged2(x * 0.0085f, z * 0.0085f, 4, SALT_RIDGE);
    float h     = base + hills + c->mountain * powf(ridge, 1.5f) * 55.0f;

    h = lerpf(h, (float)SEA_LEVEL + 0.3f, c->swamp * 0.85f);       // Pantanos: llanos y encharcados
    h = lerpf(h, (float)SEA_LEVEL - 3.0f, c->river);               // Ríos

    return (int)clampf(floorf(h), 4.0f, (float)(WORLD_HEIGHT - 12));
}

static BiomeType classify(int h, const Climate* c) {
    float temp = c->temp - fmaxf(0.0f, (float)(h - SEA_LEVEL - 16)) * 0.012f;  // Más frío en altura

    if (h < SEA_LEVEL) {
        if (c->river > 0.45f) return BIOME_RIVER;
        return BIOME_OCEAN;
    }
    if (h >= SEA_LEVEL + 28)                  return BIOME_MOUNTAINS;
    if (c->swamp > 0.45f && h <= SEA_LEVEL + 3) return BIOME_SWAMP;
    if (h <= SEA_LEVEL + 1 && c->river < 0.2f && c->cont < 0.06f)
        return temp < -0.26f ? BIOME_SNOWY : BIOME_BEACH;

    if (temp < -0.26f) return BIOME_SNOWY;
    if (temp < -0.14f) return BIOME_TAIGA;
    if (temp <  0.03f) {
        if (c->humid < -0.12f) return BIOME_PLAINS;
        if (c->weird >  0.22f) return BIOME_CHERRY_GROVE;
        if (c->humid <  0.06f) return (c->weird < -0.12f) ? BIOME_AUTUMN_FOREST : BIOME_FOREST;
        return BIOME_BIRCH_FOREST;
    }
    if (temp < 0.14f) {
        if (c->humid < -0.16f) return BIOME_SAVANNA;
        if (c->humid <  0.04f) return BIOME_PLAINS;
        if (c->weird >  0.18f) return BIOME_CHERRY_GROVE;
        return BIOME_FOREST;
    }
    if (c->humid < -0.04f) return (c->weird > 0.08f) ? BIOME_BADLANDS : BIOME_DESERT;
    if (c->humid <  0.10f) return BIOME_SAVANNA;
    return BIOME_JUNGLE;
}

Column sampleColumn(int wx, int wz) {
    Climate c = climateAt((float)wx, (float)wz);
    Column col;
    col.height      = heightFromClimate((float)wx, (float)wz, &c);
    col.biome       = classify(col.height, &c);
    col.temperature = c.temp;
    col.humidity    = c.humid;
    col.river       = c.river;
    return col;
}

int terrainHeight(int wx, int wz) {
    Climate c = climateAt((float)wx, (float)wz);
    return heightFromClimate((float)wx, (float)wz, &c);
}

BiomeType biomeAt(int wx, int wz) {
    return sampleColumn(wx, wz).biome;
}

// ============ DATOS DE BIOMAS ============

typedef struct {
    const char* name;
    float grass[3];
    float foliage[3];
    float map[3];
} BiomeInfo;

static const BiomeInfo BIOME_INFO[BIOME_COUNT] = {
    [BIOME_OCEAN]         = {"OCEANO",         {0.45f,0.70f,0.30f}, {0.35f,0.60f,0.22f}, {0.13f,0.30f,0.62f}},
    [BIOME_RIVER]         = {"RIO",         {0.45f,0.70f,0.30f}, {0.35f,0.60f,0.22f}, {0.25f,0.48f,0.85f}},
    [BIOME_BEACH]         = {"PLAYA",         {0.55f,0.75f,0.30f}, {0.40f,0.62f,0.22f}, {0.93f,0.87f,0.62f}},
    [BIOME_PLAINS]        = {"LLANURA",        {0.49f,0.75f,0.26f}, {0.35f,0.62f,0.18f}, {0.55f,0.78f,0.33f}},
    [BIOME_FOREST]        = {"BOSQUE",        {0.40f,0.68f,0.22f}, {0.28f,0.56f,0.15f}, {0.18f,0.52f,0.18f}},
    [BIOME_BIRCH_FOREST]  = {"ABEDULAR",  {0.50f,0.74f,0.32f}, {0.42f,0.64f,0.26f}, {0.42f,0.66f,0.30f}},
    [BIOME_AUTUMN_FOREST] = {"BOSQUE OTONAL", {0.62f,0.66f,0.25f}, {0.80f,0.52f,0.15f}, {0.85f,0.48f,0.15f}},
    [BIOME_CHERRY_GROVE]  = {"CEREZAL",  {0.52f,0.78f,0.36f}, {0.40f,0.66f,0.26f}, {0.96f,0.66f,0.80f}},
    [BIOME_TAIGA]         = {"TAIGA",         {0.40f,0.60f,0.33f}, {0.24f,0.44f,0.26f}, {0.20f,0.40f,0.32f}},
    [BIOME_SNOWY]         = {"TUNDRA NEVADA",  {0.50f,0.65f,0.55f}, {0.36f,0.52f,0.42f}, {0.92f,0.95f,0.98f}},
    [BIOME_DESERT]        = {"DESIERTO",        {0.75f,0.70f,0.40f}, {0.62f,0.62f,0.32f}, {0.96f,0.84f,0.50f}},
    [BIOME_BADLANDS]      = {"BADLANDS",      {0.72f,0.62f,0.38f}, {0.60f,0.55f,0.30f}, {0.78f,0.40f,0.20f}},
    [BIOME_SAVANNA]       = {"SABANA",       {0.74f,0.72f,0.33f}, {0.58f,0.62f,0.22f}, {0.74f,0.72f,0.33f}},
    [BIOME_JUNGLE]        = {"JUNGLA",        {0.30f,0.75f,0.15f}, {0.20f,0.62f,0.10f}, {0.10f,0.62f,0.10f}},
    [BIOME_SWAMP]         = {"PANTANO",         {0.40f,0.50f,0.25f}, {0.33f,0.44f,0.20f}, {0.30f,0.38f,0.25f}},
    [BIOME_MOUNTAINS]     = {"CORDILLERA",     {0.45f,0.62f,0.38f}, {0.30f,0.50f,0.28f}, {0.55f,0.55f,0.58f}},
};

const char* biomeName(BiomeType b)                   { return BIOME_INFO[b].name; }
void biomeGrassColor(BiomeType b, float out[3])      { memcpy(out, BIOME_INFO[b].grass,   sizeof(float) * 3); }
void biomeFoliageColor(BiomeType b, float out[3])    { memcpy(out, BIOME_INFO[b].foliage, sizeof(float) * 3); }
void biomeMapColor(BiomeType b, float out[3])        { memcpy(out, BIOME_INFO[b].map,     sizeof(float) * 3); }

// ============ SUPERFICIE ============

typedef struct {
    uint8_t top, filler, deep;
    int     fillerDepth, deepDepth;
} Surface;

static const uint8_t BADLANDS_BANDS[] = {
    BLOCK_TERRACOTTA, BLOCK_TERRACOTTA_ORANGE, BLOCK_TERRACOTTA_ORANGE, BLOCK_TERRACOTTA_YELLOW,
    BLOCK_TERRACOTTA, BLOCK_TERRACOTTA_WHITE, BLOCK_TERRACOTTA_RED, BLOCK_TERRACOTTA,
    BLOCK_TERRACOTTA_BROWN, BLOCK_TERRACOTTA_ORANGE, BLOCK_TERRACOTTA_RED, BLOCK_TERRACOTTA_WHITE,
};
#define NUM_BANDS (int)(sizeof(BADLANDS_BANDS) / sizeof(BADLANDS_BANDS[0]))

static uint8_t badlandsBand(int wx, int y, int wz) {
    int off = (int)(perlin2(wx * 0.02f, wz * 0.02f, SALT_BANDS) * 3.0f);
    return BADLANDS_BANDS[floorMod(y + off, NUM_BANDS)];
}

static Surface surfaceFor(const Column* col, int slope, int wx, int wz) {
    Surface s = { BLOCK_GRASS, BLOCK_DIRT, BLOCK_STONE, 3, 0 };
    float patch = perlin2(wx * 0.08f, wz * 0.08f, SALT_SURFACE);
    int   h     = col->height;

    switch (col->biome) {
        case BIOME_OCEAN:
        case BIOME_RIVER:
            s.top    = patch > 0.35f ? BLOCK_GRAVEL : (patch < -0.40f ? BLOCK_CLAY : BLOCK_SAND);
            s.filler = BLOCK_SAND;
            if (h < SEA_LEVEL - 10 && patch > 0.0f) s.top = BLOCK_GRAVEL;
            break;
        case BIOME_BEACH:
            s.top = patch > 0.5f ? BLOCK_GRAVEL : BLOCK_SAND;
            s.filler = BLOCK_SAND; s.deep = BLOCK_SANDSTONE; s.deepDepth = 2;
            break;
        case BIOME_DESERT:
            s.top = BLOCK_SAND; s.filler = BLOCK_SAND; s.fillerDepth = 4;
            s.deep = BLOCK_SANDSTONE; s.deepDepth = 5;
            break;
        case BIOME_BADLANDS:
            s.top = (h < SEA_LEVEL + 12 && slope < 3) ? BLOCK_RED_SAND : badlandsBand(wx, h - 1, wz);
            s.filler = BLOCK_TERRACOTTA; s.fillerDepth = 16;  // Se sustituye por bandas
            break;
        case BIOME_SNOWY:
            s.top = BLOCK_SNOW;
            break;
        case BIOME_TAIGA:
            s.top = patch > 0.25f ? BLOCK_PODZOL : BLOCK_GRASS;
            break;
        case BIOME_SWAMP:
            s.top = patch > 0.30f ? BLOCK_MUD : BLOCK_GRASS;
            break;
        case BIOME_JUNGLE:
            s.top = patch > 0.50f ? BLOCK_MOSS : BLOCK_GRASS;
            break;
        case BIOME_MOUNTAINS: {
            int snowLine = SEA_LEVEL + 40 + (int)(hash2i(wx, wz, SALT_SURFACE) % 4);
            if (h >= snowLine)                     { s.top = BLOCK_SNOW;   s.filler = BLOCK_STONE; }
            else if (slope >= 2 || patch > 0.30f)  { s.top = BLOCK_STONE;  s.filler = BLOCK_STONE; }
            else if (patch < -0.45f)               { s.top = BLOCK_GRAVEL; s.filler = BLOCK_STONE; }
            s.fillerDepth = 1;
            break;
        }
        default:
            break;
    }

    // Acantilados: roca desnuda en pendientes fuertes
    bool sandy = col->biome == BIOME_DESERT || col->biome == BIOME_BADLANDS ||
                 col->biome == BIOME_BEACH  || col->biome == BIOME_OCEAN || col->biome == BIOME_RIVER;
    if (slope >= 4 && !sandy) { s.top = BLOCK_STONE; s.filler = BLOCK_STONE; }
    if (col->biome == BIOME_DESERT && slope >= 4) s.top = BLOCK_SANDSTONE;
    // Cumbres nevadas en cualquier bioma
    if (h >= SEA_LEVEL + 46 && col->biome != BIOME_DESERT && col->biome != BIOME_BADLANDS)
        s.top = BLOCK_SNOW;
    return s;
}

static uint8_t stoneOrOre(int wx, int y, int wz) {
    // Vetas en grupos de 2x2x2 para que se vean como filones
    float cluster = hashToUnit(hash3i(wx >> 1, y >> 1, wz >> 1, SALT_ORE));
    if (hashToUnit(hash3i(wx, y, wz, SALT_ORE + 1)) > 0.7f) return BLOCK_STONE;
    if (y < 16 && cluster < 0.004f) return BLOCK_DIAMOND_ORE;
    if (y < 32 && cluster < 0.010f) return BLOCK_GOLD_ORE;
    if (y < 56 && cluster < 0.024f) return BLOCK_IRON_ORE;
    if (cluster < 0.045f)           return BLOCK_COAL_ORE;
    return BLOCK_STONE;
}

// ============ DECORACIÓN (plantas sueltas) ============

static const uint8_t MEADOW_FLOWERS[] = {
    BLOCK_FLOWER_RED, BLOCK_FLOWER_YELLOW, BLOCK_FLOWER_BLUE,
    BLOCK_FLOWER_WHITE, BLOCK_FLOWER_PURPLE, BLOCK_FLOWER_PINK
};

static void decorateColumn(GenCtx* g, int wx, int wz, const Column* col, uint8_t top, bool nearWater) {
    int y = col->height;
    if (y >= WORLD_HEIGHT - 3 || y < SEA_LEVEL) return;
    if (genGet(g, wx, y, wz) != BLOCK_AIR) return;

    uint32_t h  = hash2i(wx, wz, SALT_PLANT);
    float    r  = hashToUnit(h);
    float    r2 = hashToUnit(hashMix(h));

    bool grassy = top == BLOCK_GRASS || top == BLOCK_PODZOL || top == BLOCK_MOSS || top == BLOCK_MUD;
    bool sandy  = top == BLOCK_SAND  || top == BLOCK_RED_SAND;

    // Caña de azúcar junto al agua
    if (nearWater && (grassy || sandy) && r < 0.18f) {
        int hgt = 1 + (int)(r2 * 3.0f);
        for (int i = 0; i < hgt; i++) genSet(g, wx, y + i, wz, BLOCK_SUGAR_CANE);
        return;
    }

    if (sandy) {
        if ((col->biome == BIOME_DESERT || col->biome == BIOME_BADLANDS) && r < 0.012f)
            genSet(g, wx, y, wz, BLOCK_DEAD_BUSH);
        return;
    }
    if (top == BLOCK_TERRACOTTA || (top >= BLOCK_TERRACOTTA_ORANGE && top <= BLOCK_TERRACOTTA_BROWN)) {
        if (r < 0.01f) genSet(g, wx, y, wz, BLOCK_DEAD_BUSH);
        return;
    }
    if (!grassy) return;

    // Prados de flores: manchas de un mismo color
    float meadow  = perlin2(wx * 0.045f, wz * 0.045f, SALT_FLOWERS);
    int   flowerC = (int)((perlin2(wx * 0.02f, wz * 0.02f, SALT_FLOWER_COLOR) + 1.0f) * 3.0f);
    uint8_t meadowFlower = MEADOW_FLOWERS[flowerC < 0 ? 0 : (flowerC > 5 ? 5 : flowerC)];

    float grass = 0.0f, fern = 0.0f, flower = 0.0f, mushroom = 0.0f, special = 0.0f;
    uint8_t flowerType = meadowFlower, specialType = BLOCK_AIR;

    switch (col->biome) {
        case BIOME_PLAINS:        grass = 0.30f; flower = meadow > 0.30f ? 0.25f : 0.02f;
                                  special = 0.0008f; specialType = BLOCK_PUMPKIN; break;
        case BIOME_FOREST:        grass = 0.20f; fern = 0.05f; flower = 0.02f; mushroom = 0.01f; break;
        case BIOME_BIRCH_FOREST:  grass = 0.25f; flower = meadow > 0.2f ? 0.12f : 0.03f;
                                  flowerType = (r2 < 0.5f) ? BLOCK_FLOWER_WHITE : BLOCK_FLOWER_YELLOW; break;
        case BIOME_AUTUMN_FOREST: grass = 0.15f; fern = 0.06f; mushroom = 0.015f;
                                  special = 0.004f; specialType = BLOCK_PUMPKIN; break;
        case BIOME_CHERRY_GROVE:  grass = 0.20f; flower = 0.14f;
                                  flowerType = (r2 < 0.8f) ? BLOCK_FLOWER_PINK : BLOCK_FLOWER_WHITE; break;
        case BIOME_TAIGA:         grass = 0.10f; fern = 0.18f; mushroom = 0.015f;
                                  flowerType = BLOCK_FLOWER_BLUE; flower = 0.005f; break;
        case BIOME_SAVANNA:       grass = 0.45f; flower = 0.004f; flowerType = BLOCK_FLOWER_YELLOW; break;
        case BIOME_JUNGLE:        grass = 0.25f; fern = 0.25f; flower = 0.01f; flowerType = BLOCK_FLOWER_RED;
                                  special = 0.004f; specialType = BLOCK_MELON; break;
        case BIOME_SWAMP:         grass = 0.10f; mushroom = 0.04f; flower = 0.02f; flowerType = BLOCK_FLOWER_BLUE; break;
        case BIOME_MOUNTAINS:     grass = 0.12f; flower = 0.01f; flowerType = BLOCK_FLOWER_PURPLE; break;
        case BIOME_RIVER:
        case BIOME_BEACH:         grass = 0.15f; break;
        default: break;
    }

    float acc = special;
    if (r < acc) { genSet(g, wx, y, wz, specialType); return; }
    if (r < (acc += flower))   { genSet(g, wx, y, wz, flowerType); return; }
    if (r < (acc += mushroom)) { genSet(g, wx, y, wz, r2 < 0.5f ? BLOCK_MUSHROOM_RED : BLOCK_MUSHROOM_BROWN); return; }
    if (r < (acc += fern))     { genSet(g, wx, y, wz, BLOCK_FERN); return; }
    if (r < (acc += grass))    { genSet(g, wx, y, wz, BLOCK_TALL_GRASS); return; }
}

// ============ MUNDO DE EXPOSICIÓN ============

bool showcaseWorld = false;

// Árboles en tres filas de seis (z = 0, 15, 30) y bloques en una rejilla (z >= 46)
static void generateShowcase(Chunk* chunk, GenCtx* g) {
    const int G = SHOWCASE_GROUND;
    for (int x = 0; x < CHUNK_SIZE; x++)
        for (int z = 0; z < CHUNK_SIZE; z++) {
            chunk->biomes[x][z] = BIOME_PLAINS;
            for (int y = 0; y < WORLD_HEIGHT; y++)
                chunk->blocks[x][y][z] = y < G - 4 ? BLOCK_STONE : (y < G - 1 ? BLOCK_DIRT : (y == G - 1 ? BLOCK_GRASS : BLOCK_AIR));
        }

    for (int k = 0; k < TREE_KIND_COUNT; k++) {
        int tx = (k % 6) * 12, tz = (k / 6) * 15;
        bool sandy = k == TREE_CACTUS || k == TREE_DEAD || k == TREE_PALM;
        if (sandy) genFill(g, tx - 2, G - 1, tz - 2, tx + 2, G - 1, tz + 2, BLOCK_SAND);
        Rng rng = { 1234U + (uint32_t)k * 7919U };
        growTree(g, (TreeKind)k, tx, G, tz, &rng);
    }

    int i = 0;
    for (int b = 1; b < BLOCK_COUNT; b++) {
        if (BLOCKS[b].shape == SHAPE_LIQUID) continue;
        int bx = (i % 16) * 2, bz = 46 + (i / 16) * 2;
        genSet(g, bx, G, bz, b);
        i++;
    }
}

// ============ GENERACIÓN DEL CHUNK ============

void generateChunk(Chunk* chunk) {
    GenCtx g = { chunk, chunk->cx * CHUNK_SIZE, chunk->cz * CHUNK_SIZE };

    if (showcaseWorld) {
        generateShowcase(chunk, &g);
        memset(chunk->water, 0, sizeof(chunk->water));
        chunk->generated = chunk->dirty = true;
        return;
    }

    // Alturas con un borde de 1 bloque para calcular pendientes
    int heights[CHUNK_SIZE + 2][CHUNK_SIZE + 2];
    for (int x = -1; x <= CHUNK_SIZE; x++)
        for (int z = -1; z <= CHUNK_SIZE; z++)
            heights[x + 1][z + 1] = terrainHeight(g.x0 + x, g.z0 + z);

    Column  cols[CHUNK_SIZE][CHUNK_SIZE];
    uint8_t tops[CHUNK_SIZE][CHUNK_SIZE];

    // 1) Terreno base
    for (int x = 0; x < CHUNK_SIZE; x++) {
        for (int z = 0; z < CHUNK_SIZE; z++) {
            int wx = g.x0 + x, wz = g.z0 + z;
            Column col = sampleColumn(wx, wz);
            cols[x][z] = col;
            chunk->biomes[x][z] = (uint8_t)col.biome;

            int h = col.height, slope = 0;
            int nb[4] = { heights[x][z + 1], heights[x + 2][z + 1], heights[x + 1][z], heights[x + 1][z + 2] };
            for (int i = 0; i < 4; i++) slope = abs(nb[i] - h) > slope ? abs(nb[i] - h) : slope;

            Surface s   = surfaceFor(&col, slope, wx, wz);
            bool frozen = col.temperature < -0.26f || col.biome == BIOME_SNOWY;
            tops[x][z]  = s.top;

            for (int y = 0; y < WORLD_HEIGHT; y++) {
                uint8_t b = BLOCK_AIR;
                if (y < h) {
                    int depth = h - 1 - y;
                    if (depth == 0)                                b = s.top;
                    else if (depth <= s.fillerDepth)               b = s.filler;
                    else if (depth <= s.fillerDepth + s.deepDepth) b = s.deep;
                    else                                           b = stoneOrOre(wx, y, wz);

                    if (col.biome == BIOME_BADLANDS && depth > 0 && depth <= s.fillerDepth)
                        b = badlandsBand(wx, y, wz);
                    if (y == 0) b = BLOCK_OBSIDIAN;
                } else if (y < SEA_LEVEL) {
                    b = (frozen && y == SEA_LEVEL - 1) ? BLOCK_ICE : BLOCK_WATER;
                }
                chunk->blocks[x][y][z] = b;
            }
        }
    }

    // 2) Plantas sueltas
    for (int x = 0; x < CHUNK_SIZE; x++) {
        for (int z = 0; z < CHUNK_SIZE; z++) {
            int h = cols[x][z].height;
            bool nearWater = h <= SEA_LEVEL + 1 &&
                (heights[x][z + 1] < SEA_LEVEL || heights[x + 2][z + 1] < SEA_LEVEL ||
                 heights[x + 1][z] < SEA_LEVEL || heights[x + 1][z + 2] < SEA_LEVEL);
            decorateColumn(&g, g.x0 + x, g.z0 + z, &cols[x][z], tops[x][z], nearWater);
        }
    }

    // 3) Estructuras (incluye las de chunks vecinos que se solapan con este)
    Structure structs[16];
    int margin = 8 + STRUCT_MAX_RADIUS;
    int numStructs = findStructures(g.x0 - margin, g.z0 - margin,
                                    g.x0 + CHUNK_SIZE + margin, g.z0 + CHUNK_SIZE + margin,
                                    structs, 16);
    for (int i = 0; i < numStructs; i++) buildStructure(&g, &structs[i]);

    // 4) Árboles
    placeTrees(&g, structs, numStructs);

    // 5) Niveles de agua iniciales
    for (int x = 0; x < CHUNK_SIZE; x++)
        for (int y = 0; y < WORLD_HEIGHT; y++)
            for (int z = 0; z < CHUNK_SIZE; z++)
                chunk->water[x][y][z] = (chunk->blocks[x][y][z] == BLOCK_WATER) ? WATER_LEVEL_MAX : 0;

    chunk->generated = true;
    chunk->dirty     = true;
}

// ============ SPAWN ============

void findSpawn(int* outX, int* outY, int* outZ) {
    for (int r = 0; r < 4000; r += 8) {
        for (int i = 0; i < 16; i++) {
            float a = (float)i / 16.0f * 2.0f * (float)M_PI;
            int x = (int)(cosf(a) * (float)r), z = (int)(sinf(a) * (float)r);
            Column c = sampleColumn(x, z);
            if (c.height > SEA_LEVEL + 1 && c.height < SEA_LEVEL + 20 &&
                c.biome != BIOME_OCEAN && c.biome != BIOME_RIVER && c.biome != BIOME_SWAMP) {
                *outX = x; *outY = c.height; *outZ = z;
                return;
            }
            if (r == 0) break;
        }
    }
    *outX = 0; *outY = terrainHeight(0, 0); *outZ = 0;
}
