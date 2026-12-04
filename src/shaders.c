#include "../include/shaders.h"

#define GLSL(...) #__VA_ARGS__ "\n"

// ============ UTILIDADES COMPARTIDAS ============

#define NOISE_FUNCS \
    "float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }\n" \
    "float hash13(vec3 p) { p = fract(p * 0.1031); p += dot(p, p.zyx + 31.32); return fract((p.x + p.y) * p.z); }\n" \
    "float vnoise2(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);\n" \
    "    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), f.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), f.x), f.y); }\n" \
    "float vnoise3(vec3 p) { vec3 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);\n" \
    "    return mix(mix(mix(hash13(i), hash13(i + vec3(1,0,0)), f.x), mix(hash13(i + vec3(0,1,0)), hash13(i + vec3(1,1,0)), f.x), f.y),\n" \
    "               mix(mix(hash13(i + vec3(0,0,1)), hash13(i + vec3(1,0,1)), f.x), mix(hash13(i + vec3(0,1,1)), hash13(i + vec3(1,1,1)), f.x), f.y), f.z); }\n" \
    "float fbm2(vec2 p) { float v = 0.0, a = 0.5; for (int i = 0; i < 5; i++) { v += a * vnoise2(p); p *= 2.03; a *= 0.5; } return v; }\n"

// ============ BLOQUES ============

const char* BLOCK_VS =
    GLSL(
    layout(location = 0) in vec3 aPos;
    layout(location = 1) in vec3 aNormal;
    layout(location = 2) in vec3 aColor;
    layout(location = 3) in vec2 aUV;
    layout(location = 4) in vec2 aMatAO;

    out vec3 vPos;
    out vec3 vNormal;
    out vec3 vColor;
    out vec2 vUV;
    out float vAO;
    flat out int vMat;

    uniform mat4 projection;
    uniform mat4 view;
    uniform float time;

    void main() {
        vec3 p = aPos;
        int mat = int(aMatAO.x + 0.5);
        // Viento: plantas (solo la parte de arriba) y hojas
        if (mat >= MAT_PLANT_GRASS && mat <= MAT_PLANT_CANE && aUV.y > 0.5) {
            float w = sin(time * 1.7 + p.x * 0.7 + p.z * 0.5) * 0.07 + sin(time * 2.9 + p.z * 1.3) * 0.03;
            p.x += w; p.z += w * 0.6;
        } else if (mat == MAT_LEAVES) {
            p += vec3(0.025, 0.012, 0.025) * sin(time * 1.3 + p.x * 0.9 + p.y * 0.7 + p.z * 1.1);
        }
        vPos = p;
        vNormal = aNormal;
        vColor = aColor;
        vUV = aUV;
        vAO = aMatAO.y / 255.0;
        vMat = mat;
        gl_Position = projection * view * vec4(p, 1.0);
    }
    );

