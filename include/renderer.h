#pragma once
#include "types.h"

// Compiles a program from GLSL bodies (prepends #version and the material
// #defines). Exits with a clear message on errors.
GLuint createProgram(const char* vertexSrc, const char* fragmentSrc);

void setUniform1f(GLuint program, const char* name, float v);
void setUniform2f(GLuint program, const char* name, float x, float y);
void setUniform3f(GLuint program, const char* name, Vec3 v);
void setUniformMat4(GLuint program, const char* name, const Mat4* m);

void initRenderer(void);
void shutdownRenderer(void);

// Draws the world into the bound framebuffer (width x height)
void renderWorld(int width, int height);

// Reads the bound framebuffer and saves it as PNG
bool saveScreenshot(const char* path, int width, int height);
