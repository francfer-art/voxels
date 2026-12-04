#include "../include/types.h"
#include "../include/blocks.h"
#include "../include/renderer.h"
#include "../include/lighting.h"
#include "../include/shaders.h"
#include "../include/world.h"
#include "../include/clouds.h"
#include "../include/image.h"
#include "../include/mesh.h"

// blockProgram: opaco, sin discard (la GPU puede descartar lo tapado antes de sombrear)
// cutoutProgram: plantas y cristal, con siluetas recortadas por discard
static GLuint blockProgram = 0, cutoutProgram = 0, waterProgram = 0, skyProgram = 0;
static GLuint skyVao = 0, skyVbo = 0;

// ============ SHADERS ============

static GLuint compileShader(const char* body, GLenum type, const char* defines) {
#ifdef __EMSCRIPTEN__
    const char* header = "#version 300 es\nprecision highp float;\nprecision highp int;\n";
#else
    const char* header = "#version 330 core\n";
#endif
    const char* parts[4] = { header, defines, materialShaderDefines(), body };
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 4, parts, NULL);
    glCompileShader(shader);

    GLint ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        fprintf(stderr, "Error compilando %s shader:\n%s\n",
                type == GL_VERTEX_SHADER ? "vertex" : "fragment", log);
        exit(1);
    }
    return shader;
}

static GLuint createProgramDefs(const char* vertexSrc, const char* fragmentSrc, const char* defines) {
    GLuint vs = compileShader(vertexSrc, GL_VERTEX_SHADER, defines);
    GLuint fs = compileShader(fragmentSrc, GL_FRAGMENT_SHADER, defines);
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(prog, sizeof(log), NULL, log);
        fprintf(stderr, "Error enlazando shaders:\n%s\n", log);
        exit(1);
    }
    return prog;
}

GLuint createProgram(const char* vertexSrc, const char* fragmentSrc) {
    return createProgramDefs(vertexSrc, fragmentSrc, "#define CUT\n");
}

void setUniform1f(GLuint p, const char* name, float v)          { glUniform1f(glGetUniformLocation(p, name), v); }
void setUniform2f(GLuint p, const char* name, float x, float y) { glUniform2f(glGetUniformLocation(p, name), x, y); }
void setUniform3f(GLuint p, const char* name, Vec3 v)           { glUniform3f(glGetUniformLocation(p, name), v.x, v.y, v.z); }
void setUniformMat4(GLuint p, const char* name, const Mat4* m)  { glUniformMatrix4fv(glGetUniformLocation(p, name), 1, GL_FALSE, m->m); }

