#pragma once
#include "types.h"

// Nubes volumétricas de vóxeles en dos capas:
//   - Cúmulos bajos: bloques gruesos que forman torres según la densidad
//   - Estratos altos: lámina fina, más rápida y translúcida
// La nubosidad (coverage) cambia lentamente con el tiempo.

void  initClouds(void);
void  updateClouds(float deltaTime);
void  renderClouds(const Mat4* projection, const Mat4* view);
void  freeClouds(void);
float cloudCoverage(void);
void  setCloudCoverage(float coverage);   // Fija la nubosidad (p. ej. para capturas)
