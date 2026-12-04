#pragma once
#include "types.h"

// Compila un programa a partir de los cuerpos GLSL (añade #version y los
// #define de materiales). Aborta con un mensaje claro si hay errores.
GLuint createProgram(const char* vertexSrc, const char* fragmentSrc);

void setUniform1f(GLuint program, const char* name, float v);
void setUniform2f(GLuint program, const char* name, float x, float y);
void setUniform3f(GLuint program, const char* name, Vec3 v);
void setUniformMat4(GLuint program, const char* name, const Mat4* m);

void initRenderer(void);
void shutdownRenderer(void);

// Dibuja el mundo en el framebuffer enlazado (de tamaño width x height)
void renderWorld(int width, int height);

// Lee el framebuffer enlazado y lo guarda como PNG
bool saveScreenshot(const char* path, int width, int height);
