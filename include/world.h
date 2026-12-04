#pragma once
#include "types.h"

// ============ CHUNK STORAGE ============
// Ring buffer: chunk (cx, cz) lives in slot (cx mod N, cz mod N).
// When moving, only the new chunks at the edge are generated; the rest are reused.

Chunk* getChunk(int cx, int cz);
int    loadedRenderDistance(void);
int    pendingChunks(void);          // Visible chunks not yet generated or meshed
void   updateChunks(void);
void   clearWorld(void);             // Frees everything (e.g. when changing the seed)

// Access by world coordinates (returns AIR outside the loaded area)
int  getBlockAt(int wx, int wy, int wz);
void setBlockAt(int wx, int wy, int wz, int type);
BiomeType getBiomeAt(int wx, int wz);

// Water
void updateWaterSimulation(void);
