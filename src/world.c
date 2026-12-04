#include "../include/types.h"
#include "../include/blocks.h"
#include "../include/world.h"
#include "../include/terrain.h"
#include "../include/mesh.h"

static Chunk* slots[CHUNK_SLOTS][CHUNK_SLOTS];
static int    pendingCount = 0;

// ============ ALMACÉN ============

Chunk* getChunk(int cx, int cz) {
    Chunk* c = slots[floorMod(cx, CHUNK_SLOTS)][floorMod(cz, CHUNK_SLOTS)];
    return (c && c->cx == cx && c->cz == cz) ? c : NULL;
}

static Chunk* createChunk(int cx, int cz) {
    Chunk* c = calloc(1, sizeof(Chunk));
    if (!c) { fprintf(stderr, "Sin memoria para el chunk (%d, %d)\n", cx, cz); exit(1); }
    c->cx = cx;
    c->cz = cz;
    return c;
}

static void freeChunk(Chunk* c) {
    freeChunkMesh(c);
    free(c);
}

void clearWorld(void) {
    for (int x = 0; x < CHUNK_SLOTS; x++)
        for (int z = 0; z < CHUNK_SLOTS; z++)
            if (slots[x][z]) { freeChunk(slots[x][z]); slots[x][z] = NULL; }
}

int loadedRenderDistance(void) {
    return currentRenderDistance < RENDER_DISTANCE ? currentRenderDistance : RENDER_DISTANCE;
}

int pendingChunks(void) { return pendingCount; }

// ============ ACCESO A BLOQUES ============

static Chunk* chunkForBlock(int wx, int wz, int* lx, int* lz) {
    int cx = floorDiv(wx, CHUNK_SIZE), cz = floorDiv(wz, CHUNK_SIZE);
    Chunk* c = getChunk(cx, cz);
    if (!c || !c->generated) return NULL;
    *lx = wx - cx * CHUNK_SIZE;
    *lz = wz - cz * CHUNK_SIZE;
    return c;
}

int getBlockAt(int wx, int wy, int wz) {
    if (wy < 0 || wy >= WORLD_HEIGHT) return BLOCK_AIR;
    int lx, lz;
    Chunk* c = chunkForBlock(wx, wz, &lx, &lz);
    return c ? c->blocks[lx][wy][lz] : BLOCK_AIR;
}

static void markDirty(int cx, int cz) {
    Chunk* c = getChunk(cx, cz);
    if (c) c->dirty = true;
}

void setBlockAt(int wx, int wy, int wz, int type) {
    if (wy < 0 || wy >= WORLD_HEIGHT) return;
    int lx, lz;
    Chunk* c = chunkForBlock(wx, wz, &lx, &lz);
    if (!c) return;
    c->blocks[lx][wy][lz] = (uint8_t)type;
    c->dirty = true;
    // Los vecinos también cambian si el bloque está en el borde
    if (lx == 0)              markDirty(c->cx - 1, c->cz);
    if (lx == CHUNK_SIZE - 1) markDirty(c->cx + 1, c->cz);
    if (lz == 0)              markDirty(c->cx, c->cz - 1);
    if (lz == CHUNK_SIZE - 1) markDirty(c->cx, c->cz + 1);
}

BiomeType getBiomeAt(int wx, int wz) {
    int lx, lz;
    Chunk* c = chunkForBlock(wx, wz, &lx, &lz);
    return c ? (BiomeType)c->biomes[lx][lz] : biomeAt(wx, wz);
}

// ============ AGUA ============

static int getWaterLevel(int wx, int wy, int wz) {
    if (wy < 0 || wy >= WORLD_HEIGHT) return 0;
    int lx, lz;
    Chunk* c = chunkForBlock(wx, wz, &lx, &lz);
    return c ? c->water[lx][wy][lz] : 0;
}

static void setWater(int wx, int wy, int wz, int level) {
    if (wy < 0 || wy >= WORLD_HEIGHT) return;
    int lx, lz;
    Chunk* c = chunkForBlock(wx, wz, &lx, &lz);
    if (!c) return;
    if (c->blocks[lx][wy][lz] != BLOCK_WATER) setBlockAt(wx, wy, wz, BLOCK_WATER);
    c->water[lx][wy][lz] = (uint8_t)level;
}

static const int DIRS4[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };

