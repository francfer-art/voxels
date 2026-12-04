#pragma once
#include <stdint.h>
#include <stdbool.h>

// ============ MATERIALES ============
// Cada material corresponde a una "textura" procedural en el fragment shader.
// La lista se exporta al shader como #defines (ver renderer.c), así que C y GLSL
// comparten siempre los mismos identificadores.
#define MATERIAL_LIST(X) \
    X(DEFAULT)      X(GRASS)        X(DIRT)         X(STONE)        \
    X(SAND)         X(SANDSTONE)    X(GRAVEL)       X(SNOW)         \
    X(ICE)          X(LOG)          X(BIRCH_LOG)    X(LEAVES)       \
    X(PLANKS)       X(BRICK)        X(STONE_BRICK)  X(COBBLE)       \
    X(MOSSY_COBBLE) X(ORE)          X(ROOF)         X(TERRACOTTA)   \
    X(GLASS)        X(LANTERN)      X(WOOL)         X(HAY)          \
    X(PUMPKIN)      X(CACTUS)       X(MUSHROOM_CAP) X(BOOKSHELF)    \
    X(FARMLAND)     X(PLANT_GRASS)  X(PLANT_FERN)   X(PLANT_FLOWER) \
    X(PLANT_MUSHROOM) X(PLANT_BUSH) X(PLANT_CROP)   X(PLANT_CANE)   \
    X(WATER)

typedef enum {
#define X(name) MAT_##name,
    MATERIAL_LIST(X)
#undef X
    MAT_COUNT
} Material;

// ============ FORMAS ============
typedef enum {
    SHAPE_NONE = 0,  // Aire: no se dibuja
    SHAPE_CUBE,      // Cubo normal
    SHAPE_CROSS,     // Planta: dos planos cruzados en X
    SHAPE_LIQUID     // Agua: malla transparente aparte
} BlockShape;

// ============ FLAGS ============
enum {
    BF_SOLID        = 1 << 0,  // Colisiona con el jugador
    BF_OPAQUE       = 1 << 1,  // Oculta las caras de sus vecinos
    BF_TINT_GRASS   = 1 << 2,  // Color según el bioma (hierba)
    BF_TINT_FOLIAGE = 1 << 3,  // Color según el bioma (hojas)
    BF_REPLACEABLE  = 1 << 4,  // Árboles y estructuras pueden sobrescribirlo
    BF_LEAVES       = 1 << 5,
    BF_LOG          = 1 << 6,
};

#define F_CUBE   (BF_SOLID | BF_OPAQUE)
#define F_LEAF   (BF_SOLID | BF_OPAQUE | BF_LEAVES)
#define F_PLANT  (BF_REPLACEABLE)

