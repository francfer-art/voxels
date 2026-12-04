#pragma once
#include "types.h"

// Climate and height of a column (a pure function of the seed)
typedef struct {
    int       height;     // First air block above the ground
    BiomeType biome;
    float     temperature;
    float     humidity;
    float     river;      // 0..1, 1 = river bed
} Column;

int         terrainHeight(int wx, int wz);
Column      sampleColumn(int wx, int wz);
BiomeType   biomeAt(int wx, int wz);
const char* biomeName(BiomeType biome);
void        biomeGrassColor(BiomeType biome, float out[3]);
void        biomeFoliageColor(BiomeType biome, float out[3]);
void        biomeMapColor(BiomeType biome, float out[3]);

// Finds dry land near the origin to place the player
void findSpawn(int* x, int* y, int* z);

// Generates a chunk's terrain, decoration, structures and trees
void generateChunk(Chunk* chunk);

// Showcase world: flat, with every tree and block on display
extern bool showcaseWorld;
#define SHOWCASE_GROUND (SEA_LEVEL + 2)
