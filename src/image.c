#include "../include/image.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

static void put32(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);  p[3] = (uint8_t)v;
}

static bool writeChunk(FILE* f, const char* type, const uint8_t* data, uint32_t len) {
    uint8_t hdr[8];
    put32(hdr, len);
    memcpy(hdr + 4, type, 4);
    uLong crc = crc32(0L, (const Bytef*)type, 4);
    if (len) crc = crc32(crc, data, len);
    uint8_t crcBuf[4];
    put32(crcBuf, (uint32_t)crc);
    return fwrite(hdr, 1, 8, f) == 8 &&
           (len == 0 || fwrite(data, 1, len, f) == len) &&
           fwrite(crcBuf, 1, 4, f) == 4;
}

bool writePNG(const char* path, int width, int height, const uint8_t* rgb, bool flipY) {
    size_t stride  = (size_t)width * 3;
    size_t rawSize = (stride + 1) * (size_t)height;
    uint8_t* raw = malloc(rawSize);
    if (!raw) return false;

    for (int y = 0; y < height; y++) {
        int src = flipY ? height - 1 - y : y;
        raw[(stride + 1) * (size_t)y] = 0;   // "None" filter
        memcpy(raw + (stride + 1) * (size_t)y + 1, rgb + stride * (size_t)src, stride);
    }

    uLongf zSize = compressBound((uLong)rawSize);
    uint8_t* z = malloc(zSize);
    if (!z || compress2(z, &zSize, raw, (uLong)rawSize, 6) != Z_OK) {
        free(raw); free(z);
        return false;
    }
    free(raw);

    FILE* f = fopen(path, "wb");
    if (!f) { free(z); return false; }

    static const uint8_t SIG[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    uint8_t ihdr[13];
    put32(ihdr, (uint32_t)width);
    put32(ihdr + 4, (uint32_t)height);
    ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;   // 8 bits, RGB

    bool ok = fwrite(SIG, 1, 8, f) == 8 &&
              writeChunk(f, "IHDR", ihdr, 13) &&
              writeChunk(f, "IDAT", z, (uint32_t)zSize) &&
              writeChunk(f, "IEND", NULL, 0);
    fclose(f);
    free(z);
    return ok;
}
