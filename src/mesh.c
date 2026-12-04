#include "../include/types.h"
#include "../include/blocks.h"
#include "../include/mesh.h"
#include "../include/world.h"
#include "../include/terrain.h"
#include "../include/noise.h"

// ============ BUFFER DE VÉRTICES ============

typedef struct {
    Vertex* data;
    int     count, capacity;
} VertexBuffer;

static void vbPush(VertexBuffer* b, const Vertex* v) {
    if (b->count == b->capacity) {
        b->capacity = b->capacity ? b->capacity * 2 : 4096;
        b->data = realloc(b->data, (size_t)b->capacity * sizeof(Vertex));
        if (!b->data) { fprintf(stderr, "Sin memoria al mallar\n"); exit(1); }
    }
    b->data[b->count++] = *v;
}

// Reutilizados entre llamadas para no reservar memoria en cada chunk
static VertexBuffer solidBuf, waterBuf, plantBuf, glassBuf, faceBuf[6];

// ============ GL ============

// Índices 0,1,2, 0,2,3 de cada quad, compartidos por todas las mallas
#define MAX_QUADS (1 << 19)
static GLuint quadEbo = 0;

static void ensureQuadIndices(void) {
    if (quadEbo) return;
    uint32_t* idx = malloc(sizeof(uint32_t) * 6 * MAX_QUADS);
    if (!idx) { fprintf(stderr, "Sin memoria para los índices\n"); exit(1); }
    for (uint32_t q = 0; q < MAX_QUADS; q++) {
        uint32_t b = q * 4, *o = &idx[q * 6];
        o[0] = b; o[1] = b + 1; o[2] = b + 2; o[3] = b; o[4] = b + 2; o[5] = b + 3;
    }
    glGenBuffers(1, &quadEbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, quadEbo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(sizeof(uint32_t) * 6 * MAX_QUADS), idx, GL_STATIC_DRAW);
    free(idx);
}

void freeQuadIndices(void) {
    if (quadEbo) glDeleteBuffers(1, &quadEbo);
    quadEbo = 0;
}

void setupVertexAttribs(void) {
    GLsizei stride = sizeof(Vertex);
    glVertexAttribPointer(0, 3, GL_FLOAT,         GL_FALSE, stride, (void*)offsetof(Vertex, x));
    glVertexAttribPointer(1, 3, GL_BYTE,          GL_TRUE,  stride, (void*)offsetof(Vertex, nx));
    glVertexAttribPointer(2, 3, GL_UNSIGNED_BYTE, GL_TRUE,  stride, (void*)offsetof(Vertex, r));
    glVertexAttribPointer(3, 2, GL_UNSIGNED_BYTE, GL_FALSE, stride, (void*)offsetof(Vertex, u));
    glVertexAttribPointer(4, 2, GL_UNSIGNED_BYTE, GL_FALSE, stride, (void*)offsetof(Vertex, material));
    for (int i = 0; i <= 4; i++) glEnableVertexAttribArray((GLuint)i);
}

void drawQuads(GLuint vao, int vertexCount) {
    int quads = vertexCount / 4;
    if (!vao || quads <= 0) return;
    if (quads > MAX_QUADS) quads = MAX_QUADS;
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, quads * 6, GL_UNSIGNED_INT, (void*)0);
}

void drawChunkSolid(const Chunk* c, Vec3 eye) {
    if (!c->vao || c->vertexCount == 0) return;
    float x0 = (float)(c->cx * CHUNK_SIZE), z0 = (float)(c->cz * CHUNK_SIZE);
    // Orden de FACE_N: +Z, -Z, +X, -X, +Y, -Y
    bool visible[6] = {
        eye.z > z0, eye.z < z0 + CHUNK_SIZE,
        eye.x > x0, eye.x < x0 + CHUNK_SIZE,
        eye.y > (float)c->minY, eye.y < (float)c->maxY,
    };
    GLsizei counts[6];
    const void* offsets[6];
    int n = 0;
    for (int f = 0; f < 6; f++) {
        int first = c->faceStart[f], count = c->faceStart[f + 1] - first;
        if (!visible[f] || count == 0) continue;
        // Une rangos contiguos en una sola llamada
        if (n > 0 && (intptr_t)offsets[n - 1] / (int)sizeof(uint32_t) / 6 * 4 + counts[n - 1] / 6 * 4 == first) {
            counts[n - 1] += count / 4 * 6;
            continue;
        }
        counts[n]  = count / 4 * 6;
        offsets[n] = (const void*)((intptr_t)(first / 4) * 6 * (intptr_t)sizeof(uint32_t));
        n++;
    }
    if (n == 0) return;
    glBindVertexArray(c->vao);
#ifdef __EMSCRIPTEN__
    for (int i = 0; i < n; i++) glDrawElements(GL_TRIANGLES, counts[i], GL_UNSIGNED_INT, offsets[i]);
#else
    glMultiDrawElements(GL_TRIANGLES, counts, GL_UNSIGNED_INT, offsets, n);
#endif
}

