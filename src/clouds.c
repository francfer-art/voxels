#include "../include/types.h"
#include "../include/clouds.h"
#include "../include/noise.h"
#include "../include/mesh.h"
#include "../include/renderer.h"
#include "../include/shaders.h"

typedef struct {
    // Parámetros
    float    cell;          // Tamaño horizontal de una celda (bloques)
    float    layerHeight;   // Altura de cada nivel
    float    baseY;
    int      maxLevels;
    float    noiseScale;
    float    speed;         // Velocidad del viento (bloques/s)
    float    alpha;
    float    sparsity;      // Desplaza el umbral: más alto = menos nubes
    int      radius;        // Radio de la malla (en celdas)
    uint32_t salt;
    // Estado
    GLuint   vao, vbo;
    int      count;
    int      builtX, builtZ;
    float    builtCoverage;
    float    offset;        // Desplazamiento acumulado por el viento
} CloudLayer;

static CloudLayer layers[2] = {
    // Cúmulos
    { 6.0f, 4.0f, 118.0f, 5, 0.085f, 1.6f, 0.96f, 0.00f, 40, 901, 0, 0, 0, 1 << 30, 1 << 30, -1.0f, 0.0f },
    // Estratos altos
    { 16.0f, 2.0f, 168.0f, 1, 0.045f, 3.2f, 0.45f, 0.14f, 24, 902, 0, 0, 0, 1 << 30, 1 << 30, -1.0f, 0.0f },
};

static GLuint program = 0;
static float  coverage = 0.5f, coverageTime = 0.0f;
static bool   coverageLocked = false;
static const float WIND_X = 0.94f, WIND_Z = 0.34f;

float cloudCoverage(void)          { return coverage; }
void  setCloudCoverage(float c)    { coverage = clampf(c, 0.0f, 1.0f); coverageLocked = true; }

// Niveles de nube en la celda (cx, cz) de una capa
static int cloudLevels(const CloudLayer* L, int cx, int cz) {
    float n = fbm2((float)cx * L->noiseScale, (float)cz * L->noiseScale, 4, L->salt);
    n += (hashToUnit(hash2i(cx, cz, L->salt + 7)) - 0.5f) * 0.06f;   // Bordes irregulares
    float threshold = lerpf(0.28f, -0.12f, coverage) + L->sparsity;
    float d = n - threshold;
    if (d <= 0.0f) return 0;
    int levels = 1 + (int)(d * 14.0f);
    return levels > L->maxLevels ? L->maxLevels : levels;
}