// ============ LISTA DE BLOQUES ============
// X(nombre, r, g, b, forma, material, flags)
#define BLOCK_LIST(X) \
    X(AIR,                 0.00f, 0.00f, 0.00f, NONE,   DEFAULT,      BF_REPLACEABLE) \
    /* --- Terreno --- */ \
    X(GRASS,               0.49f, 0.75f, 0.26f, CUBE,   GRASS,        F_CUBE | BF_TINT_GRASS) \
    X(DIRT,                0.53f, 0.38f, 0.26f, CUBE,   DIRT,         F_CUBE) \
    X(STONE,               0.55f, 0.55f, 0.56f, CUBE,   STONE,        F_CUBE) \
    X(SAND,                0.89f, 0.82f, 0.62f, CUBE,   SAND,         F_CUBE) \
    X(RED_SAND,            0.78f, 0.44f, 0.20f, CUBE,   SAND,         F_CUBE) \
    X(GRAVEL,              0.55f, 0.52f, 0.50f, CUBE,   GRAVEL,       F_CUBE) \
    X(CLAY,                0.62f, 0.65f, 0.72f, CUBE,   TERRACOTTA,   F_CUBE) \
    X(SNOW,                0.95f, 0.97f, 0.99f, CUBE,   SNOW,         F_CUBE) \
    X(ICE,                 0.62f, 0.78f, 0.98f, CUBE,   ICE,          F_CUBE) \
    X(PACKED_ICE,          0.52f, 0.66f, 0.92f, CUBE,   ICE,          F_CUBE) \
    X(SANDSTONE,           0.86f, 0.78f, 0.56f, CUBE,   SANDSTONE,    F_CUBE) \
    X(PODZOL,              0.42f, 0.29f, 0.15f, CUBE,   DIRT,         F_CUBE) \
    X(MUD,                 0.32f, 0.27f, 0.25f, CUBE,   DIRT,         F_CUBE) \
    X(MOSS,                0.36f, 0.52f, 0.18f, CUBE,   LEAVES,       F_CUBE) \
    X(TERRACOTTA,          0.60f, 0.37f, 0.27f, CUBE,   TERRACOTTA,   F_CUBE) \
    X(TERRACOTTA_ORANGE,   0.74f, 0.42f, 0.18f, CUBE,   TERRACOTTA,   F_CUBE) \
    X(TERRACOTTA_YELLOW,   0.80f, 0.60f, 0.26f, CUBE,   TERRACOTTA,   F_CUBE) \
    X(TERRACOTTA_RED,      0.58f, 0.25f, 0.19f, CUBE,   TERRACOTTA,   F_CUBE) \
    X(TERRACOTTA_WHITE,    0.84f, 0.72f, 0.64f, CUBE,   TERRACOTTA,   F_CUBE) \
    X(TERRACOTTA_BROWN,    0.40f, 0.27f, 0.19f, CUBE,   TERRACOTTA,   F_CUBE) \
    X(OBSIDIAN,            0.10f, 0.07f, 0.16f, CUBE,   STONE,        F_CUBE) \
    /* --- Minerales (color = color de las vetas) --- */ \
    X(COAL_ORE,            0.12f, 0.12f, 0.12f, CUBE,   ORE,          F_CUBE) \
    X(IRON_ORE,            0.85f, 0.66f, 0.52f, CUBE,   ORE,          F_CUBE) \
    X(GOLD_ORE,            0.98f, 0.85f, 0.25f, CUBE,   ORE,          F_CUBE) \
    X(DIAMOND_ORE,         0.35f, 0.92f, 0.88f, CUBE,   ORE,          F_CUBE) \
    /* --- Árboles --- */ \
    X(OAK_LOG,             0.42f, 0.32f, 0.20f, CUBE,   LOG,          F_CUBE | BF_LOG) \
    X(OAK_LEAVES,          0.30f, 0.58f, 0.20f, CUBE,   LEAVES,       F_LEAF | BF_TINT_FOLIAGE) \
    X(BIRCH_LOG,           0.88f, 0.86f, 0.80f, CUBE,   BIRCH_LOG,    F_CUBE | BF_LOG) \
    X(BIRCH_LEAVES,        0.47f, 0.65f, 0.30f, CUBE,   LEAVES,       F_LEAF) \
    X(SPRUCE_LOG,          0.30f, 0.21f, 0.12f, CUBE,   LOG,          F_CUBE | BF_LOG) \
    X(SPRUCE_LEAVES,       0.20f, 0.38f, 0.24f, CUBE,   LEAVES,       F_LEAF) \
    X(JUNGLE_LOG,          0.40f, 0.31f, 0.15f, CUBE,   LOG,          F_CUBE | BF_LOG) \
    X(JUNGLE_LEAVES,       0.22f, 0.60f, 0.12f, CUBE,   LEAVES,       F_LEAF | BF_TINT_FOLIAGE) \
    X(ACACIA_LOG,          0.42f, 0.40f, 0.36f, CUBE,   LOG,          F_CUBE | BF_LOG) \
    X(ACACIA_LEAVES,       0.40f, 0.58f, 0.12f, CUBE,   LEAVES,       F_LEAF | BF_TINT_FOLIAGE) \
    X(CHERRY_LOG,          0.26f, 0.15f, 0.17f, CUBE,   LOG,          F_CUBE | BF_LOG) \
    X(CHERRY_LEAVES,       0.96f, 0.66f, 0.80f, CUBE,   LEAVES,       F_LEAF) \
    X(PALM_LOG,            0.62f, 0.50f, 0.32f, CUBE,   LOG,          F_CUBE | BF_LOG) \
    X(PALM_LEAVES,         0.30f, 0.64f, 0.18f, CUBE,   LEAVES,       F_LEAF) \
    X(WILLOW_LEAVES,       0.33f, 0.48f, 0.22f, CUBE,   LEAVES,       F_LEAF | BF_TINT_FOLIAGE) \
    X(AUTUMN_LEAVES_ORANGE,0.90f, 0.50f, 0.12f, CUBE,   LEAVES,       F_LEAF) \
    X(AUTUMN_LEAVES_RED,   0.78f, 0.18f, 0.12f, CUBE,   LEAVES,       F_LEAF) \
    X(AUTUMN_LEAVES_YELLOW,0.95f, 0.78f, 0.20f, CUBE,   LEAVES,       F_LEAF) \
    X(MUSHROOM_STEM,       0.88f, 0.85f, 0.78f, CUBE,   WOOL,         F_CUBE) \
    X(MUSHROOM_CAP_RED,    0.80f, 0.15f, 0.13f, CUBE,   MUSHROOM_CAP, F_CUBE) \
    X(MUSHROOM_CAP_BROWN,  0.58f, 0.43f, 0.31f, CUBE,   TERRACOTTA,   F_CUBE) \
    X(CACTUS,              0.33f, 0.58f, 0.20f, CUBE,   CACTUS,       F_CUBE) \
    /* --- Construcción --- */ \
    X(COBBLESTONE,         0.48f, 0.48f, 0.48f, CUBE,   COBBLE,       F_CUBE) \
    X(MOSSY_COBBLESTONE,   0.46f, 0.50f, 0.42f, CUBE,   MOSSY_COBBLE, F_CUBE) \
    X(STONE_BRICKS,        0.52f, 0.52f, 0.53f, CUBE,   STONE_BRICK,  F_CUBE) \
    X(MOSSY_STONE_BRICKS,  0.46f, 0.52f, 0.42f, CUBE,   STONE_BRICK,  F_CUBE) \
    X(BRICK,               0.60f, 0.30f, 0.24f, CUBE,   BRICK,        F_CUBE) \
    X(PLANKS,              0.72f, 0.57f, 0.35f, CUBE,   PLANKS,       F_CUBE) \
    X(SPRUCE_PLANKS,       0.45f, 0.33f, 0.20f, CUBE,   PLANKS,       F_CUBE) \
    X(ROOF_RED,            0.62f, 0.24f, 0.18f, CUBE,   ROOF,         F_CUBE) \
    X(ROOF_BLUE,           0.25f, 0.35f, 0.55f, CUBE,   ROOF,         F_CUBE) \
    X(ROOF_DARK,           0.30f, 0.25f, 0.22f, CUBE,   ROOF,         F_CUBE) \
    X(GLASS,               0.80f, 0.92f, 0.98f, CUBE,   GLASS,        BF_SOLID) \
    X(WOOL_WHITE,          0.93f, 0.93f, 0.92f, CUBE,   WOOL,         F_CUBE) \
    X(WOOL_RED,            0.72f, 0.18f, 0.16f, CUBE,   WOOL,         F_CUBE) \
    X(WOOL_BLUE,           0.22f, 0.32f, 0.68f, CUBE,   WOOL,         F_CUBE) \
    X(WOOL_YELLOW,         0.95f, 0.80f, 0.25f, CUBE,   WOOL,         F_CUBE) \
    X(HAY,                 0.82f, 0.70f, 0.22f, CUBE,   HAY,          F_CUBE) \
    X(PUMPKIN,             0.86f, 0.50f, 0.12f, CUBE,   PUMPKIN,      F_CUBE) \
    X(MELON,               0.45f, 0.62f, 0.18f, CUBE,   PUMPKIN,      F_CUBE) \
    X(BOOKSHELF,           0.72f, 0.57f, 0.35f, CUBE,   BOOKSHELF,    F_CUBE) \
    X(LANTERN,             1.00f, 0.80f, 0.42f, CUBE,   LANTERN,      F_CUBE) \
    X(PATH,                0.60f, 0.49f, 0.31f, CUBE,   DIRT,         F_CUBE) \
    X(FARMLAND,            0.36f, 0.24f, 0.14f, CUBE,   FARMLAND,     F_CUBE) \
    /* --- Líquidos --- */ \
    X(WATER,               0.10f, 0.46f, 0.82f, LIQUID, WATER,        0) \
    /* --- Plantas (forma de X) --- */ \
    X(TALL_GRASS,          0.45f, 0.70f, 0.25f, CROSS,  PLANT_GRASS,  F_PLANT | BF_TINT_GRASS) \
    X(FERN,                0.35f, 0.60f, 0.25f, CROSS,  PLANT_FERN,   F_PLANT | BF_TINT_GRASS) \
    X(FLOWER_RED,          0.90f, 0.15f, 0.15f, CROSS,  PLANT_FLOWER, F_PLANT) \
    X(FLOWER_YELLOW,       0.98f, 0.85f, 0.20f, CROSS,  PLANT_FLOWER, F_PLANT) \
    X(FLOWER_BLUE,         0.30f, 0.45f, 0.95f, CROSS,  PLANT_FLOWER, F_PLANT) \
    X(FLOWER_WHITE,        0.96f, 0.96f, 0.96f, CROSS,  PLANT_FLOWER, F_PLANT) \
    X(FLOWER_PINK,         0.98f, 0.55f, 0.75f, CROSS,  PLANT_FLOWER, F_PLANT) \
    X(FLOWER_PURPLE,       0.62f, 0.35f, 0.85f, CROSS,  PLANT_FLOWER, F_PLANT) \
    X(MUSHROOM_RED,        0.85f, 0.15f, 0.15f, CROSS,  PLANT_MUSHROOM, F_PLANT) \
    X(MUSHROOM_BROWN,      0.62f, 0.47f, 0.33f, CROSS,  PLANT_MUSHROOM, F_PLANT) \
    X(DEAD_BUSH,           0.55f, 0.40f, 0.22f, CROSS,  PLANT_BUSH,   F_PLANT) \
    X(WHEAT,               0.85f, 0.75f, 0.30f, CROSS,  PLANT_CROP,   F_PLANT) \
    X(SUGAR_CANE,          0.55f, 0.80f, 0.38f, CROSS,  PLANT_CANE,   F_PLANT)

typedef enum {
#define X(name, r, g, b, shape, mat, flags) BLOCK_##name,
    BLOCK_LIST(X)
#undef X
    BLOCK_COUNT
} BlockType;

typedef struct {
    const char* name;
    float       color[3];
    BlockShape  shape;
    Material    material;
    unsigned    flags;
} BlockInfo;

extern const BlockInfo BLOCKS[BLOCK_COUNT];

static inline bool blockHas(int type, unsigned flag) {
    return (BLOCKS[type].flags & flag) != 0;
}
static inline bool isSolidBlock(int type)  { return blockHas(type, BF_SOLID); }
static inline bool isOpaqueBlock(int type) { return blockHas(type, BF_OPAQUE); }
static inline bool isReplaceable(int type) { return blockHas(type, BF_REPLACEABLE); }

// Genera "#define MAT_X n\n..." para inyectar en los shaders
const char* materialShaderDefines(void);