void uploadVertices(GLuint* vao, GLuint* vbo, const Vertex* verts, int count) {
    if (*vao == 0) {
        ensureQuadIndices();
        glGenVertexArrays(1, vao);
        glGenBuffers(1, vbo);
        glBindVertexArray(*vao);
        glBindBuffer(GL_ARRAY_BUFFER, *vbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, quadEbo);   // Forma parte del estado del VAO
        setupVertexAttribs();
    }
    glBindVertexArray(*vao);
    glBindBuffer(GL_ARRAY_BUFFER, *vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)count * (GLsizeiptr)sizeof(Vertex), verts, GL_STATIC_DRAW);
    glBindVertexArray(0);
}

void freeChunkMesh(Chunk* c) {
    if (c->vao)      { glDeleteVertexArrays(1, &c->vao);      glDeleteBuffers(1, &c->vbo); }
    if (c->waterVao) { glDeleteVertexArrays(1, &c->waterVao); glDeleteBuffers(1, &c->waterVbo); }
    if (c->plantVao) { glDeleteVertexArrays(1, &c->plantVao); glDeleteBuffers(1, &c->plantVbo); }
    if (c->glassVao) { glDeleteVertexArrays(1, &c->glassVao); glDeleteBuffers(1, &c->glassVbo); }
    c->vao = c->vbo = c->waterVao = c->waterVbo = c->plantVao = c->plantVbo = c->glassVao = c->glassVbo = 0;
    c->vertexCount = c->waterVertexCount = c->plantVertexCount = c->glassVertexCount = 0;
}

// ============ GEOMETRÍA DE CARAS ============
// Para cada cara: normal N, ejes tangentes U y V (U x V = N, orden CCW visto
// desde fuera) y la esquina de origen O dentro del cubo unidad.
static const int FACE_N[6][3] = { {0,0,1}, {0,0,-1}, {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0} };
static const int FACE_U[6][3] = { {1,0,0}, {-1,0,0}, {0,0,-1}, {0,0,1}, {1,0,0}, {1,0,0} };
static const int FACE_V[6][3] = { {0,1,0}, {0,1,0},  {0,1,0},  {0,1,0}, {0,0,-1}, {0,0,1} };
static const int FACE_O[6][3] = { {0,0,1}, {1,0,0},  {1,0,1},  {0,0,0}, {0,1,1}, {0,0,0} };
static const int CORNER_UV[4][2] = { {0,0}, {1,0}, {1,1}, {0,1} };
static const float AO_CURVE[4] = { 0.40f, 0.60f, 0.80f, 1.0f };

// Bloque vecino (puede estar en otro chunk)
static inline int neighborBlock(const Chunk* c, int x, int y, int z) {
    if (y < 0) return BLOCK_STONE;
    if (y >= WORLD_HEIGHT) return BLOCK_AIR;
    if (x >= 0 && x < CHUNK_SIZE && z >= 0 && z < CHUNK_SIZE) return c->blocks[x][y][z];
    return getBlockAt(c->cx * CHUNK_SIZE + x, y, c->cz * CHUNK_SIZE + z);
}

static inline bool occludes(const Chunk* c, int x, int y, int z) {
    return isOpaqueBlock(neighborBlock(c, x, y, z));
}

static void emitQuad(VertexBuffer* buf, Vertex v[4], const float ao[4]) {
    // Los índices parten el quad por la diagonal 0-2. Empezar en el vértice 1
    // gira la diagonal (1-3) para que la oclusión se interpole sin artefactos.
    int start = (ao[0] + ao[2] < ao[1] + ao[3]) ? 1 : 0;
    for (int i = 0; i < 4; i++) vbPush(buf, &v[(start + i) & 3]);
}