static void pushFace(Vertex** buf, int* count, int* cap, float x0, float y0, float z0,
                     float x1, float y1, float z1, int face) {
    // face: 0 +X, 1 -X, 2 +Y, 3 -Y, 4 +Z, 5 -Z
    static const float NRM[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
    float p[4][3];
    switch (face) {
        case 0: { float q[4][3] = {{x1,y0,z1},{x1,y0,z0},{x1,y1,z0},{x1,y1,z1}}; memcpy(p, q, sizeof p); break; }
        case 1: { float q[4][3] = {{x0,y0,z0},{x0,y0,z1},{x0,y1,z1},{x0,y1,z0}}; memcpy(p, q, sizeof p); break; }
        case 2: { float q[4][3] = {{x0,y1,z1},{x1,y1,z1},{x1,y1,z0},{x0,y1,z0}}; memcpy(p, q, sizeof p); break; }
        case 3: { float q[4][3] = {{x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1}}; memcpy(p, q, sizeof p); break; }
        case 4: { float q[4][3] = {{x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}}; memcpy(p, q, sizeof p); break; }
        default:{ float q[4][3] = {{x1,y0,z0},{x0,y0,z0},{x0,y1,z0},{x1,y1,z0}}; memcpy(p, q, sizeof p); break; }
    }
    static const float WHITE[3] = { 1, 1, 1 };
    if (*count + 4 > *cap) {
        *cap = *cap ? *cap * 2 : 8192;
        *buf = realloc(*buf, (size_t)*cap * sizeof(Vertex));
        if (!*buf) { fprintf(stderr, "Sin memoria para las nubes\n"); exit(1); }
    }
    for (int i = 0; i < 4; i++)
        (*buf)[(*count)++] = makeVertex(p[i][0], p[i][1], p[i][2], (int)NRM[face][0], (int)NRM[face][1],
                                        (int)NRM[face][2], WHITE, 0, 0, 0, 1.0f);
}

static void rebuildLayer(CloudLayer* L, int centerX, int centerZ) {
    static Vertex* buf = NULL;
    static int     cap = 0;
    int count = 0;
    int R = L->radius, W = 2 * R + 3;

    // Rejilla de niveles con borde para comparar vecinos
    int* lv = malloc(sizeof(int) * (size_t)W * (size_t)W);
    for (int i = 0; i < W; i++)
        for (int j = 0; j < W; j++)
            lv[i * W + j] = cloudLevels(L, centerX + i - R - 1, centerZ + j - R - 1);

    for (int i = 1; i < W - 1; i++) {
        for (int j = 1; j < W - 1; j++) {
            int levels = lv[i * W + j];
            if (!levels) continue;
            int   cx = centerX + i - R - 1, cz = centerZ + j - R - 1;
            float x0 = (float)cx * L->cell, x1 = x0 + L->cell;
            float z0 = (float)cz * L->cell, z1 = z0 + L->cell;
            int nb[4] = { lv[(i + 1) * W + j], lv[(i - 1) * W + j], lv[i * W + j + 1], lv[i * W + j - 1] };

            for (int l = 0; l < levels; l++) {
                // Cada nivel superior es un poco más estrecho: formas redondeadas
                float inset = (float)l * L->cell * 0.12f;
                float y0 = L->baseY + (float)l * L->layerHeight, y1 = y0 + L->layerHeight;
                float ax0 = x0 + (nb[1] > l ? 0 : inset), ax1 = x1 - (nb[0] > l ? 0 : inset);
                float az0 = z0 + (nb[3] > l ? 0 : inset), az1 = z1 - (nb[2] > l ? 0 : inset);

                // La tapa se emite en todos los niveles: el anillo que deja el
                // estrechamiento del nivel superior también queda a la vista
                pushFace(&buf, &count, &cap, ax0, y0, az0, ax1, y1, az1, 2);
                if (l == 0)     pushFace(&buf, &count, &cap, ax0, y0, az0, ax1, y1, az1, 3);
                if (nb[0] <= l) pushFace(&buf, &count, &cap, ax0, y0, az0, ax1, y1, az1, 0);
                if (nb[1] <= l) pushFace(&buf, &count, &cap, ax0, y0, az0, ax1, y1, az1, 1);
                if (nb[2] <= l) pushFace(&buf, &count, &cap, ax0, y0, az0, ax1, y1, az1, 4);
                if (nb[3] <= l) pushFace(&buf, &count, &cap, ax0, y0, az0, ax1, y1, az1, 5);
            }
        }
    }
    free(lv);

    L->count = count;
    uploadVertices(&L->vao, &L->vbo, buf, count);
    L->builtX = centerX;
    L->builtZ = centerZ;
    L->builtCoverage = coverage;
}

void initClouds(void) {
    program = createProgram(CLOUD_VS, CLOUD_FS);
}

void updateClouds(float dt) {
    if (!coverageLocked) {
        coverageTime += dt;
        // Alterna lentamente entre cielos despejados y nublados
        coverage = 0.5f + 0.32f * sinf(coverageTime * 0.011f) + 0.12f * sinf(coverageTime * 0.037f + 1.3f);
        coverage = clampf(coverage, 0.05f, 0.95f);
    }
    for (int i = 0; i < 2; i++) {
        CloudLayer* L = &layers[i];
        L->offset += L->speed * dt;
        float camX = camera.position.x - L->offset * WIND_X;
        float camZ = camera.position.z - L->offset * WIND_Z;
        int cx = (int)floorf(camX / L->cell), cz = (int)floorf(camZ / L->cell);
        if (cx != L->builtX || cz != L->builtZ || fabsf(coverage - L->builtCoverage) > 0.03f)
            rebuildLayer(L, cx, cz);
    }
}

void renderClouds(const Mat4* projection, const Mat4* view) {
    if (cloudMode != CLOUDS_VOXEL || !program) return;

    glUseProgram(program);
    setUniformMat4(program, "projection", projection);
    setUniformMat4(program, "view", view);
    setUniform3f(program, "lightColor", lightColor);
    setUniform3f(program, "ambientColor", ambientColor);
    setUniform3f(program, "fogColor", skyHorizonColor);
    setUniform3f(program, "sunDir", sunDirection);
    setUniform3f(program, "viewPos", camera.position);
    setUniform1f(program, "nightFactor", nightFactor);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    for (int i = 0; i < 2; i++) {
        CloudLayer* L = &layers[i];
        if (!L->vao || !L->count) continue;
        setUniform3f(program, "offset", vec3(L->offset * WIND_X, 0.0f, L->offset * WIND_Z));
        setUniform1f(program, "alpha", L->alpha);
        setUniform1f(program, "fadeRadius", (float)L->radius * L->cell);
        glBindVertexArray(L->vao);

        // 1) Solo profundidad; 2) color con GL_LEQUAL: evita ver caras internas
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        drawQuads(L->vao, L->count);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        drawQuads(L->vao, L->count);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
    }
    glDisable(GL_BLEND);
    glBindVertexArray(0);
}

void freeClouds(void) {
    for (int i = 0; i < 2; i++) {
        if (layers[i].vao) {
            glDeleteVertexArrays(1, &layers[i].vao);
            glDeleteBuffers(1, &layers[i].vbo);
        }
    }
    if (program) glDeleteProgram(program);
}