const char* BLOCK_FS =
    NOISE_FUNCS
    GLSL(
    in vec3 vPos;
    in vec3 vNormal;
    in vec3 vColor;
    in vec2 vUV;
    in float vAO;
    flat in int vMat;
    out vec4 FragColor;

    uniform vec3 lightDir;
    uniform vec3 sunDir;
    uniform vec3 lightColor;
    uniform vec3 ambientColor;
    uniform vec3 fogColor;
    uniform vec3 viewPos;
    uniform float time;
    uniform float fogStart;
    uniform float fogEnd;
    uniform float nightFactor;
    uniform vec3  pointLights[MAX_POINT_LIGHTS];
    uniform int   numLights;

    // Celdas de Voronoi: x = distancia al centro más cercano, y = borde, z = id
    vec3 worley(vec2 p, float salt) {
        vec2 i = floor(p), f = fract(p);
        float d1 = 8.0, d2 = 8.0, id = 0.0;
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++) {
                vec2 g = vec2(x, y);
                vec2 o = vec2(hash12(i + g + salt), hash12(i + g + salt + 17.0)) * 0.8 + 0.1;
                float d = length(g + o - f);
                if (d < d1) { d2 = d1; d1 = d; id = hash12(i + g + salt * 3.0); }
                else if (d < d2) d2 = d;
            }
        return vec3(d1, d2 - d1, id);
    }

    float segDist(vec2 p, vec2 a, vec2 b) {
        vec2 pa = p - a, ba = b - a;
        return length(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0));
    }

    float edgeDist(vec2 uv) { return min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y)); }

    void main() {
        vec3  N      = normalize(vNormal);
        vec3  inside = vPos - N * 0.01;
        vec3  block  = floor(inside);
        vec2  uv     = vUV;
        vec2  texel  = floor(uv * 16.0);
        float n      = hash13(vec3(texel, 0.0) + block * 17.0 + N * 3.0);  // Ruido "pixelado" 16x16
        float big    = vnoise3(vPos * 0.9);
        float bseed  = dot(block, vec3(1.0, 7.0, 13.0));
        bool  side   = abs(N.y) < 0.5;
        bool  top    = N.y > 0.5;
        int   m      = vMat;

        vec3  c = vColor;
        float emissive = 0.0, specular = 0.0;

        if (m == MAT_GRASS) {
            vec3 dirt = vec3(0.53, 0.38, 0.26) * (0.8 + 0.35 * n);
            if (top) c *= 0.82 + 0.3 * n;
            else if (side) {
                float fringe = 0.72 + 0.18 * hash12(vec2(texel.x, bseed));
                c = (uv.y > fringe) ? c * (0.85 + 0.25 * n) : dirt;
            } else c = dirt;
        }
        else if (m == MAT_DIRT)      { c *= 0.78 + 0.4 * n; if (n > 0.94) c *= 0.7; }
        else if (m == MAT_STONE)     { c *= 0.80 + 0.22 * n + 0.18 * (big - 0.5); }
        else if (m == MAT_SAND)      { c *= 0.90 + 0.16 * n; }
        else if (m == MAT_SANDSTONE) { c *= 0.92 + 0.10 * n; if (side && fract(uv.y * 4.0) < 0.1) c *= 0.85; }
        else if (m == MAT_GRAVEL)    { c *= 0.62 + 0.6 * hash13(floor(inside * 5.0) + N); }
        else if (m == MAT_SNOW)      { c *= 0.95 + 0.06 * n; if (n > 0.985) c += 0.25; specular = 0.25; }
        else if (m == MAT_ICE) {
            c *= 0.9 + 0.12 * big;
            if (abs(sin((uv.x * 3.0 + uv.y * 5.0 + big * 4.0) * 3.1)) < 0.05) c *= 1.25;
            specular = 0.8;
        }
        else if (m == MAT_LOG || m == MAT_BIRCH_LOG) {
            if (side) {
                if (m == MAT_LOG) {
                    float s = hash12(vec2(texel.x, block.y * 3.0 + block.x + block.z));
                    c *= 0.72 + 0.4 * s;
                    if (fract(uv.x * 4.0 + s * 0.3) < 0.18) c *= 0.7;
                } else {
                    c *= 0.92 + 0.08 * n;
                    if (hash12(floor(vec2(uv.x * 4.0, uv.y * 6.0)) + block.xz * 3.1 + block.y) > 0.8) c = vec3(0.18, 0.16, 0.14);
                }
            } else {
                vec2 q = uv - 0.5;
                vec3 inner = (m == MAT_BIRCH_LOG) ? vec3(0.85, 0.75, 0.55) : vColor * 1.7;
                c = (max(abs(q.x), abs(q.y)) > 0.40) ? vColor * 0.85 : inner * (0.85 + 0.15 * sin(length(q) * 42.0));
            }
        }
        else if (m == MAT_LEAVES) {
            c *= 0.62 + 0.6 * hash13(floor(inside * 4.0) + N * 7.0);
            if (n > 0.9) c *= 0.7;
        }
        else if (m == MAT_PLANKS || (m == MAT_BOOKSHELF && !side)) {
            float along  = side ? uv.x : uv.y;
            float across = side ? uv.y : uv.x;
            float board  = floor(across * 4.0);
            c *= 0.82 + 0.25 * hash12(vec2(board, bseed));
            c *= 0.94 + 0.08 * hash12(vec2(floor(along * 16.0), board + block.y));
            if (fract(across * 4.0) < 0.08) c *= 0.65;
            if (fract(along + mod(board, 2.0) * 0.5) < 0.03) c *= 0.75;
        }
        else if (m == MAT_BRICK || m == MAT_STONE_BRICK) {
            bool  brick = m == MAT_BRICK;
            vec2  cells = brick ? vec2(2.0, 4.0) : vec2(1.0, 2.0);
            vec2  p = uv * cells;
            p.x += mod(floor(p.y), 2.0) * 0.5;
            vec2  f = fract(p), id = floor(p);
            bool  mortar = f.y < 0.0625 * cells.y || f.x < 0.0625 * cells.x;
            c *= 0.84 + 0.25 * hash12(id + block.xz * 1.3 + block.y);
            c *= 0.95 + 0.1 * n;
            if (mortar) c = brick ? vec3(0.72, 0.69, 0.64) * (0.9 + 0.1 * n) : vColor * 0.6;
            if (!brick && vColor.g > vColor.r + 0.03 && vnoise3(vPos * 1.6) > 0.55) c = mix(c, vec3(0.30, 0.48, 0.18), 0.7);
        }
        else if (m == MAT_COBBLE || m == MAT_MOSSY_COBBLE) {
            vec3 w = worley(uv * 3.0, bseed + N.x * 5.0 + N.z * 11.0);
            c *= 0.72 + 0.45 * w.z;
            c *= 0.92 + 0.12 * n;
            if (w.y < 0.10) c *= 0.5;
            if (m == MAT_MOSSY_COBBLE) {
                float moss = vnoise3(vPos * 1.7);
                c = mix(c, vec3(0.30, 0.48, 0.18) * (0.8 + 0.4 * n), smoothstep(0.48, 0.6, moss));
            }
        }
        else if (m == MAT_ORE) {
            vec3 w = worley(uv * 3.0, bseed + N.y * 7.0);
            c = vec3(0.55, 0.55, 0.56) * (0.82 + 0.22 * n);
            if (w.x < 0.24) { c = vColor * (0.8 + 0.4 * n); specular = 0.6; }
            else if (w.x < 0.30) c *= 0.7;
        }
        else if (m == MAT_ROOF) {
            vec2 p = uv * 4.0;
            p.x += mod(floor(p.y), 2.0) * 0.5;
            c *= 0.82 + 0.25 * hash12(floor(p) + block.xz + block.y);
            if (fract(p.y) < 0.18) c *= 0.62;
            if (fract(p.x) < 0.06) c *= 0.8;
        }
        else if (m == MAT_TERRACOTTA) { c *= 0.92 + 0.10 * n + 0.08 * (big - 0.5); }
        else if (m == MAT_GLASS) {
            if (edgeDist(uv) < 0.07) c = vec3(0.92, 0.96, 1.0) * 0.9;
            else {
                float glint = fract((uv.x + uv.y) * 2.2);
                if (glint > 0.12 && glint < 0.2 && uv.x < 0.7) c = vec3(0.95, 0.98, 1.0);
                else CUT;
            }
            specular = 0.6;
        }
        else if (m == MAT_LANTERN) {
            if (edgeDist(uv) < 0.16 || (side && abs(uv.x - 0.5) < 0.04)) c = vec3(0.22, 0.22, 0.25) * (0.8 + 0.3 * n);
            else { c = vColor * (0.85 + 0.3 * n); emissive = 1.0; }
        }
        else if (m == MAT_WOOL)     { c *= 0.9 + 0.12 * n; c *= 0.96 + 0.06 * step(0.5, fract((uv.x + uv.y) * 8.0)); }
        else if (m == MAT_HAY) {
            if (side) {
                c *= 0.78 + 0.34 * hash12(vec2(texel.x, block.x + block.z * 3.0));
                if ((uv.y > 0.2 && uv.y < 0.28) || (uv.y > 0.72 && uv.y < 0.8)) c *= 0.6;
            } else c *= 0.75 + 0.4 * n;
        }
        else if (m == MAT_PUMPKIN) {
            if (side) c *= 0.78 + 0.3 * abs(sin(uv.x * 3.14159 * 4.0));
            else { c *= 0.85 + 0.2 * n; if (length(uv - 0.5) < 0.1) c = vec3(0.35, 0.25, 0.1); }
        }
        else if (m == MAT_CACTUS) {
            c *= 0.78 + 0.3 * abs(sin(uv.x * 3.14159 * 3.0));
            if (side && n > 0.95) c = vec3(0.9, 0.9, 0.7);
            if (!side) c *= 0.9;
        }
        else if (m == MAT_MUSHROOM_CAP) {
            c *= 0.9 + 0.15 * n;
            if (worley(uv * 2.5, bseed).x < 0.2) c = vec3(0.95, 0.93, 0.9);
        }
        else if (m == MAT_BOOKSHELF) {
            float shelf = fract(uv.y * 2.0);
            if (shelf < 0.12 || uv.x < 0.06 || uv.x > 0.94) c = vColor * 0.85;
            else {
                float hb = hash12(vec2(floor(uv.x * 8.0), floor(uv.y * 2.0)) + block.xz);
                c = hb < 0.33 ? vec3(0.55, 0.15, 0.12) : (hb < 0.66 ? vec3(0.15, 0.3, 0.55) : vec3(0.2, 0.45, 0.2));
                if (shelf > 0.85) c *= 0.4;
            }
        }
        else if (m == MAT_FARMLAND) { c *= 0.8 + 0.3 * n; if (top && fract(uv.x * 4.0) < 0.2) c *= 0.65; }
        // ---- Plantas: siluetas recortadas ----
        else if (m == MAT_PLANT_GRASS) {
            float col = floor(uv.x * 12.0);
            float h = 0.35 + 0.6 * hash12(vec2(col, bseed));
            float taper = 1.0 - uv.y / h;
            if (uv.y > h || abs(fract(uv.x * 12.0) - 0.5) > 0.5 * taper + 0.08) CUT;
            c *= 0.55 + 0.6 * uv.y;
        }
        else if (m == MAT_PLANT_FERN) {
            float w = (1.0 - uv.y) * 0.5 * (0.55 + 0.45 * abs(sin(uv.y * 26.0)));
            if (abs(uv.x - 0.5) > w + 0.03 || uv.y > 0.9) CUT;
            c *= 0.6 + 0.5 * uv.y;
        }
        else if (m == MAT_PLANT_FLOWER) {
            vec2 q = uv - vec2(0.5, 0.62);
            float r = length(q), petal = 0.15 + 0.06 * cos(atan(q.y, q.x) * 5.0);
            if (r < 0.05)                                     c = vec3(0.98, 0.85, 0.2);
            else if (r < petal)                               c = vColor * (0.85 + 0.25 * (1.0 - r / petal));
            else if (abs(uv.x - 0.5) < 0.035 && uv.y < 0.6)   c = vec3(0.25, 0.55, 0.18);
            else if (segDist(uv, vec2(0.5, 0.15), vec2(0.7, 0.32)) < 0.045) c = vec3(0.3, 0.6, 0.2);
            else CUT;
        }
        else if (m == MAT_PLANT_MUSHROOM) {
            vec2 q = (uv - vec2(0.5, 0.32)) / vec2(0.3, 0.2);
            if (q.y >= 0.0 && length(q) < 1.0) {
                c = vColor;
                if (vColor.r > 0.7 && hash12(floor(uv * 10.0)) > 0.8) c = vec3(0.95);
            }
            else if (abs(uv.x - 0.5) < 0.07 && uv.y < 0.34) c = vec3(0.9, 0.86, 0.78);
            else CUT;
        }
        else if (m == MAT_PLANT_BUSH) {
            float d = segDist(uv, vec2(0.5, 0.0), vec2(0.5, 0.45));
            d = min(d, segDist(uv, vec2(0.5, 0.25), vec2(0.18, 0.62)));
            d = min(d, segDist(uv, vec2(0.5, 0.35), vec2(0.82, 0.70)));
            d = min(d, segDist(uv, vec2(0.5, 0.45), vec2(0.45, 0.80)));
            d = min(d, segDist(uv, vec2(0.30, 0.48), vec2(0.20, 0.40)));
            d = min(d, segDist(uv, vec2(0.70, 0.55), vec2(0.85, 0.50)));
            if (d > 0.025) CUT;
        }
        else if (m == MAT_PLANT_CROP) {
            if (abs(fract(uv.x * 5.0) - 0.5) > 0.12 || uv.y > 0.88) CUT;
            c = uv.y > 0.6 ? vColor * (0.9 + 0.2 * n) : vec3(0.55, 0.6, 0.25);
        }
        else if (m == MAT_PLANT_CANE) {
            if (abs(fract(uv.x * 3.0) - 0.5) > 0.18) CUT;
            c *= 0.85 + 0.2 * n;
            if (fract(uv.y * 3.0) < 0.06) c *= 0.7;
        }

        // ---- Iluminación ----
        bool  plant = m >= MAT_PLANT_GRASS && m <= MAT_PLANT_CANE;
        float ndl   = plant ? 0.7 * smoothstep(-0.1, 0.3, lightDir.y) : max(dot(N, lightDir), 0.0);
        if (m == MAT_LEAVES) ndl = max(ndl, 0.3 * smoothstep(-0.1, 0.3, lightDir.y));   // Translucidez
        float face  = plant ? 0.9 : (N.y > 0.5 ? 1.0 : (N.y < -0.5 ? 0.55 : (abs(N.x) > 0.5 ? 0.82 : 0.70)));

        vec3 light = ambientColor * face * vAO * 0.85 + lightColor * ndl * 0.75 * mix(0.55, 1.0, vAO);

        // Farolillos cercanos: luz cálida que se nota sobre todo de noche
        vec3 lamp = vec3(0.0);
        for (int i = 0; i < numLights; i++) {
            vec3  L   = pointLights[i] - vPos;
            float d   = length(L);
            float att = clamp(1.0 - d / 11.0, 0.0, 1.0);
            float dir = plant ? 1.0 : max(dot(N, L / max(d, 0.001)), 0.0) * 0.7 + 0.3;
            lamp += att * att * dir;
        }
        light += vec3(1.0, 0.70, 0.38) * lamp * mix(0.25, 1.3, nightFactor) * vAO;
        vec3 col   = c * light;

        if (specular > 0.0) {
            vec3 V = normalize(viewPos - vPos);
            vec3 H = normalize(lightDir + V);
            col += lightColor * pow(max(dot(N, H), 0.0), 48.0) * specular * 0.5;
        }
        col = mix(col, c * 1.3, emissive);

        // ---- Niebla (tinte cálido hacia el sol) ----
        float dist = length(vPos - viewPos);
        float fog  = smoothstep(fogStart, fogEnd, dist);
        vec3  rayDir = normalize(vPos - viewPos);
        float sunAmt = pow(max(dot(rayDir, normalize(sunDir)), 0.0), 8.0) * (1.0 - nightFactor);
        vec3  fcol = mix(fogColor, lightColor, sunAmt * 0.35);
        col = mix(col, fcol, fog);

        float gray = dot(col, vec3(0.299, 0.587, 0.114));
        col = mix(vec3(gray), col, 1.08);
        FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
    }
    );

