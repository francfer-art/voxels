#include "../include/types.h"
#include "../include/blocks.h"
#include <stdio.h>

const BlockInfo BLOCKS[BLOCK_COUNT] = {
#define X(name, r, g, b, shape, mat, flags) \
    [BLOCK_##name] = { #name, { r, g, b }, SHAPE_##shape, MAT_##mat, (flags) },
    BLOCK_LIST(X)
#undef X
};

_Static_assert(BLOCK_COUNT <= 256, "Los bloques se guardan en uint8_t");

const char* materialShaderDefines(void) {
    static char buf[2048];
    if (buf[0]) return buf;

    int len = 0;
#define X(name) len += snprintf(buf + len, sizeof(buf) - (size_t)len, "#define MAT_" #name " %d\n", (int)MAT_##name);
    MATERIAL_LIST(X)
#undef X
    snprintf(buf + len, sizeof(buf) - (size_t)len, "#define MAX_POINT_LIGHTS %d\n", MAX_POINT_LIGHTS);
    return buf;
}
