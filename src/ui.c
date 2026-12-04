#include "../include/types.h"
#include "../include/ui.h"
#include "../include/world.h"
#include "../include/terrain.h"
#include "../include/clouds.h"
#include "../include/lighting.h"
#include "../include/renderer.h"
#include "../include/shaders.h"
#include "../include/noise.h"
#include "../include/camera.h"

// ============ ESTADO ============
int  menuSelection  = 0;
bool inSettingsMenu = false;
bool showHud        = true;

static GLuint program = 0, vao = 0, vbo = 0;
static int    currentFps = 0;

void setFps(int fps) { currentFps = fps; }

enum { MAIN_CONTINUE, MAIN_SETTINGS, MAIN_EXIT, MAIN_COUNT };
enum { SET_COLLISIONS, SET_DAY_LENGTH, SET_RENDER_DIST, SET_CLOUDS, SET_RESET_TIME, SET_NEW_SEED, SET_BACK, SET_COUNT };

static const char* MAIN_OPTIONS[MAIN_COUNT]    = { "Continuar", "Ajustes", "Salir" };
static const char* SETTINGS_OPTIONS[SET_COUNT] = { "Colisiones", "Duracion del dia", "Distancia", "Nubes",
                                                   "Reiniciar hora", "Nueva semilla", "Volver" };
static const char* CLOUD_NAMES[CLOUD_MODE_COUNT] = { "VOXEL", "PLANAS", "NO" };

int menuOptionCount(void) { return inSettingsMenu ? SET_COUNT : MAIN_COUNT; }

// ============ GEOMETRÍA 2D ============

typedef struct { float x, y, r, g, b, a; } UIVertex;

static UIVertex* verts = NULL;
static int       vcount = 0, vcap = 0;

static void quad(float x, float y, float w, float h, float r, float g, float b, float a) {
    if (vcount + 6 > vcap) {
        vcap = vcap ? vcap * 2 : 8192;
        verts = realloc(verts, (size_t)vcap * sizeof(UIVertex));
    }
    UIVertex v[4] = { {x, y, r, g, b, a}, {x + w, y, r, g, b, a}, {x + w, y + h, r, g, b, a}, {x, y + h, r, g, b, a} };
    static const int IDX[6] = {0, 1, 2, 0, 2, 3};
    for (int i = 0; i < 6; i++) verts[vcount++] = v[IDX[i]];
}

