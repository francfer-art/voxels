#pragma once
#include "types.h"

void initUI(void);
void shutdownUI(void);

// Dibuja HUD y/o menú sobre el framebuffer actual (tamaño en píxeles),
// usando coordenadas de ventana (puntos) para el diseño
void renderUI(int fbWidth, int fbHeight);

// Menú
int  menuOptionCount(void);
void executeMenuOption(void);
void menuHover(double x, double y);   // Coordenadas de ventana
bool menuClick(double x, double y);   // true si se pulsó una opción

void setFps(int fps);