void initRenderer(void) {
    blockProgram  = createProgramDefs(BLOCK_VS, BLOCK_FS, "#define CUT\n");
    cutoutProgram = createProgramDefs(BLOCK_VS, BLOCK_FS, "#define CUT discard\n");
    waterProgram = createProgram(WATER_VS, WATER_FS);
    skyProgram   = createProgram(SKY_VS, SKY_FS);

    static const float cube[] = {
        -1,-1,-1,  1,-1,-1,  1, 1,-1,   1, 1,-1, -1, 1,-1, -1,-1,-1,
        -1,-1, 1,  1, 1, 1,  1,-1, 1,   1, 1, 1, -1,-1, 1, -1, 1, 1,
        -1, 1, 1, -1,-1,-1, -1, 1,-1,  -1,-1,-1, -1, 1, 1, -1,-1, 1,
         1, 1, 1,  1, 1,-1,  1,-1,-1,   1,-1,-1,  1,-1, 1,  1, 1, 1,
        -1,-1,-1,  1,-1, 1,  1,-1,-1,   1,-1, 1, -1,-1,-1, -1,-1, 1,
        -1, 1,-1,  1, 1,-1,  1, 1, 1,   1, 1, 1, -1, 1, 1, -1, 1,-1
    };
    glGenVertexArrays(1, &skyVao);
    glGenBuffers(1, &skyVbo);
    glBindVertexArray(skyVao);
    glBindBuffer(GL_ARRAY_BUFFER, skyVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(cube), cube, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    initClouds();
}

void shutdownRenderer(void) {
    freeClouds();
    glDeleteProgram(blockProgram);
    glDeleteProgram(cutoutProgram);
    glDeleteProgram(waterProgram);
    glDeleteProgram(skyProgram);
    glDeleteVertexArrays(1, &skyVao);
    glDeleteBuffers(1, &skyVbo);
    freeQuadIndices();
}

// ============ FRUSTUM CULLING ============

typedef struct { float p[6][4]; } Frustum;

static Frustum extractFrustum(const Mat4* clip) {
    Frustum f;
    const float* m = clip->m;
    for (int i = 0; i < 3; i++) {
        for (int s = 0; s < 2; s++) {
            float sign = s ? -1.0f : 1.0f;
            float* pl = f.p[i * 2 + s];
            for (int k = 0; k < 4; k++) pl[k] = m[k * 4 + 3] + sign * m[k * 4 + i];
        }
    }
    return f;
}

static bool boxVisible(const Frustum* f, float x0, float y0, float z0, float x1, float y1, float z1) {
    for (int i = 0; i < 6; i++) {
        const float* p = f->p[i];
        float x = p[0] > 0 ? x1 : x0, y = p[1] > 0 ? y1 : y0, z = p[2] > 0 ? z1 : z0;
        if (p[0] * x + p[1] * y + p[2] * z + p[3] < 0.0f) return false;
    }
    return true;
}

// ============ LUCES PUNTUALES ============
// Los farolillos más cercanos a la cámara se envían al shader como luces.

static int collectPointLights(float* out, int maxLights) {
    float dist2[MAX_POINT_LIGHTS];
    int   n = 0;
    int   pcx = floorDiv((int)floorf(camera.position.x), CHUNK_SIZE);
    int   pcz = floorDiv((int)floorf(camera.position.z), CHUNK_SIZE);
    for (int cx = pcx - 4; cx <= pcx + 4; cx++)
        for (int cz = pcz - 4; cz <= pcz + 4; cz++) {
            Chunk* c = getChunk(cx, cz);
            if (!c) continue;
            for (int i = 0; i < c->lightCount; i++) {
                float x = (float)(cx * CHUNK_SIZE + c->lights[i][0]) + 0.5f;
                float y = (float)c->lights[i][1] + 0.5f;
                float z = (float)(cz * CHUNK_SIZE + c->lights[i][2]) + 0.5f;
                float dx = x - camera.position.x, dy = y - camera.position.y, dz = z - camera.position.z;
                float d2 = dx * dx + dy * dy + dz * dz;
                // Inserción ordenada: nos quedamos con las más cercanas
                int pos = n < maxLights ? n++ : maxLights;
                while (pos > 0 && dist2[pos - 1] > d2) {
                    if (pos < maxLights) {
                        dist2[pos] = dist2[pos - 1];
                        memcpy(&out[pos * 3], &out[(pos - 1) * 3], sizeof(float) * 3);
                    }
                    pos--;
                }
                if (pos < maxLights) {
                    dist2[pos] = d2;
                    out[pos * 3] = x; out[pos * 3 + 1] = y; out[pos * 3 + 2] = z;
                }
            }
        }
    return n;
}

// ============ RENDER ============

static void setLightingUniforms(GLuint prog, float fogStart, float fogEnd) {
    Vec3 lightDir = sunDirection.y >= 0.0f ? sunDirection
                                           : vec3(-sunDirection.x, -sunDirection.y, -sunDirection.z);
    setUniform3f(prog, "lightDir", lightDir);
    setUniform3f(prog, "sunDir", sunDirection);
    setUniform3f(prog, "lightColor", lightColor);
    setUniform3f(prog, "ambientColor", ambientColor);
    setUniform3f(prog, "skyColor", skyColor);
    setUniform3f(prog, "fogColor", skyHorizonColor);
    setUniform3f(prog, "viewPos", camera.position);
    setUniform1f(prog, "time", globalTime);
    setUniform1f(prog, "nightFactor", nightFactor);
    setUniform1f(prog, "fogStart", fogStart);
    setUniform1f(prog, "fogEnd", fogEnd);
}

static void setPointLightUniforms(GLuint prog) {
    float lights[MAX_POINT_LIGHTS * 3];
    int n = collectPointLights(lights, MAX_POINT_LIGHTS);
    glUniform1i(glGetUniformLocation(prog, "numLights"), n);
    if (n > 0) glUniform3fv(glGetUniformLocation(prog, "pointLights"), n, lights);
}

void renderWorld(int width, int height) {
    glViewport(0, 0, width, height);
    glClearColor(skyHorizonColor.r, skyHorizonColor.g, skyHorizonColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    int   rd       = loadedRenderDistance();
    float fogEnd   = (float)(rd * CHUNK_SIZE) - 6.0f;
    float fogStart = fogEnd * 0.55f;

    Mat4 projection = mat4Perspective(70.0f * (float)M_PI / 180.0f, (float)width / (float)height, 0.1f, 1000.0f);
    Vec3 target     = vec3(camera.position.x + camera.front.x, camera.position.y + camera.front.y,
                           camera.position.z + camera.front.z);
    Mat4 view       = mat4LookAt(camera.position, target, camera.up);
    Mat4 clip       = mat4Mul(&projection, &view);
    Frustum frustum = extractFrustum(&clip);

    // ---- Cielo ----
    // El cubo se proyecta a profundidad 1.0: sin test de profundidad, o no pasaría GL_LESS
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glUseProgram(skyProgram);
    setUniformMat4(skyProgram, "projection", &projection);
    setUniformMat4(skyProgram, "view", &view);
    setUniform3f(skyProgram, "sunDir", sunDirection);
    setUniform3f(skyProgram, "skyColorTop", skyColor);
    setUniform3f(skyProgram, "skyColorBottom", skyHorizonColor);
    setUniform3f(skyProgram, "lightColor", lightColor);
    setUniform1f(skyProgram, "nightFactor", nightFactor);
    setUniform1f(skyProgram, "time", globalTime);
    setUniform1f(skyProgram, "paintedClouds", cloudMode == CLOUDS_FLAT ? 1.0f : 0.0f);
    setUniform1f(skyProgram, "cirrus", cloudMode != CLOUDS_OFF ? 1.0f : 0.0f);
    setUniform1f(skyProgram, "coverage", cloudCoverage());
    glBindVertexArray(skyVao);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    // ---- Bloques sólidos ----
    int pcx = floorDiv((int)floorf(camera.position.x), CHUNK_SIZE);
    int pcz = floorDiv((int)floorf(camera.position.z), CHUNK_SIZE);

    glUseProgram(blockProgram);
    setUniformMat4(blockProgram, "projection", &projection);
    setUniformMat4(blockProgram, "view", &view);
    setLightingUniforms(blockProgram, fogStart, fogEnd);
    setPointLightUniforms(blockProgram);

    for (int cx = pcx - rd; cx <= pcx + rd; cx++)
        for (int cz = pcz - rd; cz <= pcz + rd; cz++) {
            Chunk* c = getChunk(cx, cz);
            if (!c || !c->vao || c->vertexCount == 0) continue;
            float x0 = (float)(cx * CHUNK_SIZE), z0 = (float)(cz * CHUNK_SIZE);
            if (!boxVisible(&frustum, x0, 0, z0, x0 + CHUNK_SIZE, WORLD_HEIGHT, z0 + CHUNK_SIZE)) continue;
            drawChunkSolid(c, camera.position);
        }

    // ---- Recortes: cristal (a cualquier distancia) y plantas (solo cerca, sin culling) ----
    glUseProgram(cutoutProgram);
    setUniformMat4(cutoutProgram, "projection", &projection);
    setUniformMat4(cutoutProgram, "view", &view);
    setLightingUniforms(cutoutProgram, fogStart, fogEnd);
    setPointLightUniforms(cutoutProgram);
    for (int cx = pcx - rd; cx <= pcx + rd; cx++)
        for (int cz = pcz - rd; cz <= pcz + rd; cz++) {
            Chunk* c = getChunk(cx, cz);
            if (!c || !c->glassVao || c->glassVertexCount == 0) continue;
            float x0 = (float)(cx * CHUNK_SIZE), z0 = (float)(cz * CHUNK_SIZE);
            if (!boxVisible(&frustum, x0, 0, z0, x0 + CHUNK_SIZE, WORLD_HEIGHT, z0 + CHUNK_SIZE)) continue;
            drawQuads(c->glassVao, c->glassVertexCount);
        }

    int pd = rd < PLANT_DISTANCE ? rd : PLANT_DISTANCE;
    glDisable(GL_CULL_FACE);
    for (int cx = pcx - pd; cx <= pcx + pd; cx++)
        for (int cz = pcz - pd; cz <= pcz + pd; cz++) {
            Chunk* c = getChunk(cx, cz);
            if (!c || !c->plantVao || c->plantVertexCount == 0) continue;
            float x0 = (float)(cx * CHUNK_SIZE), z0 = (float)(cz * CHUNK_SIZE);
            if (!boxVisible(&frustum, x0, 0, z0, x0 + CHUNK_SIZE, WORLD_HEIGHT, z0 + CHUNK_SIZE)) continue;
            drawQuads(c->plantVao, c->plantVertexCount);
        }
    glEnable(GL_CULL_FACE);

    // ---- Agua (transparente, sin escribir profundidad) ----
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glUseProgram(waterProgram);
    setUniformMat4(waterProgram, "projection", &projection);
    setUniformMat4(waterProgram, "view", &view);
    setLightingUniforms(waterProgram, fogStart, fogEnd);
    for (int cx = pcx - rd; cx <= pcx + rd; cx++)
        for (int cz = pcz - rd; cz <= pcz + rd; cz++) {
            Chunk* c = getChunk(cx, cz);
            if (!c || !c->waterVao || c->waterVertexCount == 0) continue;
            float x0 = (float)(cx * CHUNK_SIZE), z0 = (float)(cz * CHUNK_SIZE);
            if (!boxVisible(&frustum, x0, 0, z0, x0 + CHUNK_SIZE, WORLD_HEIGHT, z0 + CHUNK_SIZE)) continue;
            drawQuads(c->waterVao, c->waterVertexCount);
        }
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);

    // ---- Nubes ----
    renderClouds(&projection, &view);
    glBindVertexArray(0);
}

bool saveScreenshot(const char* path, int width, int height) {
    uint8_t* pixels = malloc((size_t)width * (size_t)height * 3);
    if (!pixels) return false;
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels);
    bool ok = writePNG(path, width, height, pixels, true);
    free(pixels);
    return ok;
}
