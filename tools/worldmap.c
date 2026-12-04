// Herramienta: genera un mapa cenital de biomas y estructuras sin abrir ventana.
//
//   ./worldmap --seed 1234 --size 2048 --scale 2 --out mapa.png
//
// Imprime además la lista de estructuras (útil para buscar sitios que visitar).

#include "../include/types.h"
#include "../include/terrain.h"
#include "../include/worldgen.h"
#include "../include/image.h"

unsigned int seed = 1;

int main(int argc, char** argv) {
    int size = 2048, scale = 2, cx = 0, cz = 0;
    bool stats = false;
    const char* out = "worldmap.png";
    for (int i = 1; i < argc; i++) {
        if      (!strcmp(argv[i], "--seed")   && i + 1 < argc) seed  = (unsigned)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--size")   && i + 1 < argc) size  = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--scale")  && i + 1 < argc) scale = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--center")&& i + 2 < argc) { cx = atoi(argv[++i]); cz = atoi(argv[++i]); }
        else if (!strcmp(argv[i], "--out")    && i + 1 < argc) out   = argv[++i];
        else if (!strcmp(argv[i], "--stats"))                  stats = true;
        else { fprintf(stderr, "Uso: %s [--seed N] [--size BLOQUES] [--scale B/PX] [--center X Z] [--out F] [--stats]\n", argv[0]); return 1; }
    }

    int px = size / scale;
    int x0 = cx - size / 2, z0 = cz - size / 2;
    uint8_t* img = malloc((size_t)px * px * 3);
    int* hmap = malloc(sizeof(int) * (size_t)px * px);
    int biomeCount[BIOME_COUNT] = {0};

    for (int j = 0; j < px; j++)
        for (int i = 0; i < px; i++) {
            Column c = sampleColumn(x0 + i * scale, z0 + j * scale);
            hmap[j * px + i] = c.height;
            biomeCount[c.biome]++;
        }

    for (int j = 0; j < px; j++)
        for (int i = 0; i < px; i++) {
            int wx = x0 + i * scale, wz = z0 + j * scale;
            int h  = hmap[j * px + i];
            float col[3];
            biomeMapColor(biomeAt(wx, wz), col);

            if (h < SEA_LEVEL) {
                float depth = clampf((float)(SEA_LEVEL - h) / 16.0f, 0.0f, 1.0f);
                for (int k = 0; k < 3; k++) col[k] *= 1.0f - depth * 0.45f;
            } else {
                // Sombreado de relieve (luz desde el noroeste)
                int hl = hmap[j * px + (i > 0 ? i - 1 : i)];
                int hu = hmap[(j > 0 ? j - 1 : j) * px + i];
                float shade = 1.0f + (float)((h - hl) + (h - hu)) * 0.06f / (float)scale;
                shade *= 0.85f + 0.3f * clampf((float)(h - SEA_LEVEL) / 60.0f, 0.0f, 1.0f);
                if (h >= SEA_LEVEL + 46) { col[0] = col[1] = col[2] = 0.95f; }
                for (int k = 0; k < 3; k++) col[k] *= shade;
            }
            uint8_t* p = &img[((size_t)j * px + i) * 3];
            for (int k = 0; k < 3; k++) p[k] = (uint8_t)(clampf(col[k], 0.0f, 1.0f) * 255.0f);
        }

    // Estructuras: cuadrado blanco con borde negro
    Structure list[512];
    int n = findStructures(x0, z0, x0 + size, z0 + size, list, 512);
    for (int s = 0; s < n; s++) {
        int mx = (list[s].x - x0) / scale, mz = (list[s].z - z0) / scale;
        for (int dy = -4; dy <= 4; dy++)
            for (int dx = -4; dx <= 4; dx++) {
                int x = mx + dx, y = mz + dy;
                if (x < 0 || y < 0 || x >= px || y >= px) continue;
                bool border = abs(dx) == 4 || abs(dy) == 4;
                uint8_t v = border ? 0 : 255;
                uint8_t* p = &img[((size_t)y * px + x) * 3];
                p[0] = p[1] = p[2] = v;
            }
        printf("%-14s x=%6d y=%3d z=%6d  (%s)\n", structureName(list[s].type),
               list[s].x, list[s].y, list[s].z, biomeName(biomeAt(list[s].x, list[s].z)));
    }

    if (stats) {
        printf("\nBiomas (%% del área):\n");
        for (int b = 0; b < BIOME_COUNT; b++)
            printf("  %-14s %5.1f%%\n", biomeName((BiomeType)b), 100.0f * biomeCount[b] / (float)(px * px));
    }

    bool ok = writePNG(out, px, px, img, false);
    printf("%s %s (%dx%d px, %d estructuras)\n", ok ? "Guardado" : "ERROR al guardar", out, px, px, n);
    free(img); free(hmap);
    return ok ? 0 : 1;
}
