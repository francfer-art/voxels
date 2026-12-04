#pragma once
#include "gen.h"

// ============ ÁRBOLES ============
typedef enum {
    TREE_OAK = 0,
    TREE_BIG_OAK,
    TREE_BIRCH,
    TREE_TALL_BIRCH,
    TREE_SPRUCE,
    TREE_PINE,
    TREE_JUNGLE,
    TREE_JUNGLE_BUSH,
    TREE_ACACIA,
    TREE_CHERRY,
    TREE_PALM,
    TREE_SWAMP_OAK,
    TREE_AUTUMN,
    TREE_DEAD,
    TREE_BUSH,
    TREE_GIANT_MUSHROOM,
    TREE_CACTUS,
    TREE_KIND_COUNT
} TreeKind;

const char* treeName(TreeKind kind);
void growTree(GenCtx* g, TreeKind kind, int wx, int wy, int wz, Rng* rng);

// ============ ESTRUCTURAS ============
typedef enum {
    STRUCT_NONE = 0,
    STRUCT_VILLAGE,
    STRUCT_HOUSE,
    STRUCT_CABIN,
    STRUCT_WATCHTOWER,
    STRUCT_CASTLE,
    STRUCT_RUINS,
    STRUCT_PYRAMID,
    STRUCT_DESERT_WELL,
    STRUCT_IGLOO,
    STRUCT_WITCH_HUT,
    STRUCT_JUNGLE_TEMPLE,
    STRUCT_STONE_CIRCLE,
    STRUCT_LIGHTHOUSE,
    STRUCT_CAMP,
    STRUCT_PAGODA,
    STRUCT_TYPE_COUNT
} StructureType;

#define STRUCT_CELL_SIZE 112   // Una estructura como máximo por celda de 112x112 bloques
#define STRUCT_MAX_RADIUS 26   // Radio máximo de cualquier estructura

typedef struct {
    StructureType type;
    int x, y, z;           // Centro (y = altura del suelo)
    int rot;               // Rotación 0..3
    uint32_t rnd;
} Structure;

const char* structureName(StructureType type);

// Devuelve las estructuras cuyo radio toca el rectángulo [minX,maxX]x[minZ,maxZ]
int  findStructures(int minX, int minZ, int maxX, int maxZ, Structure* out, int maxOut);
void buildStructure(GenCtx* g, const Structure* s);
bool structureCovers(const Structure* s, int wx, int wz, int margin);

// Árboles del chunk (evita las zonas ocupadas por estructuras)
void placeTrees(GenCtx* g, const Structure* structs, int numStructs);
