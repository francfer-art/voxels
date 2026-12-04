#pragma once
#include "types.h"

// Matrices
Mat4 mat4Identity(void);
Mat4 mat4Perspective(float fov, float aspect, float nearP, float farP);
Mat4 mat4LookAt(Vec3 eye, Vec3 center, Vec3 up);
Mat4 mat4Mul(const Mat4* a, const Mat4* b);

// Ciclo día/noche: actualiza sol, colores del cielo, luz y niebla
void updateDayNightCycle(float deltaTime);
void setTimeOfDay(float t);