static void emitCubeFace(const Chunk* c, int x, int y, int z, int face,
                         const float col[3], int material, VertexBuffer* out) {
    const int* N = FACE_N[face];
    const int* U = FACE_U[face];
    const int* V = FACE_V[face];
    const int* O = FACE_O[face];
    float wx = (float)(c->cx * CHUNK_SIZE + x), wz = (float)(c->cz * CHUNK_SIZE + z);

    Vertex v[4];
    float  ao[4];
    for (int k = 0; k < 4; k++) {
        int su = CORNER_UV[k][0], sv = CORNER_UV[k][1];
        float px = (float)(O[0] + su * U[0] + sv * V[0]);
        float py = (float)(O[1] + su * U[1] + sv * V[1]);
        float pz = (float)(O[2] + su * U[2] + sv * V[2]);

        // Oclusión ambiental: dos laterales y la diagonal delante de la cara
        int du = su ? 1 : -1, dv = sv ? 1 : -1;
        int bx = x + N[0], by = y + N[1], bz = z + N[2];
        bool s1 = occludes(c, bx + du * U[0], by + du * U[1], bz + du * U[2]);
        bool s2 = occludes(c, bx + dv * V[0], by + dv * V[1], bz + dv * V[2]);
        bool cr = occludes(c, bx + du * U[0] + dv * V[0], by + du * U[1] + dv * V[1], bz + du * U[2] + dv * V[2]);
        int  level = (s1 && s2) ? 0 : 3 - ((int)s1 + (int)s2 + (int)cr);
        ao[k] = AO_CURVE[level];

        v[k] = makeVertex(wx + px, (float)y + py, wz + pz, N[0], N[1], N[2], col, su, sv, material, ao[k]);
    }
    emitQuad(out ? out : &faceBuf[face], v, ao);
}

static void emitCross(const Chunk* c, int x, int y, int z, const float col[3], int material) {
    float wx = (float)(c->cx * CHUNK_SIZE + x), wz = (float)(c->cz * CHUNK_SIZE + z);
    uint32_t h = hash3i((int)wx, y, (int)wz, 99);
    float jx = (hashToUnit(h) - 0.5f) * 0.3f, jz = (hashToUnit(hashMix(h)) - 0.5f) * 0.3f;
    float s  = 0.12f;   // Margen para que la X quede dentro del bloque
    float ax[2][2] = { {s, s}, {1.0f - s, 1.0f - s} };
    float bx[2][2] = { {1.0f - s, s}, {s, 1.0f - s} };

    // Dos planos en X; se dibujan sin culling, así que basta una cara por plano
    for (int q = 0; q < 2; q++) {
        float (*p)[2] = q ? bx : ax;
        float x0 = p[0][0], z0 = p[0][1], x1 = p[1][0], z1 = p[1][1];
        Vertex v[4] = {
            makeVertex(wx + x0 + jx, (float)y,        wz + z0 + jz, 0, 1, 0, col, 0, 0, material, 0.75f),
            makeVertex(wx + x1 + jx, (float)y,        wz + z1 + jz, 0, 1, 0, col, 1, 0, material, 0.75f),
            makeVertex(wx + x1 + jx, (float)y + 1.0f, wz + z1 + jz, 0, 1, 0, col, 1, 1, material, 1.0f),
            makeVertex(wx + x0 + jx, (float)y + 1.0f, wz + z0 + jz, 0, 1, 0, col, 0, 1, material, 1.0f),
        };
        float ao[4] = { 0.75f, 0.75f, 1.0f, 1.0f };
        emitQuad(&plantBuf, v, ao);
    }
}

static void emitWater(const Chunk* c, int x, int y, int z) {
    int  above      = neighborBlock(c, x, y + 1, z);
    bool waterAbove = above == BLOCK_WATER;
    float topY      = waterAbove ? 1.0f : 0.875f;

    // Profundidad hasta el fondo (se pasa al shader en el canal rojo)
    int depth = 1;
    while (depth < 16 && y - depth >= 0 && c->blocks[x][y - depth][z] == BLOCK_WATER) depth++;
    float col[3] = { (float)depth / 16.0f, 0.0f, 0.0f };

    for (int face = 0; face < 5; face++) {
        const int* N = FACE_N[face];
        int nb = neighborBlock(c, x + N[0], y + N[1], z + N[2]);
        if (nb == BLOCK_WATER || isOpaqueBlock(nb)) continue;

        float wx = (float)(c->cx * CHUNK_SIZE + x), wz = (float)(c->cz * CHUNK_SIZE + z);
        Vertex v[4];
        for (int k = 0; k < 4; k++) {
            int su = CORNER_UV[k][0], sv = CORNER_UV[k][1];
            float py = (float)(FACE_O[face][1] + su * FACE_U[face][1] + sv * FACE_V[face][1]);
            v[k] = makeVertex(
                wx + (float)(FACE_O[face][0] + su * FACE_U[face][0] + sv * FACE_V[face][0]),
                (float)y + (py > 0.5f ? topY : py),
                wz + (float)(FACE_O[face][2] + su * FACE_U[face][2] + sv * FACE_V[face][2]),
                N[0], N[1], N[2], col, su, sv, MAT_WATER, 1.0f);
        }
        for (int i = 0; i < 4; i++) vbPush(&waterBuf, &v[i]);
    }
}