// Fuente bitmap 5x7
static const unsigned char FONT[128][7] = {
    [' '] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    ['A'] = {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, ['B'] = {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E},
    ['C'] = {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, ['D'] = {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E},
    ['E'] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, ['F'] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10},
    ['G'] = {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, ['H'] = {0x11,0x11,0x11,0x1F,0x11,0x11,0x11},
    ['I'] = {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, ['J'] = {0x07,0x02,0x02,0x02,0x02,0x12,0x0C},
    ['K'] = {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, ['L'] = {0x10,0x10,0x10,0x10,0x10,0x10,0x1F},
    ['M'] = {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, ['N'] = {0x11,0x19,0x15,0x13,0x11,0x11,0x11},
    ['O'] = {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, ['P'] = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},
    ['Q'] = {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, ['R'] = {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11},
    ['S'] = {0x0E,0x11,0x10,0x0E,0x01,0x11,0x0E}, ['T'] = {0x1F,0x04,0x04,0x04,0x04,0x04,0x04},
    ['U'] = {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, ['V'] = {0x11,0x11,0x11,0x11,0x0A,0x0A,0x04},
    ['W'] = {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, ['X'] = {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},
    ['Y'] = {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, ['Z'] = {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F},
    ['0'] = {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, ['1'] = {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},
    ['2'] = {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}, ['3'] = {0x0E,0x11,0x01,0x06,0x01,0x11,0x0E},
    ['4'] = {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, ['5'] = {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
    ['6'] = {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, ['7'] = {0x1F,0x01,0x02,0x04,0x08,0x08,0x08},
    ['8'] = {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, ['9'] = {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
    [':'] = {0x00,0x04,0x04,0x00,0x04,0x04,0x00}, ['/'] = {0x01,0x02,0x02,0x04,0x08,0x08,0x10},
    ['<'] = {0x02,0x04,0x08,0x10,0x08,0x04,0x02}, ['>'] = {0x08,0x04,0x02,0x01,0x02,0x04,0x08},
    ['-'] = {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}, ['('] = {0x02,0x04,0x08,0x08,0x08,0x04,0x02},
    [')'] = {0x08,0x04,0x02,0x02,0x02,0x04,0x08}, ['.'] = {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C},
    [','] = {0x00,0x00,0x00,0x00,0x0C,0x04,0x08}, ['%'] = {0x18,0x19,0x02,0x04,0x08,0x13,0x03},
    ['+'] = {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}, ['='] = {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00},
    ['!'] = {0x04,0x04,0x04,0x04,0x04,0x00,0x04}, ['?'] = {0x0E,0x11,0x01,0x02,0x04,0x00,0x04},
    ['|'] = {0x04,0x04,0x04,0x04,0x04,0x04,0x04}, ['\''] = {0x04,0x04,0x08,0x00,0x00,0x00,0x00},
};

static float textWidth(const char* s, float px) { return (float)strlen(s) * px * 6.0f - px; }

static void text(float x, float y, float px, const char* s, float r, float g, float b, float a) {
    for (; *s; s++, x += px * 6.0f) {
        unsigned char ch = (unsigned char)*s;
        if (ch >= 'a' && ch <= 'z') ch = (unsigned char)(ch - 'a' + 'A');
        if (ch > 127) continue;
        for (int row = 0; row < 7; row++)
            for (int col = 0; col < 5; col++)
                if (FONT[ch][row] & (0x10 >> col))
                    quad(x + col * px, y + row * px, px, px, r, g, b, a);
    }
}

static void textShadow(float x, float y, float px, const char* s, float r, float g, float b) {
    text(x + px * 0.6f, y + px * 0.6f, px, s, 0, 0, 0, 0.6f);
    text(x, y, px, s, r, g, b, 1.0f);
}

// ============ DISEÑO DEL MENÚ ============

typedef struct { float x, y, w, h; } Rect;

#define MENU_W        460.0f
#define MENU_TITLE_H  70.0f
#define MENU_OPT_H    46.0f
#define MENU_GAP      10.0f
#define MENU_FOOTER   36.0f

static Rect panelRect(void) {
    int n = menuOptionCount();
    float h = MENU_TITLE_H + n * (MENU_OPT_H + MENU_GAP) + MENU_GAP + MENU_FOOTER;
    return (Rect){ (windowWidth - MENU_W) * 0.5f, (windowHeight - h) * 0.5f, MENU_W, h };
}

static Rect optionRect(int i) {
    Rect p = panelRect();
    return (Rect){ p.x + 16.0f, p.y + MENU_TITLE_H + MENU_GAP + i * (MENU_OPT_H + MENU_GAP), p.w - 32.0f, MENU_OPT_H };
}

static int optionAt(double x, double y) {
    for (int i = 0; i < menuOptionCount(); i++) {
        Rect r = optionRect(i);
        if (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h) return i;
    }
    return -1;
}

void menuHover(double x, double y) {
    int i = optionAt(x, y);
    if (i >= 0) menuSelection = i;
}

bool menuClick(double x, double y) {
    int i = optionAt(x, y);
    if (i < 0) return false;
    menuSelection = i;
    executeMenuOption();
    return true;
}

static const char* settingValue(int option, char* buf, size_t size) {
    switch (option) {
        case SET_COLLISIONS:  return collisionsEnabled ? "SI" : "NO";
        case SET_DAY_LENGTH:  snprintf(buf, size, "%dS", (int)(fastDayNight ? FAST_DAY_DURATION : DAY_DURATION)); return buf;
        case SET_RENDER_DIST: snprintf(buf, size, "%d", currentRenderDistance); return buf;
        case SET_CLOUDS:      return CLOUD_NAMES[cloudMode];
        default:              return NULL;
    }
}

static void buildMenu(void) {
    quad(0, 0, (float)windowWidth, (float)windowHeight, 0.0f, 0.0f, 0.04f, 0.55f);

    Rect p = panelRect();
    float b = 3.0f;
    quad(p.x - b, p.y - b, p.w + 2 * b, p.h + 2 * b, 0.45f, 0.65f, 0.85f, 1.0f);
    quad(p.x, p.y, p.w, p.h, 0.10f, 0.11f, 0.16f, 0.96f);
    quad(p.x, p.y, p.w, MENU_TITLE_H, inSettingsMenu ? 0.20f : 0.18f, inSettingsMenu ? 0.32f : 0.24f,
         inSettingsMenu ? 0.24f : 0.40f, 1.0f);

    const char* title = inSettingsMenu ? "AJUSTES" : "VOXEL WORLD";
    textShadow(p.x + (p.w - textWidth(title, 5.0f)) * 0.5f, p.y + (MENU_TITLE_H - 35.0f) * 0.5f, 5.0f, title, 1, 1, 1);

    const char** opts = inSettingsMenu ? SETTINGS_OPTIONS : MAIN_OPTIONS;
    for (int i = 0; i < menuOptionCount(); i++) {
        Rect r = optionRect(i);
        bool sel = i == menuSelection;
        quad(r.x, r.y, r.w, r.h, sel ? 0.28f : 0.18f, sel ? 0.46f : 0.19f, sel ? 0.68f : 0.25f, 0.95f);
        if (sel) quad(r.x, r.y, 5.0f, r.h, 0.9f, 0.95f, 1.0f, 1.0f);
        textShadow(r.x + 22.0f, r.y + (r.h - 21.0f) * 0.5f, 3.0f, opts[i], 1, 1, 1);

        char buf[16];
        const char* val = inSettingsMenu ? settingValue(i, buf, sizeof(buf)) : NULL;
        if (val) {
            float w = textWidth(val, 3.0f) + 20.0f;
            bool on = !(i == SET_COLLISIONS && !collisionsEnabled) && !(i == SET_CLOUDS && cloudMode == CLOUDS_OFF);
            quad(r.x + r.w - w - 10.0f, r.y + 8.0f, w, r.h - 16.0f, on ? 0.20f : 0.70f, on ? 0.62f : 0.22f, on ? 0.34f : 0.22f, 1.0f);
            text(r.x + r.w - w, r.y + (r.h - 21.0f) * 0.5f, 3.0f, val, 1, 1, 1, 1);
        }
    }
    const char* help = "FLECHAS / RATON + ENTER";
    text(p.x + (p.w - textWidth(help, 2.0f)) * 0.5f, p.y + p.h - MENU_FOOTER + 10.0f, 2.0f, help, 0.65f, 0.68f, 0.75f, 1.0f);
}

static void buildHud(void) {
    // Punto de mira
    float cx = windowWidth * 0.5f, cy = windowHeight * 0.5f;
    quad(cx - 9, cy - 1, 18, 2, 1, 1, 1, 0.85f);
    quad(cx - 1, cy - 9, 2, 18, 1, 1, 1, 0.85f);

    int x = (int)floorf(camera.position.x), y = (int)floorf(camera.position.y), z = (int)floorf(camera.position.z);
    float hours = fmodf(gameTime * 24.0f + 6.0f, 24.0f);
    char lines[6][64];
    snprintf(lines[0], 64, "FPS %d", currentFps);
    snprintf(lines[1], 64, "XYZ %d / %d / %d", x, y, z);
    snprintf(lines[2], 64, "BIOMA %s", biomeName(getBiomeAt(x, z)));
    snprintf(lines[3], 64, "HORA %02d:%02d", (int)hours, (int)((hours - floorf(hours)) * 60.0f));
    snprintf(lines[4], 64, "NUBES %s %d%%", CLOUD_NAMES[cloudMode], (int)(cloudCoverage() * 100.0f));
    snprintf(lines[5], 64, "SEMILLA %u", seed);

    float maxW = 0;
    for (int i = 0; i < 6; i++) { float w = textWidth(lines[i], 2.0f); if (w > maxW) maxW = w; }
    quad(8, 8, maxW + 20, 6 * 20 + 12, 0, 0, 0, 0.35f);
    for (int i = 0; i < 6; i++) textShadow(18, 18 + i * 20.0f, 2.0f, lines[i], 1, 1, 1);

    const char* help = "F1 HUD  F2 CAPTURA  K NUBES  T HORA  ESC MENU";
    text(10, windowHeight - 24.0f, 2.0f, help, 1, 1, 1, 0.55f);
}

// ============ API ============

void initUI(void) {
    program = createProgram(UI_VS, UI_FS);
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UIVertex), (void*)0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(UIVertex), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

void shutdownUI(void) {
    glDeleteProgram(program);
    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
    free(verts);
}

void renderUI(int fbWidth, int fbHeight) {
    vcount = 0;
    if (gameState == GAME_MENU) buildMenu();
    else if (showHud)           buildHud();
    if (vcount == 0) return;

    glViewport(0, 0, fbWidth, fbHeight);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glUseProgram(program);
    setUniform2f(program, "screen", (float)windowWidth, (float)windowHeight);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)vcount * (GLsizeiptr)sizeof(UIVertex), verts, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, vcount);
    glBindVertexArray(0);

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

// ============ ACCIONES ============

static void resumeGame(void) {
    gameState = GAME_PLAYING;
    setMouseCaptured(true);
    inSettingsMenu = false;
    menuSelection  = 0;
}

void executeMenuOption(void) {
    if (!inSettingsMenu) {
        switch (menuSelection) {
            case MAIN_CONTINUE: resumeGame(); break;
            case MAIN_SETTINGS: inSettingsMenu = true; menuSelection = 0; break;
            case MAIN_EXIT:     glfwSetWindowShouldClose(window, GLFW_TRUE); break;
        }
        return;
    }

    switch (menuSelection) {
        case SET_COLLISIONS:  collisionsEnabled = !collisionsEnabled; break;
        case SET_DAY_LENGTH:  fastDayNight = !fastDayNight; break;
        case SET_RENDER_DIST:
            currentRenderDistance = (currentRenderDistance >= RENDER_DISTANCE) ? 4 : currentRenderDistance + 4;
            break;
        case SET_CLOUDS:      cloudMode = (CloudMode)((cloudMode + 1) % CLOUD_MODE_COUNT); break;
        case SET_RESET_TIME:  setTimeOfDay(0.0f); break;
        case SET_NEW_SEED: {
            clearWorld();
            seed = hashMix((unsigned)time(NULL) ^ (unsigned)(glfwGetTime() * 1e6));
            int sx, sy, sz;
            findSpawn(&sx, &sy, &sz);
            camera.position = vec3((float)sx + 0.5f, (float)sy + PLAYER_HEIGHT + 0.5f, (float)sz + 0.5f);
            printf("Nueva semilla: %u\n", seed);
            resumeGame();
            break;
        }
        case SET_BACK: inSettingsMenu = false; menuSelection = 0; break;
    }
}
