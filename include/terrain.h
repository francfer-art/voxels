#pragma once
#include "types.h"

// Información climática y de altura de una columna (función pura de la semilla)
typedef struct {
    int       height;     // Primer bloque de aire sobre el suelo
    BiomeType biome;
    float     temperature;
    float     humidity;
    float     river;      // 0..1, 1 = cauce del río
} Column;

int         terrainHeight(int wx, int wz);
Column      sampleColumn(int wx, int wz);
BiomeType   biomeAt(int wx, int wz);
const char* biomeName(BiomeType biome);
void        biomeGrassColor(BiomeType biome, float out[3]);
void        biomeFoliageColor(BiomeType biome, float out[3]);
void        biomeMapColor(BiomeType biome, float out[3]);

// Busca un punto de tierra firme cerca de (x, z) para colocar al jugador
void findSpawn(int* x, int* y, int* z);

// Genera terreno, decoración, estructuras y árboles de un chunk
void generateChunk(Chunk* chunk);

// Mundo de exposición: llano, con todos los árboles y bloques en fila
extern bool showcaseWorld;
#define SHOWCASE_GROUND (SEA_LEVEL + 2)