// ============ CONSTRUCCIÓN DE LA MALLA ============

void buildChunkMesh(Chunk* c) {
    if (!c->generated) return;
    solidBuf.count = 0;
    waterBuf.count = 0;
    plantBuf.count = 0;
    glassBuf.count = 0;
    for (int f = 0; f < 6; f++) faceBuf[f].count = 0;
    int minY = WORLD_HEIGHT, maxY = 0;
    c->lightCount  = 0;

    // Tintes del bioma por columna
    float grassTint[CHUNK_SIZE][CHUNK_SIZE][3], leafTint[CHUNK_SIZE][CHUNK_SIZE][3];
    for (int x = 0; x < CHUNK_SIZE; x++)
        for (int z = 0; z < CHUNK_SIZE; z++) {
            biomeGrassColor((BiomeType)c->biomes[x][z], grassTint[x][z]);
            biomeFoliageColor((BiomeType)c->biomes[x][z], leafTint[x][z]);
        }

    for (int x = 0; x < CHUNK_SIZE; x++) {
        for (int y = 0; y < WORLD_HEIGHT; y++) {
            for (int z = 0; z < CHUNK_SIZE; z++) {
                int type = c->blocks[x][y][z];
                const BlockInfo* info = &BLOCKS[type];
                if (info->shape == SHAPE_NONE) continue;
                if (info->shape == SHAPE_LIQUID) { emitWater(c, x, y, z); continue; }
                if (type == BLOCK_LANTERN && c->lightCount < MAX_CHUNK_LIGHTS) {
                    int16_t* l = c->lights[c->lightCount++];
                    l[0] = (int16_t)x; l[1] = (int16_t)y; l[2] = (int16_t)z;
                }

                float col[3] = { info->color[0], info->color[1], info->color[2] };
                if (info->flags & BF_TINT_GRASS)   memcpy(col, grassTint[x][z], sizeof(col));
                if (info->flags & BF_TINT_FOLIAGE) memcpy(col, leafTint[x][z],  sizeof(col));

                // Pequeña variación de tono por bloque
                int wx = c->cx * CHUNK_SIZE + x, wz = c->cz * CHUNK_SIZE + z;
                float var = (hashToUnit(hash3i(wx, y, wz, 7)) - 0.5f) * ((info->flags & BF_LEAVES) ? 0.12f : 0.06f);
                for (int i = 0; i < 3; i++) col[i] = clampf(col[i] * (1.0f + var), 0.0f, 1.0f);

                if (info->shape == SHAPE_CROSS) {
                    emitCross(c, x, y, z, col, info->material);
                    continue;
                }

                for (int face = 0; face < 6; face++) {
                    const int* N = FACE_N[face];
                    int nb = neighborBlock(c, x + N[0], y + N[1], z + N[2]);
                    if (isOpaqueBlock(nb)) continue;
                    if (nb == type && !(info->flags & BF_OPAQUE)) continue;   // Cristal junto a cristal
                    if (info->material == MAT_GLASS) {   // Va al pase de recortes
                        emitCubeFace(c, x, y, z, face, col, info->material, &glassBuf);
                        continue;
                    }
                    emitCubeFace(c, x, y, z, face, col, info->material, NULL);
                    if (y < minY)     minY = y;
                    if (y + 1 > maxY) maxY = y + 1;
                }
            }
        }
    }

    // Caras sólidas agrupadas por dirección (ver drawChunkSolid)
    for (int f = 0; f < 6; f++) {
        c->faceStart[f] = solidBuf.count;
        for (int i = 0; i < faceBuf[f].count; i++) vbPush(&solidBuf, &faceBuf[f].data[i]);
    }
    c->faceStart[6] = solidBuf.count;
    c->minY = minY;
    c->maxY = maxY;

    c->vertexCount = solidBuf.count;
    uploadVertices(&c->vao, &c->vbo, solidBuf.data, solidBuf.count);

    c->waterVertexCount = waterBuf.count;
    if (waterBuf.count > 0 || c->waterVao)
        uploadVertices(&c->waterVao, &c->waterVbo, waterBuf.data, waterBuf.count);

    c->glassVertexCount = glassBuf.count;
    if (glassBuf.count > 0 || c->glassVao)
        uploadVertices(&c->glassVao, &c->glassVbo, glassBuf.data, glassBuf.count);

    c->plantVertexCount = plantBuf.count;
    if (plantBuf.count > 0 || c->plantVao)
        uploadVertices(&c->plantVao, &c->plantVbo, plantBuf.data, plantBuf.count);

    c->dirty = false;
}
