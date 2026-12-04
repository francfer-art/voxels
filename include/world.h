#pragma once
#include "types.h"

// ============ ALMACÉN DE CHUNKS ============
// Buffer circular: el chunk (cx, cz) vive en la ranura (cx mod N, cz mod N).
// Al moverse, solo se generan los chunks nuevos del borde; el resto se reutiliza.

Chunk* getChunk(int cx, int cz);
int    loadedRenderDistance(void);
int    pendingChunks(void);          // Chunks visibles aún sin generar o sin malla
void   updateChunks(void);
void   clearWorld(void);             // Libera todo (p. ej. al cambiar de semilla)

// Acceso por coordenadas de mundo (devuelve AIR fuera de lo cargado)
int  getBlockAt(int wx, int wy, int wz);
void setBlockAt(int wx, int wy, int wz, int type);
BiomeType getBiomeAt(int wx, int wz);

// Agua
void updateWaterSimulation(void);
