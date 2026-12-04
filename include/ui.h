#pragma once
#include "types.h"

void initUI(void);
void shutdownUI(void);

// Draws the HUD and/or menu over the current framebuffer (size in pixels),
// laid out in window coordinates (points)
void renderUI(int fbWidth, int fbHeight);

// Menu
int  menuOptionCount(void);
void executeMenuOption(void);
void menuHover(double x, double y);   // Window coordinates
bool menuClick(double x, double y);   // true if an option was clicked

void setFps(int fps);
