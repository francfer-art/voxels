#include "../include/types.h"
#include "../include/blocks.h"
#include "../include/camera.h"
#include "../include/world.h"
#include "../include/lighting.h"
#include "../include/ui.h"

// ============ STATE ============
Camera camera;
bool   keys[GLFW_KEY_LAST + 1] = {false};
double lastMouseX = 0.0, lastMouseY = 0.0;
bool   firstMouse = true;
bool   collisionsEnabled   = true;
bool   screenshotRequested = false;

// ============ CAMERA ============

void initCamera(float x, float y, float z) {
    camera.position = vec3(x, y, z);
    camera.yaw      = -90.0f;
    camera.pitch    = -10.0f;
    camera.up       = vec3(0.0f, 1.0f, 0.0f);
    updateCamera();
}

static Vec3 normalize3(Vec3 v) {
    float l = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    return l > 0.0f ? vec3(v.x / l, v.y / l, v.z / l) : v;
}

void updateCamera(void) {
    float yaw = camera.yaw * (float)M_PI / 180.0f, pitch = camera.pitch * (float)M_PI / 180.0f;
    camera.front = normalize3(vec3(cosf(pitch) * cosf(yaw), sinf(pitch), cosf(pitch) * sinf(yaw)));
    Vec3 f = camera.front, u = camera.up;
    camera.right = normalize3(vec3(f.y * u.z - f.z * u.y, f.z * u.x - f.x * u.z, f.x * u.y - f.y * u.x));
}

// ============ COLLISIONS ============

static bool boxHitsBlocks(float x, float y, float z) {
    float hw = PLAYER_WIDTH / 2.0f;
    for (int bx = (int)floorf(x - hw); bx <= (int)floorf(x + hw); bx++)
        for (int by = (int)floorf(y); by <= (int)floorf(y + PLAYER_HEIGHT); by++)
            for (int bz = (int)floorf(z - hw); bz <= (int)floorf(z + hw); bz++)
                if (isSolidBlock(getBlockAt(bx, by, bz))) return true;
    return false;
}

bool checkCollision(float x, float y, float z) {
    return collisionsEnabled && boxHitsBlocks(x, y, z);
}

void liftCameraOutOfBlocks(void) {
    for (int i = 0; i < WORLD_HEIGHT; i++) {
        float feetY = camera.position.y - PLAYER_HEIGHT + 0.1f;
        if (!boxHitsBlocks(camera.position.x, feetY, camera.position.z)) return;
        camera.position.y += 1.0f;
    }
}

void lookAtPoint(float x, float y, float z) {
    float dx = x - camera.position.x, dy = y - camera.position.y, dz = z - camera.position.z;
    camera.yaw   = atan2f(dz, dx) * 180.0f / (float)M_PI;
    camera.pitch = clampf(atan2f(dy, sqrtf(dx * dx + dz * dz)) * 180.0f / (float)M_PI, -89.0f, 89.0f);
    updateCamera();
}

// Moves one axis at a time so the player can slide along walls
static void tryMove(float* x, float* y, float* z, float dx, float dy, float dz) {
    if (!checkCollision(*x + dx, *y, *z)) *x += dx;
    if (!checkCollision(*x, *y + dy, *z)) *y += dy;
    if (!checkCollision(*x, *y, *z + dz)) *z += dz;
}

// ============ INPUT ============

void processInput(float deltaTime) {
    if (gameState == GAME_MENU) return;

    float speed = 10.0f * deltaTime;
    if (keys[GLFW_KEY_LEFT_CONTROL] || keys[GLFW_KEY_RIGHT_CONTROL] || keys[GLFW_KEY_R]) speed *= 3.0f;

    float fx = camera.front.x, fz = camera.front.z;
    float fl = sqrtf(fx * fx + fz * fz);
    if (fl > 0.001f) { fx /= fl; fz /= fl; }

    float dx = 0, dy = 0, dz = 0;
    if (keys[GLFW_KEY_W])          { dx += fx * speed; dz += fz * speed; }
    if (keys[GLFW_KEY_S])          { dx -= fx * speed; dz -= fz * speed; }
    if (keys[GLFW_KEY_A])          { dx -= camera.right.x * speed; dz -= camera.right.z * speed; }
    if (keys[GLFW_KEY_D])          { dx += camera.right.x * speed; dz += camera.right.z * speed; }
    if (keys[GLFW_KEY_SPACE])        dy += speed;
    if (keys[GLFW_KEY_LEFT_SHIFT])   dy -= speed;

    float feetY = camera.position.y - PLAYER_HEIGHT + 0.1f;
    tryMove(&camera.position.x, &feetY, &camera.position.z, dx, dy, dz);
    camera.position.y = feetY + PLAYER_HEIGHT - 0.1f;
}

// ============ CALLBACKS ============