// ============ AGUA ============

const char* WATER_VS =
    GLSL(
    layout(location = 0) in vec3 aPos;
    layout(location = 1) in vec3 aNormal;
    layout(location = 2) in vec3 aColor;
    out vec3 vPos;
    out vec3 vNormal;
    out float vDepth;
    uniform mat4 projection;
    uniform mat4 view;
    uniform float time;
    void main() {
        vec3 p = aPos;
        if (aNormal.y > 0.5) {
            p.y += sin(p.x * 0.8 + time * 1.5) * 0.05
                 + sin(p.z * 0.6 + time * 1.2) * 0.04
                 + sin((p.x + p.z) * 0.5 + time * 0.8) * 0.03 - 0.04;
        }
        vPos = p;
        vNormal = aNormal;
        vDepth = aColor.r * 16.0;
        gl_Position = projection * view * vec4(p, 1.0);
    }
    );

const char* WATER_FS =
    NOISE_FUNCS
    GLSL(
    in vec3 vPos;
    in vec3 vNormal;
    in float vDepth;
    out vec4 FragColor;
    uniform vec3 lightDir;
    uniform vec3 sunDir;
    uniform vec3 lightColor;
    uniform vec3 skyColor;
    uniform vec3 fogColor;
    uniform vec3 viewPos;
    uniform float time;
    uniform float nightFactor;
    uniform float fogStart;
    uniform float fogEnd;
    void main() {
        vec3 N = normalize(vNormal);
        vec3 V = normalize(viewPos - vPos);
        if (N.y > 0.5) {
            vec2 p = vPos.xz;
            float nx = vnoise2(p * 1.5 + time * 0.5) - vnoise2(p * 1.5 + vec2(0.4, 0.0) + time * 0.5);
            float nz = vnoise2(p.yx * 1.7 - time * 0.4) - vnoise2(p.yx * 1.7 + vec2(0.4, 0.0) - time * 0.4);
            N = normalize(vec3(nx * 0.6, 1.0, nz * 0.6));
        }
        float depthF   = clamp(vDepth / 7.0, 0.0, 1.0);
        vec3  shallow  = vec3(0.10, 0.55, 0.62);
        vec3  deep     = vec3(0.02, 0.14, 0.32);
        vec3  water    = mix(shallow, deep, depthF) * (0.35 + 0.65 * max(lightColor, vec3(0.2)));
        float fresnel  = mix(0.08, 0.85, pow(1.0 - max(dot(V, N), 0.0), 4.0));
        vec3  R        = reflect(-V, N);
        vec3  reflectC = mix(fogColor, skyColor, clamp(R.y * 2.0, 0.0, 1.0));
        vec3  H        = normalize(lightDir + V);
        vec3  spec     = lightColor * pow(max(dot(N, H), 0.0), 120.0) * 1.2;
        float caustic  = vnoise2(vPos.xz * 3.0 + time * vec2(0.5, 0.3)) * vnoise2(vPos.xz * 2.0 - time * vec2(0.4, 0.6));
        water += caustic * 0.25 * lightColor * (1.0 - depthF);

        vec3 col = mix(water, reflectC, fresnel) + spec;
        if (vDepth < 1.5) col = mix(col, vec3(0.85, 0.92, 0.95), 0.25 * vnoise2(vPos.xz * 4.0 + time * 0.3));

        float dist = length(vPos - viewPos);
        float fog  = smoothstep(fogStart, fogEnd, dist);
        col = mix(col, fogColor, fog);
        float alpha = mix(0.55, 0.88, depthF);
        alpha = mix(alpha, 0.95, fresnel * 0.5);
        FragColor = vec4(col, mix(alpha, 1.0, fog));
    }
    );

