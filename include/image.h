#pragma once
#include <stdbool.h>
#include <stdint.h>

// Guarda una imagen RGB de 8 bits como PNG. Con flipY invierte las filas
// (útil para glReadPixels, que devuelve la imagen boca abajo).
bool writePNG(const char* path, int width, int height, const uint8_t* rgb, bool flipY);