// Simulación sencilla: las fuentes (nivel máximo) caen y se extienden;
// el agua que fluye pierde un nivel por cada bloque horizontal.
void updateWaterSimulation(void) {
    const int radius = 2;
    int pcx = floorDiv((int)floorf(camera.position.x), CHUNK_SIZE);
    int pcz = floorDiv((int)floorf(camera.position.z), CHUNK_SIZE);

    for (int dcx = -radius; dcx <= radius; dcx++) {
        for (int dcz = -radius; dcz <= radius; dcz++) {
            Chunk* c = getChunk(pcx + dcx, pcz + dcz);
            if (!c || !c->generated) continue;
            int x0 = c->cx * CHUNK_SIZE, z0 = c->cz * CHUNK_SIZE;

            for (int y = WORLD_HEIGHT - 1; y >= 0; y--)
                for (int x = 0; x < CHUNK_SIZE; x++)
                    for (int z = 0; z < CHUNK_SIZE; z++) {
                        if (c->blocks[x][y][z] != BLOCK_WATER) continue;
                        int level = c->water[x][y][z];
                        if (level <= 1) continue;
                        int wx = x0 + x, wz = z0 + z;

                        // Caer
                        if (y > 0 && getBlockAt(wx, y - 1, wz) == BLOCK_AIR) {
                            setWater(wx, y - 1, wz, level);
                            if (level < WATER_LEVEL_MAX) continue;
                        }
                        // Extenderse
                        int next = (level == WATER_LEVEL_MAX) ? WATER_LEVEL_MAX - 1 : level - 1;
                        for (int d = 0; d < 4; d++) {
                            int nx = wx + DIRS4[d][0], nz = wz + DIRS4[d][1];
                            int nb = getBlockAt(nx, y, nz);
                            if (nb == BLOCK_AIR || (nb == BLOCK_WATER && getWaterLevel(nx, y, nz) < next))
                                setWater(nx, y, nz, next);
                        }
                    }
        }
    }
}

// ============ CARGA DE CHUNKS ============

static bool inRange(int cx, int cz, int pcx, int pcz, int rd) {
    return abs(cx - pcx) <= rd && abs(cz - pcz) <= rd;
}

// Una malla se construye cuando sus vecinos (dentro del rango) ya existen,
// para ocultar bien las caras del borde y calcular la oclusión ambiental.
static bool neighborsReady(int cx, int cz, int pcx, int pcz, int rd) {
    for (int d = 0; d < 4; d++) {
        int nx = cx + DIRS4[d][0], nz = cz + DIRS4[d][1];
        if (inRange(nx, nz, pcx, pcz, rd) && !getChunk(nx, nz)) return false;
    }
    return true;
}

void updateChunks(void) {
    int pcx = floorDiv((int)floorf(camera.position.x), CHUNK_SIZE);
    int pcz = floorDiv((int)floorf(camera.position.z), CHUNK_SIZE);
    int rd  = loadedRenderDistance();
    int genBudget = CHUNK_GEN_BUDGET, meshBudget = CHUNK_MESH_BUDGET;
    double deadline = glfwGetTime() + CHUNK_TIME_BUDGET;
    pendingCount = 0;

    // Anillos concéntricos: lo más cercano primero. Se generan datos hasta
    // rd + 1 para que las mallas del borde no tengan que rehacerse después.
    for (int ring = 0; ring <= rd + 1; ring++) {
        for (int dx = -ring; dx <= ring; dx++) {
            for (int dz = -ring; dz <= ring; dz++) {
                if (abs(dx) != ring && abs(dz) != ring) continue;
                int cx = pcx + dx, cz = pcz + dz;
                Chunk** slot = &slots[floorMod(cx, CHUNK_SLOTS)][floorMod(cz, CHUNK_SLOTS)];
                Chunk*  c    = *slot;

                if (!c || c->cx != cx || c->cz != cz) {
                    if (genBudget <= 0 || glfwGetTime() > deadline) { pendingCount++; genBudget = 0; continue; }
                    if (c) freeChunk(c);
                    c = *slot = createChunk(cx, cz);
                    generateChunk(c);
                    genBudget--;
                    // Los vecinos ya mallados se rehacen para cerrar su borde
                    for (int d = 0; d < 4; d++) {
                        Chunk* n = getChunk(cx + DIRS4[d][0], cz + DIRS4[d][1]);
                        if (n && n->vao) n->dirty = true;
                    }
                }

                if (c->dirty && ring <= rd) {
                    if (meshBudget > 0 && glfwGetTime() <= deadline && neighborsReady(cx, cz, pcx, pcz, rd + 1)) {
                        buildChunkMesh(c);
                        meshBudget--;
                    } else {
                        pendingCount++;
                    }
                }
            }
        }
    }
}