// ============ CIELO ============

const char* SKY_VS =
    GLSL(
    layout(location = 0) in vec3 aPos;
    out vec3 vDir;
    uniform mat4 projection;
    uniform mat4 view;
    void main() {
        vDir = aPos;
        vec4 pos = projection * mat4(mat3(view)) * vec4(aPos, 1.0);
        gl_Position = pos.xyww;
    }
    );

const char* SKY_FS =
    NOISE_FUNCS
    GLSL(
    in vec3 vDir;
    out vec4 FragColor;
    uniform vec3  sunDir;
    uniform vec3  skyColorTop;
    uniform vec3  skyColorBottom;
    uniform vec3  lightColor;
    uniform float nightFactor;
    uniform float time;
    uniform float paintedClouds;   // 1 = nubes pintadas en la cúpula (modo FLAT)
    uniform float cirrus;          // 1 = cirros altos
    uniform float coverage;        // 0..1 nubosidad

    void main() {
        vec3 dir  = normalize(vDir);
        vec3 sunN = normalize(sunDir);
        float t   = clamp(dir.y * 0.5 + 0.5, 0.0, 1.0);
        vec3 sky  = mix(skyColorBottom, skyColorTop, smoothstep(0.5, 0.72, t));

        // ---- Sol ----
        float sd      = distance(dir, sunN);
        float sunVis  = smoothstep(-0.12, 0.04, sunN.y);
        float disc    = smoothstep(0.055, 0.035, sd);
        float corona  = smoothstep(0.25, 0.04, sd) * 0.7;
        float halo    = smoothstep(0.6, 0.0, sd) * 0.4;
        float horizonGlow = pow(max(dot(normalize(dir.xz + 1e-4), normalize(sunN.xz + 1e-4)), 0.0), 6.0) *
                            pow(1.0 - abs(dir.y), 8.0) * smoothstep(0.5, 0.0, abs(sunN.y));
        sky += (halo + horizonGlow * 0.8) * vec3(1.0, 0.62, 0.30) * sunVis;
        sky += corona * vec3(1.0, 0.88, 0.60) * sunVis;
        sky  = mix(sky, vec3(1.0, 0.98, 0.9) * 2.0, disc * sunVis);

        // ---- Luna ----
        vec3  moonN = -sunN;
        float md    = distance(dir, moonN);
        float moonVis = smoothstep(-0.12, 0.04, moonN.y);
        sky += smoothstep(0.5, 0.0, md) * 0.25 * vec3(0.7, 0.8, 1.0) * moonVis;
        float moon = smoothstep(0.045, 0.035, md);
        float crater = vnoise2(dir.xz * 90.0) * 0.25;
        sky = mix(sky, vec3(0.92, 0.94, 1.0) * (1.25 - crater), moon * moonVis);

        // ---- Estrellas ----
        if (dir.y > 0.0) {
            vec2  suv = dir.xz / (dir.y + 0.3) * 70.0;
            float sh  = hash12(floor(suv));
            float tw  = sin(time * 2.5 + sh * 80.0) * 0.3 + 0.7;
            float star = step(0.985, sh) * (sh - 0.985) * 66.0 * tw;
            sky += vec3(star) * nightFactor * smoothstep(0.0, 0.15, dir.y) * (1.0 - moon);
        }

        // ---- Nubes en la cúpula ----
        if (dir.y > 0.0) {
            vec2 uv = dir.xz / (dir.y + 0.08);
            float fade = smoothstep(0.0, 0.12, dir.y);
            vec3 dayC   = mix(vec3(1.0), lightColor, 0.5);
            vec3 nightC = vec3(0.16, 0.18, 0.28);
            vec3 cloudC = mix(dayC, nightC, nightFactor);
            cloudC = mix(cloudC, vec3(1.0, 0.7, 0.45), horizonGlow * (1.0 - nightFactor));

            if (cirrus > 0.5) {
                // Cirros: vetas finas y alargadas muy altas
                vec2 cu = uv * vec2(0.35, 1.6) + vec2(time * 0.006, 0.0);
                float ci = fbm2(cu * 1.4 + fbm2(cu * 0.6) * 1.5);
                float streak = smoothstep(0.55, 0.85, ci) * smoothstep(0.1, 0.5, coverage + 0.3);
                sky = mix(sky, cloudC, streak * 0.45 * fade);
            }
            if (paintedClouds > 0.5) {
                vec2 cu = uv * 0.6 + vec2(time * 0.01, time * 0.004);
                float cl = fbm2(cu) * 0.6 + fbm2(cu * 2.1 + 5.3) * 0.4;
                float dens = smoothstep(0.62 - coverage * 0.3, 0.80 - coverage * 0.3, cl);
                float shade = 1.0 - smoothstep(0.5, 0.9, fbm2(cu * 2.1 + 5.3 + 0.08)) * 0.35;
                sky = mix(sky, cloudC * shade, dens * 0.9 * fade);
            }
        }

        // ---- Bruma del horizonte y suelo ----
        float h = pow(1.0 - abs(dir.y), 8.0);
        sky = mix(sky, skyColorBottom, h * 0.4);
        if (dir.y < 0.0) sky = mix(sky, skyColorBottom * 0.85, smoothstep(0.0, -0.2, dir.y));
        FragColor = vec4(sky, 1.0);
    }
    );

