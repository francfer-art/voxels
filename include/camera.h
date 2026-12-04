#pragma once
#include "types.h"

extern bool screenshotRequested;   // F2: save a screenshot on the next frame

void initCamera(float x, float y, float z);
void updateCamera(void);

// Collisions (player box against solid blocks)
bool checkCollision(float x, float y, float z);

// Moves the camera up until it is out of solid blocks (spawn, screenshots)
void liftCameraOutOfBlocks(void);

// Points the camera at a position
void lookAtPoint(float x, float y, float z);

void processInput(float deltaTime);

// Captures the mouse for looking around (desktop: hidden cursor; web: pointer lock)
void setMouseCaptured(bool captured);

#ifdef __EMSCRIPTEN__
// Browser callbacks: pointer-lock movement and losing the lock
void initWebInput(void);
#endif

// GLFW callbacks
void keyCallback(GLFWwindow* w, int key, int scancode, int action, int mods);
void mouseCallback(GLFWwindow* w, double xpos, double ypos);
void mouseButtonCallback(GLFWwindow* w, int button, int action, int mods);
void framebufferSizeCallback(GLFWwindow* w, int width, int height);
void windowSizeCallback(GLFWwindow* w, int width, int height);
