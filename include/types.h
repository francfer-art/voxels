#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <time.h>

#if defined(__EMSCRIPTEN__)
// Web build: WebGL 2 (OpenGL ES 3.0)
#include <emscripten.h>
#include <emscripten/html5.h>
#define GLFW_INCLUDE_ES3
#include <GLFW/glfw3.h>
#elif defined(__APPLE__)
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl3.h>
#include <GLFW/glfw3.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#include <GLFW/glfw3.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ============ CONFIGURATION ============
#define WINDOW_WIDTH      1280
#define WINDOW_HEIGHT     720
#define CHUNK_SIZE        16
#define WORLD_HEIGHT      96
#define SEA_LEVEL         28
#define RENDER_DISTANCE   24                    // Maximum render distance (chunks)
#define CHUNK_SLOTS       (RENDER_DISTANCE * 2 + 3)   // +1 ring of data without meshes
#define DEFAULT_RENDER_DISTANCE 8
#define PLAYER_HEIGHT     1.8f
#define PLAYER_WIDTH      0.6f
#define DAY_DURATION      120.0f                // Seconds per day (normal mode)
#define FAST_DAY_DURATION 30.0f                 // Seconds per day (fast mode)
#define WATER_UPDATE_INTERVAL 0.15f
#define WATER_LEVEL_MAX   8
#define CHUNK_GEN_BUDGET  6                     // Max chunks generated per frame
#define CHUNK_MESH_BUDGET 12                    // Max meshes built per frame
#define CHUNK_TIME_BUDGET 0.004                 // Seconds per frame for generating and meshing
#define MAX_CHUNK_LIGHTS  32                    // Light-emitting lanterns per chunk
#define MAX_POINT_LIGHTS  32                    // Point lights sent to the shader
#define PLANT_DISTANCE    8                     // Chunk radius in which plants are drawn

// ============ ENUMS ============
typedef enum {
    GAME_PLAYING = 0,
    GAME_MENU
} GameState;

typedef enum {
    CLOUDS_VOXEL = 0,   // Volumetric clouds + cirrus in the sky
    CLOUDS_FLAT,        // Only clouds painted on the sky dome
    CLOUDS_OFF,
    CLOUD_MODE_COUNT
} CloudMode;

typedef enum {
    BIOME_OCEAN = 0,
    BIOME_RIVER,
    BIOME_BEACH,
    BIOME_PLAINS,
    BIOME_FOREST,
    BIOME_BIRCH_FOREST,
    BIOME_AUTUMN_FOREST,
    BIOME_CHERRY_GROVE,
    BIOME_TAIGA,
    BIOME_SNOWY,
    BIOME_DESERT,
    BIOME_BADLANDS,
    BIOME_SAVANNA,
    BIOME_JUNGLE,
    BIOME_SWAMP,
    BIOME_MOUNTAINS,
    BIOME_COUNT
} BiomeType;

// ============ STRUCTS ============
typedef struct {
    union {
        struct { float x, y, z; };
        struct { float r, g, b; };
    };
} Vec3;

typedef struct {
    float m[16];
} Mat4;

typedef struct {
    Vec3 position;
    float yaw, pitch;
    Vec3 front, right, up;
} Camera;

typedef struct {
    uint8_t blocks[CHUNK_SIZE][WORLD_HEIGHT][CHUNK_SIZE];
    uint8_t water [CHUNK_SIZE][WORLD_HEIGHT][CHUNK_SIZE];   // Water level per block
    uint8_t biomes[CHUNK_SIZE][CHUNK_SIZE];
    int16_t lights[MAX_CHUNK_LIGHTS][3];     // Local positions of lanterns
    int     lightCount;
    int cx, cz;
    GLuint vao, vbo;
    int vertexCount;
    int faceStart[7];                        // Vertices grouped by face direction
    int minY, maxY;                          // Height range covered by solid faces
    GLuint waterVao, waterVbo;
    int waterVertexCount;
    GLuint plantVao, plantVbo;               // Cross-shaped plants (no culling, near only)
    int plantVertexCount;
    GLuint glassVao, glassVbo;               // Glass (cut out with discard)
    int glassVertexCount;
    bool dirty;
    bool generated;
} Chunk;

// Vertex shared by blocks, water and clouds: 24 bytes. Faces are 4-vertex
// quads drawn with a shared index buffer.
typedef struct {
    float   x, y, z;
    int8_t  nx, ny, nz, pad;          // Normal (normalised to -1..1 in the shader)
    uint8_t r, g, b, a;               // Colour (0..1 in the shader); water: r = depth / 16
    uint8_t u, v, material, ao;       // UV (0/1), material and occlusion (0..255)
} Vertex;

static inline uint8_t unitToByte(float f) {
    return (uint8_t)(f <= 0.0f ? 0 : (f >= 1.0f ? 255 : (int)(f * 255.0f + 0.5f)));
}

static inline Vertex makeVertex(float x, float y, float z, int nx, int ny, int nz,
                                const float col[3], int u, int v, int material, float ao) {
    Vertex r = { x, y, z, (int8_t)(nx * 127), (int8_t)(ny * 127), (int8_t)(nz * 127), 0,
                 unitToByte(col[0]), unitToByte(col[1]), unitToByte(col[2]), 255,
                 (uint8_t)u, (uint8_t)v, (uint8_t)material, unitToByte(ao) };
    return r;
}

// ============ MATH HELPERS ============
static inline Vec3 vec3(float x, float y, float z) {
    Vec3 v; v.x = x; v.y = y; v.z = z;
    return v;
}
static inline float clampf(float val, float mn, float mx) {
    return val < mn ? mn : (val > mx ? mx : val);
}
static inline float lerpf(float a, float b, float t) {
    return a + t * (b - a);
}
static inline int floorDiv(int a, int b) {
    return (a >= 0) ? a / b : -((-a + b - 1) / b);
}
static inline int floorMod(int a, int b) {
    int m = a % b;
    return m < 0 ? m + b : m;
}

// ============ GLOBAL VARIABLES (extern) ============
extern GLFWwindow*  window;
extern Camera       camera;
extern unsigned int seed;

// Lighting / day-night
extern float gameTime;       // 0 = sunrise, 0.25 = noon, 0.5 = sunset, 0.75 = midnight
extern float nightFactor;    // 0 = full day, 1 = deep night (smooth transition)
extern Vec3  sunDirection;
extern Vec3  skyColor;
extern Vec3  skyHorizonColor;
extern Vec3  lightColor;
extern Vec3  ambientColor;
extern bool  isNight;

// Game state / settings
extern GameState gameState;
extern bool      collisionsEnabled;
extern bool      fastDayNight;
extern bool      showHud;
extern int       currentRenderDistance;
extern CloudMode cloudMode;
extern bool      inSettingsMenu;
extern int       menuSelection;

// Global time (animations)
extern float globalTime;

// Window size (points) and framebuffer size (pixels)
extern int windowWidth, windowHeight;
extern int framebufferWidth, framebufferHeight;

// Input
extern bool   keys[GLFW_KEY_LAST + 1];
extern double lastMouseX, lastMouseY;
extern bool   firstMouse;
