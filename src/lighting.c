#include "../include/types.h"
#include "../include/lighting.h"

// ============ ESTADO GLOBAL DE ILUMINACIÓN ============
float gameTime        = 0.08f;
float nightFactor     = 0.0f;
Vec3  sunDirection    = {{{0.5f, 0.8f, 0.3f}}};
Vec3  skyColor        = {{{0.45f, 0.72f, 0.95f}}};
Vec3  skyHorizonColor = {{{0.70f, 0.82f, 0.92f}}};
Vec3  lightColor      = {{{1.0f, 0.97f, 0.92f}}};
Vec3  ambientColor    = {{{0.45f, 0.48f, 0.52f}}};
bool  isNight         = false;

// ============ MATRICES ============

Mat4 mat4Identity(void) {
    Mat4 m = {{0}};
    m.m[0] = m.m[5] = m.m[10] = m.m[15] = 1.0f;
    return m;
}

Mat4 mat4Perspective(float fov, float aspect, float nearP, float farP) {
    Mat4 m = {{0}};
    float tanHalf = tanf(fov / 2.0f);
    m.m[0]  = 1.0f / (aspect * tanHalf);
    m.m[5]  = 1.0f / tanHalf;
    m.m[10] = -(farP + nearP) / (farP - nearP);
    m.m[11] = -1.0f;
    m.m[14] = -(2.0f * farP * nearP) / (farP - nearP);
    return m;
}

static Vec3 v3norm(Vec3 v) {
    float l = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    return (Vec3){{{ v.x / l, v.y / l, v.z / l }}};
}

static Vec3 v3cross(Vec3 a, Vec3 b) {
    return (Vec3){{{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }}};
}

Mat4 mat4LookAt(Vec3 eye, Vec3 center, Vec3 up) {
    Vec3 f = v3norm((Vec3){{{ center.x - eye.x, center.y - eye.y, center.z - eye.z }}});
    Vec3 s = v3norm(v3cross(f, up));
    Vec3 u = v3cross(s, f);

    Mat4 m = mat4Identity();
    m.m[0] = s.x;  m.m[4] = s.y;  m.m[8]  = s.z;
    m.m[1] = u.x;  m.m[5] = u.y;  m.m[9]  = u.z;
    m.m[2] = -f.x; m.m[6] = -f.y; m.m[10] = -f.z;
    m.m[12] = -(s.x * eye.x + s.y * eye.y + s.z * eye.z);
    m.m[13] = -(u.x * eye.x + u.y * eye.y + u.z * eye.z);
    m.m[14] =   f.x * eye.x + f.y * eye.y + f.z * eye.z;
    return m;
}

Mat4 mat4Mul(const Mat4* a, const Mat4* b) {
    Mat4 r;
    for (int c = 0; c < 4; c++)
        for (int row = 0; row < 4; row++) {
            float s = 0.0f;
            for (int k = 0; k < 4; k++) s += a->m[k * 4 + row] * b->m[c * 4 + k];
            r.m[c * 4 + row] = s;
        }
    return r;
}

// ============ CICLO DÍA/NOCHE ============

static Vec3 mix3(Vec3 a, Vec3 b, float t) {
    return (Vec3){{{ lerpf(a.x, b.x, t), lerpf(a.y, b.y, t), lerpf(a.z, b.z, t) }}};
}

static void recomputeLighting(void) {
    // gameTime: 0 = amanecer, 0.25 = mediodía, 0.5 = atardecer, 0.75 = medianoche
    float a = gameTime * 2.0f * (float)M_PI;
    sunDirection = v3norm((Vec3){{{ -cosf(a), sinf(a), 0.25f }}});

    float h = sunDirection.y;
    isNight     = h < 0.0f;
    nightFactor = clampf((0.08f - h) / 0.28f, 0.0f, 1.0f);
    float day   = clampf(h / 0.35f, 0.0f, 1.0f);           // 0 en el horizonte, 1 a pleno día
    float dusk  = clampf(1.0f - fabsf(h) / 0.35f, 0.0f, 1.0f);  // Máximo en amanecer/atardecer

    const Vec3 NOON_LIGHT  = {{{1.00f, 0.97f, 0.92f}}}, DUSK_LIGHT  = {{{1.00f, 0.62f, 0.32f}}};
    const Vec3 NIGHT_LIGHT = {{{0.42f, 0.48f, 0.70f}}};
    const Vec3 NOON_AMB    = {{{0.50f, 0.54f, 0.60f}}}, DUSK_AMB    = {{{0.45f, 0.38f, 0.38f}}};
    const Vec3 NIGHT_AMB   = {{{0.22f, 0.25f, 0.38f}}};
    const Vec3 NOON_SKY    = {{{0.36f, 0.62f, 0.95f}}}, DUSK_SKY    = {{{0.35f, 0.42f, 0.68f}}};
    const Vec3 NIGHT_SKY   = {{{0.02f, 0.03f, 0.09f}}};
    const Vec3 NOON_HOR    = {{{0.72f, 0.84f, 0.96f}}}, DUSK_HOR    = {{{0.98f, 0.60f, 0.38f}}};
    const Vec3 NIGHT_HOR   = {{{0.06f, 0.08f, 0.16f}}};

    Vec3 dayLight = mix3(DUSK_LIGHT, NOON_LIGHT, day);
    Vec3 dayAmb   = mix3(DUSK_AMB,   NOON_AMB,   day);
    Vec3 daySky   = mix3(DUSK_SKY,   NOON_SKY,   day);
    Vec3 dayHor   = mix3(NOON_HOR,   DUSK_HOR,   dusk);

    lightColor      = mix3(dayLight, NIGHT_LIGHT, nightFactor);
    ambientColor    = mix3(dayAmb,   NIGHT_AMB,   nightFactor);
    skyColor        = mix3(daySky,   NIGHT_SKY,   nightFactor);
    skyHorizonColor = mix3(dayHor,   NIGHT_HOR,   nightFactor);
}

void setTimeOfDay(float t) {
    gameTime = t - floorf(t);
    recomputeLighting();
}

void updateDayNightCycle(float deltaTime) {
    float duration = fastDayNight ? FAST_DAY_DURATION : DAY_DURATION;
    setTimeOfDay(gameTime + deltaTime / duration);
}