// ============ NUBES VOLUMÉTRICAS ============

const char* CLOUD_VS =
    GLSL(
    layout(location = 0) in vec3 aPos;
    layout(location = 1) in vec3 aNormal;
    out vec3 vPos;
    out vec3 vNormal;
    uniform mat4 projection;
    uniform mat4 view;
    uniform vec3 offset;
    void main() {
        vec3 p = aPos + offset;
        vPos = p;
        vNormal = aNormal;
        gl_Position = projection * view * vec4(p, 1.0);
    }
    );

const char* CLOUD_FS =
    GLSL(
    in vec3 vPos;
    in vec3 vNormal;
    out vec4 FragColor;
    uniform vec3  lightColor;
    uniform vec3  ambientColor;
    uniform vec3  fogColor;
    uniform vec3  sunDir;
    uniform vec3  viewPos;
    uniform float nightFactor;
    uniform float alpha;
    uniform float fadeRadius;
    void main() {
        vec3  N = vNormal;
        float shade = N.y > 0.5 ? 1.0 : (N.y < -0.5 ? 0.62 : (abs(N.x) > 0.5 ? 0.84 : 0.76));
        vec3  base  = mix(vec3(1.0), lightColor, 0.55) * 0.82 + ambientColor * 0.3;
        vec3  col   = base * shade;
        float sunFacing = max(dot(N, normalize(sunDir)), 0.0);
        col += lightColor * sunFacing * 0.18 * (1.0 - nightFactor);
        col  = mix(col, vec3(0.16, 0.18, 0.28) * shade, nightFactor * 0.85);

        float d    = length(vPos.xz - viewPos.xz);
        float fade = 1.0 - smoothstep(fadeRadius * 0.55, fadeRadius, d);
        col = mix(fogColor, col, mix(0.35, 1.0, fade));
        FragColor = vec4(col, alpha * fade);
    }
    );

// ============ INTERFAZ ============

const char* UI_VS =
    GLSL(
    layout(location = 0) in vec2 aPos;
    layout(location = 1) in vec4 aColor;
    out vec4 vColor;
    uniform vec2 screen;
    void main() {
        vec2 p = aPos / screen * 2.0 - 1.0;
        gl_Position = vec4(p.x, -p.y, 0.0, 1.0);
        vColor = aColor;
    }
    );

const char* UI_FS =
    GLSL(
    in vec4 vColor;
    out vec4 FragColor;
    void main() { FragColor = vColor; }
    );