void setMouseCaptured(bool captured) {
#ifdef __EMSCRIPTEN__
    if (captured) emscripten_request_pointerlock("#canvas", 1);
    else          emscripten_exit_pointerlock();
#else
    glfwSetInputMode(window, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
#endif
    firstMouse = true;
}

static void openMenu(GLFWwindow* w) {
    (void)w;
    gameState = GAME_MENU;
    menuSelection = 0;
    setMouseCaptured(false);
}

static void closeMenu(GLFWwindow* w) {
    (void)w;
    gameState = GAME_PLAYING;
    inSettingsMenu = false;
    setMouseCaptured(true);
}

static void rotateView(float dx, float dy) {
    camera.yaw  += dx * 0.1f;
    camera.pitch = clampf(camera.pitch + dy * 0.1f, -89.0f, 89.0f);
}

#ifdef __EMSCRIPTEN__
// In the browser, looking around uses the pointer-lock movementX/Y directly
static bool pointerLocked = false;

static bool onWebMouseMove(int type, const EmscriptenMouseEvent* e, void* ud) {
    (void)type; (void)ud;
    if (pointerLocked && gameState == GAME_PLAYING) rotateView((float)e->movementX, (float)-e->movementY);
    return false;
}

static bool onWebPointerLock(int type, const EmscriptenPointerlockChangeEvent* e, void* ud) {
    (void)type; (void)ud;
    pointerLocked = e->isActive;
    // Esc releases the mouse in the browser: open the menu
    if (!pointerLocked && gameState == GAME_PLAYING) openMenu(window);
    return false;
}

static bool onWebClick(int type, const EmscriptenMouseEvent* e, void* ud) {
    (void)type; (void)e; (void)ud;
    if (gameState == GAME_PLAYING && !pointerLocked) setMouseCaptured(true);
    return false;
}

void initWebInput(void) {
    emscripten_set_mousemove_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, NULL, true, onWebMouseMove);
    emscripten_set_pointerlockchange_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, NULL, true, onWebPointerLock);
    emscripten_set_click_callback("#canvas", NULL, true, onWebClick);
}
#endif

void keyCallback(GLFWwindow* w, int key, int scancode, int action, int mods) {
    (void)scancode; (void)mods;
    if (key >= 0 && key <= GLFW_KEY_LAST) {
        if (action == GLFW_PRESS)        keys[key] = true;
        else if (action == GLFW_RELEASE) keys[key] = false;
    }
    if (action != GLFW_PRESS) return;

    if (key == GLFW_KEY_ESCAPE) {
        if (gameState == GAME_PLAYING) openMenu(w); else closeMenu(w);
        return;
    }

    if (gameState == GAME_MENU) {
        int n = menuOptionCount();
        switch (key) {
            case GLFW_KEY_UP:    menuSelection = (menuSelection - 1 + n) % n; break;
            case GLFW_KEY_DOWN:  menuSelection = (menuSelection + 1) % n; break;
            case GLFW_KEY_ENTER:
            case GLFW_KEY_SPACE: executeMenuOption(); break;
            case GLFW_KEY_BACKSPACE:
                if (inSettingsMenu) { inSettingsMenu = false; menuSelection = 0; }
                break;
        }
        return;
    }

    switch (key) {
        case GLFW_KEY_C:
            collisionsEnabled = !collisionsEnabled;
            printf("Collisions: %s\n", collisionsEnabled ? "ON" : "OFF");
            break;
        case GLFW_KEY_T:  setTimeOfDay(gameTime + 1.0f / 24.0f); break;   // +1 hour
        case GLFW_KEY_K:  cloudMode = (CloudMode)((cloudMode + 1) % CLOUD_MODE_COUNT); break;
        case GLFW_KEY_F1: showHud = !showHud; break;
        case GLFW_KEY_F2: screenshotRequested = true; break;
    }
}

void mouseCallback(GLFWwindow* w, double xpos, double ypos) {
    (void)w;
    if (gameState == GAME_MENU) { menuHover(xpos, ypos); return; }

#ifdef __EMSCRIPTEN__
    return;   // See onWebMouseMove
#endif
    if (firstMouse) {
        lastMouseX = xpos;
        lastMouseY = ypos;
        firstMouse = false;
    }
    float dx = (float)(xpos - lastMouseX);
    float dy = (float)(lastMouseY - ypos);
    lastMouseX = xpos;
    lastMouseY = ypos;
    rotateView(dx, dy);
}

void mouseButtonCallback(GLFWwindow* w, int button, int action, int mods) {
    (void)mods;
    if (gameState != GAME_MENU || button != GLFW_MOUSE_BUTTON_LEFT || action != GLFW_PRESS) return;
    double mx, my;
    glfwGetCursorPos(w, &mx, &my);
    menuClick(mx, my);
}

void framebufferSizeCallback(GLFWwindow* w, int width, int height) {
    (void)w;
    framebufferWidth = width;
    framebufferHeight = height;
}

void windowSizeCallback(GLFWwindow* w, int width, int height) {
    (void)w;
    windowWidth = width;
    windowHeight = height;
}
