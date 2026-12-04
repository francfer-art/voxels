#pragma once
#include <stdbool.h>
#include <stdint.h>

// Saves an 8-bit RGB image as PNG. flipY reverses the rows
// (useful for glReadPixels, which returns the image upside down).
bool writePNG(const char* path, int width, int height, const uint8_t* rgb, bool flipY);
