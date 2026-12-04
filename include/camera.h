#pragma once
#include "types.h"

extern bool screenshotRequested;   // F2: guardar captura en el próximo frame

void initCamera(float x, float y, float z);
void updateCamera(void);

// Colisiones (caja del jugador contra bloques sólidos)
bool checkCollision(float x, float y, float z);

// Sube la cámara hasta que no esté dentro de bloques sólidos (spawn, capturas)
void liftCameraOutOfBlocks(void);

// Orienta la cámara para mirar a un punto
void lookAtPoint(float x, float y, float z);

void processInput(float deltaTime);

// Captura el ratón para mirar (escritorio: cursor oculto; web: pointer lock)
void setMouseCaptured(bool captured);

#ifdef __EMSCRIPTEN__
// Callbacks del navegador: movimiento con pointer lock y pérdida del bloqueo
void initWebInput(void);
#endif

// Callbacks GLFW
void keyCallback(GLFWwindow* w, int key, int scancode, int action, int mods);
void mouseCallback(GLFWwindow* w, double xpos, double ypos);
void mouseButtonCallback(GLFWwindow* w, int button, int action, int mods);
void framebufferSizeCallback(GLFWwindow* w, int width, int height);
void windowSizeCallback(GLFWwindow* w, int width, int height);
