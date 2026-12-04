#if !defined(__APPLE__)
#define _DEFAULT_SOURCE        // popen/pclose en Linux con -std=c11
#endif
#include "../include/types.h"
#include "../include/lighting.h"
#include "../include/camera.h"
#include "../include/world.h"
#include "../include/terrain.h"
#include "../include/renderer.h"
#include "../include/clouds.h"
#include "../include/ui.h"
#include <sys/stat.h>

// ============ ESTADO GLOBAL ============
GLFWwindow* window      = NULL;
unsigned int seed       = 0;
float     globalTime    = 0.0f;
GameState gameState     = GAME_PLAYING;
bool      fastDayNight  = false;
int       currentRenderDistance = DEFAULT_RENDER_DISTANCE;
CloudMode cloudMode     = CLOUDS_VOXEL;
int windowWidth = WINDOW_WIDTH, windowHeight = WINDOW_HEIGHT;
int framebufferWidth = WINDOW_WIDTH, framebufferHeight = WINDOW_HEIGHT;

// ============ OPCIONES DE LÍNEA DE COMANDOS ============

typedef struct {
    bool        seedSet;   unsigned seed;
    bool        posSet;    float x, y, z; bool autoY;
    bool        lookSet;   float yaw, pitch;
    bool        orbitSet;  float tx, ty, tz, dist, height, angle;
    bool        timeSet;   float time;
    bool        coverSet;  float coverage;
    int         distance;
    int         clouds;
    const char* screenshot;
    int         bench;     // Frames a medir con --bench
    const char* video;     // Vídeo MP4 (necesita ffmpeg)
    int         frames, fps;
    const char* anim;      // orbit | fly | timelapse
    float       speed;
    int         shotW, shotH;
} Options;

static void usage(const char* prog) {
    printf("Uso: %s [opciones]\n"
           "  --seed N            Semilla del mundo\n"
           "  --pos X Y Z         Posición inicial (Y puede ser 'auto' = sobre el terreno)\n"
           "  --look YAW PITCH    Orientación de la cámara en grados\n"
           "  --orbit X Y Z D H A Mira al punto (X,Y,Z) desde D bloques, H más alto, ángulo A\n"
           "  --time T            Hora del día (0 amanecer, 0.25 mediodía, 0.5 atardecer, 0.75 noche)\n"
           "  --distance N        Distancia de render en chunks (4..%d)\n"
           "  --clouds MODE       voxel | flat | off\n"
           "  --coverage C        Nubosidad fija entre 0 y 1\n"
           "  --showcase          Mundo llano con todos los árboles y bloques expuestos\n"
           "  --screenshot F.png  Renderiza fuera de pantalla, guarda la imagen y sale\n"
           "  --size WxH          Tamaño de la captura (por defecto 1600x900)\n"
           "  --bench N           Mide carga y tiempo por frame (N frames, fuera de pantalla)\n"
           "  --video F.mp4       Graba un vídeo fuera de pantalla (necesita ffmpeg)\n"
           "  --frames N          Duración del vídeo en frames (por defecto 240)\n"
           "  --fps N             Frames por segundo del vídeo (por defecto 30)\n"
           "  --anim MODE         orbit (con --orbit) | fly | timelapse\n"
           "  --speed S           Grados/s en orbit, bloques/s en fly, días/vídeo en timelapse\n", prog, RENDER_DISTANCE);
}

static bool parseArgs(int argc, char** argv, Options* o) {
    memset(o, 0, sizeof(*o));
    o->distance = DEFAULT_RENDER_DISTANCE;
    o->clouds   = CLOUDS_VOXEL;
    o->shotW = 1600; o->shotH = 900;
    o->frames = 240; o->fps = 30; o->anim = "orbit"; o->speed = 0.0f;

    for (int i = 1; i < argc; i++) {
        const char* a = argv[i];
        bool has1 = i + 1 < argc, has2 = i + 2 < argc, has3 = i + 3 < argc;
        if (!strcmp(a, "--seed") && has1)          { o->seedSet = true; o->seed = (unsigned)strtoul(argv[++i], NULL, 10); }
        else if (!strcmp(a, "--pos") && has3) {
            o->posSet = true;
            o->x = strtof(argv[++i], NULL);
            const char* y = argv[++i];
            o->autoY = !strcmp(y, "auto");
            o->y = o->autoY ? 0.0f : strtof(y, NULL);
            o->z = strtof(argv[++i], NULL);
        }
        else if (!strcmp(a, "--orbit") && i + 6 < argc) {
            o->orbitSet = true;
            o->tx = strtof(argv[++i], NULL); o->ty = strtof(argv[++i], NULL); o->tz = strtof(argv[++i], NULL);
            o->dist = strtof(argv[++i], NULL); o->height = strtof(argv[++i], NULL); o->angle = strtof(argv[++i], NULL);
        }
        else if (!strcmp(a, "--look") && has2)     { o->lookSet = true; o->yaw = strtof(argv[++i], NULL); o->pitch = strtof(argv[++i], NULL); }
        else if (!strcmp(a, "--time") && has1)     { o->timeSet = true; o->time = strtof(argv[++i], NULL); }
        else if (!strcmp(a, "--coverage") && has1) { o->coverSet = true; o->coverage = strtof(argv[++i], NULL); }
        else if (!strcmp(a, "--distance") && has1) { o->distance = atoi(argv[++i]); }
        else if (!strcmp(a, "--showcase"))        { showcaseWorld = true; }
        else if (!strcmp(a, "--screenshot") && has1) { o->screenshot = argv[++i]; }
        else if (!strcmp(a, "--bench") && has1)    { o->bench = atoi(argv[++i]); }
        else if (!strcmp(a, "--video") && has1)    { o->video = argv[++i]; }
        else if (!strcmp(a, "--frames") && has1)   { o->frames = atoi(argv[++i]); }
        else if (!strcmp(a, "--fps") && has1)      { o->fps = atoi(argv[++i]); }
        else if (!strcmp(a, "--anim") && has1)     { o->anim = argv[++i]; }
        else if (!strcmp(a, "--speed") && has1)    { o->speed = strtof(argv[++i], NULL); }
        else if (!strcmp(a, "--size") && has1) {
            if (sscanf(argv[++i], "%dx%d", &o->shotW, &o->shotH) != 2) return false;
        }
        else if (!strcmp(a, "--clouds") && has1) {
            const char* m = argv[++i];
            o->clouds = !strcmp(m, "flat") ? CLOUDS_FLAT : (!strcmp(m, "off") ? CLOUDS_OFF : CLOUDS_VOXEL);
        }
        else return false;
    }
    if (o->distance < 2) o->distance = 2;
    if (o->distance > RENDER_DISTANCE) o->distance = RENDER_DISTANCE;
    return true;
}

// ============ CAPTURAS ============

static void saveInteractiveScreenshot(void) {
    char path[128];
    time_t now = time(NULL);
#ifdef __EMSCRIPTEN__
    // En la web se escribe en el sistema de archivos en memoria y se descarga
    strftime(path, sizeof(path), "/captura_%Y%m%d_%H%M%S.png", localtime(&now));
    if (!saveScreenshot(path, framebufferWidth, framebufferHeight)) return;
    EM_ASM({
        const path = UTF8ToString($0);
        const data = FS.readFile(path);
        const a = document.createElement('a');
        a.href = URL.createObjectURL(new Blob([data], { type: 'image/png' }));
        a.download = path.substring(1);
        a.click();
        setTimeout(() => URL.revokeObjectURL(a.href), 1000);
        FS.unlink(path);
    }, path);
#else
    mkdir("screenshots", 0755);
    strftime(path, sizeof(path), "screenshots/captura_%Y%m%d_%H%M%S.png", localtime(&now));
    if (saveScreenshot(path, framebufferWidth, framebufferHeight)) printf("Captura guardada: %s\n", path);
    else fprintf(stderr, "No se pudo guardar %s\n", path);
#endif
}

// Coloca la cámara en órbita alrededor del objetivo de --orbit
static void placeOrbitCamera(const Options* o, float angleDeg) {
    float a = angleDeg * (float)M_PI / 180.0f;
    float px = o->tx - cosf(a) * o->dist, pz = o->tz - sinf(a) * o->dist;
    float ground = (float)terrainHeight((int)floorf(px), (int)floorf(pz));
    if (ground < SEA_LEVEL) ground = SEA_LEVEL;
    camera.position = vec3(px, fmaxf(o->ty + o->height, ground + 4.0f), pz);
    lookAtPoint(o->tx, o->ty, o->tz);
}

// Graba un vídeo: cada frame se renderiza con MSAA y se envía a ffmpeg por una tubería
static int recordVideo(const Options* o, GLuint msFbo, GLuint fbo, int w, int h) {
#ifdef __EMSCRIPTEN__
    (void)o; (void)msFbo; (void)fbo; (void)w; (void)h;
    return 1;   // Sin procesos externos en el navegador
#else
    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
             "ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s %dx%d -r %d -i - "
             "-vf vflip -c:v libx264 -preset slow -crf 22 -pix_fmt yuv420p -movflags +faststart \"%s\"",
             w, h, o->fps, o->video);
    FILE* pipe = popen(cmd, "w");
    if (!pipe) { fprintf(stderr, "No se pudo lanzar ffmpeg\n"); return 1; }

    uint8_t* pixels = malloc((size_t)w * (size_t)h * 3);
    float dt     = 1.0f / (float)o->fps;
    float angle0 = o->angle, time0 = gameTime;
    float flyY   = camera.position.y;
    bool  orbit  = !strcmp(o->anim, "orbit") && o->orbitSet;
    bool  fly    = !strcmp(o->anim, "fly");
    bool  lapse  = !strcmp(o->anim, "timelapse");
    float speed  = o->speed != 0.0f ? o->speed : (orbit ? 12.0f : (fly ? 14.0f : 1.0f));

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    for (int i = 0; i < o->frames; i++) {
        float t = (float)i * dt;
        if (orbit) placeOrbitCamera(o, angle0 + speed * t);
        if (fly) {
            float fx = camera.front.x, fz = camera.front.z, fl = sqrtf(fx * fx + fz * fz);
            camera.position.x += fx / fl * speed * dt;
            camera.position.z += fz / fl * speed * dt;
            // Mantiene la altura por encima del relieve, con suavidad
            float ground = 0.0f;
            for (int k = 0; k <= 3; k++) {   // Mira también el relieve que viene delante
                float ax = camera.position.x + fx / fl * 10.0f * (float)k, az = camera.position.z + fz / fl * 10.0f * (float)k;
                ground = fmaxf(ground, (float)terrainHeight((int)floorf(ax), (int)floorf(az)));
            }
            float target = fmaxf(flyY, fmaxf(ground, (float)SEA_LEVEL) + 14.0f);
            camera.position.y += (target - camera.position.y) * 0.04f;
        }
        if (lapse) setTimeOfDay(time0 + speed * (float)i / (float)o->frames);

        int guard = 0;
        do { updateChunks(); } while (pendingChunks() > 0 && ++guard < 2000);
        globalTime += dt;
        updateClouds(dt);

        glBindFramebuffer(GL_FRAMEBUFFER, msFbo);
        renderWorld(w, h);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
        glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels);
        fwrite(pixels, 1, (size_t)w * (size_t)h * 3, pipe);
        if (i % 30 == 0) { printf("\r  frame %d/%d", i, o->frames); fflush(stdout); }
    }
    free(pixels);
    int status = pclose(pipe);
    printf("\r%s %s (%d frames, %dx%d)\n", status == 0 ? "Vídeo guardado:" : "ERROR en ffmpeg:", o->video, o->frames, w, h);
    return status == 0 ? 0 : 1;
#endif
}

// Renderiza fuera de pantalla con MSAA 4x y guarda el resultado
static int runOffscreenCapture(const Options* o) {
    int w = o->shotW, h = o->shotH;
    GLuint msFbo, msColor, msDepth, fbo, color;

    glGenFramebuffers(1, &msFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo);
    glGenRenderbuffers(1, &msColor);
    glBindRenderbuffer(GL_RENDERBUFFER, msColor);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_RGBA8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msColor);
    glGenRenderbuffers(1, &msDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, msDepth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT24, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msDepth);

    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glGenRenderbuffers(1, &color);
    glBindRenderbuffer(GL_RENDERBUFFER, color);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color);

    // Cargar todos los chunks visibles y sacar la cámara de dentro de bloques
    int frames = 0;
    double t0 = glfwGetTime();
    do { updateChunks(); frames++; } while (pendingChunks() > 0 && frames < 5000);
    double loadTime = glfwGetTime() - t0;
    liftCameraOutOfBlocks();
    if (o->orbitSet) lookAtPoint(o->tx, o->ty, o->tz);
    updateClouds(0.0f);

    glBindFramebuffer(GL_FRAMEBUFFER, msFbo);
    if (o->bench > 0) {
        long verts = 0, water = 0; int chunks = 0, rd = loadedRenderDistance();
        int pcx = floorDiv((int)floorf(camera.position.x), CHUNK_SIZE);
        int pcz = floorDiv((int)floorf(camera.position.z), CHUNK_SIZE);
        for (int cx = pcx - rd; cx <= pcx + rd; cx++)
            for (int cz = pcz - rd; cz <= pcz + rd; cz++) {
                Chunk* c = getChunk(cx, cz);
                if (!c) continue;
                chunks++; verts += c->vertexCount + c->plantVertexCount; water += c->waterVertexCount;
            }
        printf("Carga: %d chunks en %.2f s (%d frames)\n", chunks, loadTime, frames);
        printf("Vertices: %ld solidos + %ld agua = %.0f MB en GPU\n", verts, water,
               (double)(verts + water) * sizeof(Vertex) / (1024.0 * 1024.0));
        renderWorld(w, h); glFinish();
        double r0 = glfwGetTime();
        for (int i = 0; i < o->bench; i++) { updateClouds(1.0f / 60.0f); renderWorld(w, h); }
        glFinish();
        double ms = (glfwGetTime() - r0) * 1000.0 / o->bench;
        printf("Render %dx%d: %.2f ms/frame (%.0f FPS)\n", w, h, ms, 1000.0 / ms);
        double u0 = glfwGetTime();
        for (int i = 0; i < o->bench; i++) updateChunks();
        printf("updateChunks (sin trabajo pendiente): %.3f ms\n", (glfwGetTime() - u0) * 1000.0 / o->bench);
        u0 = glfwGetTime();
        updateWaterSimulation();
        printf("updateWaterSimulation: %.2f ms\n", (glfwGetTime() - u0) * 1000.0);

        // Vuelo en línea recta a velocidad de sprint (30 bloques/s a 60 FPS),
        // encadenando frames como en el juego (la GPU trabaja en paralelo)
        const int N = 600;
        double worst = 0.0, upd = 0.0, prev = glfwGetTime(), start = prev;
        int slow = 0;
        for (int i = 0; i < N; i++) {
            double f0 = glfwGetTime();
            camera.position.x += 0.5f;
            updateChunks();
            upd += (glfwGetTime() - f0) * 1000.0;
            renderWorld(w, h);
            glFlush();
            double now = glfwGetTime(), ft = (now - prev) * 1000.0;
            prev = now;
            if (ft > worst) worst = ft;
            if (ft > 16.7) slow++;
        }
        glFinish();
        double avg = (glfwGetTime() - start) * 1000.0 / N;
        printf("Vuelo: %.2f ms/frame (%.0f FPS), updateChunks %.2f ms, peor frame %.1f ms, %d/%d > 16.7 ms\n",
               avg, 1000.0 / avg, upd / N, worst, slow, N);
        return 0;
    }
    if (o->video) {
        int ok = recordVideo(o, msFbo, fbo, w, h);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return ok;
    }
    renderWorld(w, h);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
    glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    bool ok = saveScreenshot(o->screenshot, w, h);
    printf("%s %s (%dx%d)\n", ok ? "Captura guardada:" : "ERROR guardando", o->screenshot, w, h);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &msFbo);
    glDeleteFramebuffers(1, &fbo);
    glDeleteRenderbuffers(1, &msColor);
    glDeleteRenderbuffers(1, &msDepth);
    glDeleteRenderbuffers(1, &color);
    return ok ? 0 : 1;
}

// ============ BUCLE INTERACTIVO ============

#ifdef __EMSCRIPTEN__
// El canvas ocupa la ventana del navegador: ajustar su resolución al tamaño CSS
static void fitCanvasToPage(void) {
    double cssW, cssH;
    emscripten_get_element_css_size("#canvas", &cssW, &cssH);
    int w = (int)cssW, h = (int)cssH;
    if (w > 0 && h > 0 && (w != framebufferWidth || h != framebufferHeight)) {
        emscripten_set_canvas_element_size("#canvas", w, h);
        windowWidth = framebufferWidth = w;
        windowHeight = framebufferHeight = h;
    }
}
#endif

static void runFrame(void) {
    static double last = -1.0, fpsTimer = 0.0, waterTimer = 0.0;
    static int    frames = 0;
    static bool   spawnSettled = false;

    double now = glfwGetTime();
    if (last < 0.0) last = now;
    float dt = (float)(now - last);
    if (dt > 0.1f) dt = 0.1f;
    last = now;

    frames++;
    fpsTimer += dt;
    if (fpsTimer >= 1.0) { setFps(frames); frames = 0; fpsTimer = 0.0; }

#ifdef __EMSCRIPTEN__
    fitCanvasToPage();
#endif
    glfwPollEvents();
    processInput(dt);
    updateCamera();
    globalTime += dt;

    if (gameState == GAME_PLAYING) {
        updateDayNightCycle(dt);
        waterTimer += dt;
        if (waterTimer >= WATER_UPDATE_INTERVAL) { updateWaterSimulation(); waterTimer = 0.0; }
    }
    updateChunks();
    updateClouds(dt);
    // Cuando el chunk del jugador existe, evitar aparecer dentro de un árbol
    if (!spawnSettled && getChunk(floorDiv((int)floorf(camera.position.x), CHUNK_SIZE),
                                  floorDiv((int)floorf(camera.position.z), CHUNK_SIZE))) {
        liftCameraOutOfBlocks();
        spawnSettled = true;
    }

    renderWorld(framebufferWidth, framebufferHeight);
    if (screenshotRequested) { saveInteractiveScreenshot(); screenshotRequested = false; }
    renderUI(framebufferWidth, framebufferHeight);
    glfwSwapBuffers(window);
}

// ============ MAIN ============

int main(int argc, char** argv) {
    Options opt;
    if (!parseArgs(argc, argv, &opt)) { usage(argv[0]); return 1; }
    bool offscreen = opt.screenshot != NULL || opt.bench > 0 || opt.video != NULL;

    if (!glfwInit()) { fprintf(stderr, "Error inicializando GLFW\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_SAMPLES, 4);
    if (offscreen) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    window = glfwCreateWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Voxel World - C", NULL, NULL);
    if (!window) { fprintf(stderr, "Error creando la ventana\n"); glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    glfwGetWindowSize(window, &windowWidth, &windowHeight);
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);

    glfwSetKeyCallback(window, keyCallback);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetWindowSizeCallback(window, windowSizeCallback);
#ifndef __EMSCRIPTEN__
    if (!offscreen) glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
#endif

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
#ifndef __EMSCRIPTEN__
    glEnable(GL_MULTISAMPLE);
#endif

    seed = opt.seedSet ? opt.seed : (unsigned int)time(NULL);
    currentRenderDistance = opt.distance;
    cloudMode = (CloudMode)opt.clouds;
    if (opt.coverSet) setCloudCoverage(opt.coverage);
    setTimeOfDay(opt.timeSet ? opt.time : 0.08f);

    initRenderer();
    initUI();

    // Posición inicial
    float px, py, pz;
    if (opt.orbitSet) {
        float a = opt.angle * (float)M_PI / 180.0f;
        px = opt.tx - cosf(a) * opt.dist;
        pz = opt.tz - sinf(a) * opt.dist;
        float ground = (float)terrainHeight((int)floorf(px), (int)floorf(pz));
        if (ground < SEA_LEVEL) ground = SEA_LEVEL;
        py = fmaxf(opt.ty + opt.height, ground + 4.0f);
    } else if (opt.posSet) {
        px = opt.x; pz = opt.z;
        py = opt.autoY ? (float)terrainHeight((int)floorf(px), (int)floorf(pz)) + 12.0f : opt.y;
        if (opt.autoY && py < SEA_LEVEL + 12.0f) py = SEA_LEVEL + 12.0f;
    } else {
        int sx, sy, sz;
        findSpawn(&sx, &sy, &sz);
        // Se aparece volando sobre el terreno, con vista panorámica
        px = (float)sx + 0.5f; py = (float)sy + PLAYER_HEIGHT + 20.0f; pz = (float)sz + 0.5f;
    }
    initCamera(px, py, pz);
    if (!opt.posSet && !opt.orbitSet) camera.pitch = -18.0f;
    if (opt.lookSet) { camera.yaw = opt.yaw; camera.pitch = opt.pitch; updateCamera(); }
    if (opt.orbitSet) lookAtPoint(opt.tx, opt.ty, opt.tz);

    printf("Voxel World - semilla %u\n", seed);

    int result = 0;
    if (offscreen) {
        result = runOffscreenCapture(&opt);
    } else {
        printf("Controles: WASD mover, raton mirar, Espacio/Shift subir/bajar, Ctrl correr\n"
               "           C colisiones, T +1 hora, K nubes, F1 HUD, F2 captura, ESC menu\n");
#ifdef __EMSCRIPTEN__
        initWebInput();
        emscripten_set_main_loop(runFrame, 0, true);   // No vuelve
#else
        while (!glfwWindowShouldClose(window)) runFrame();
#endif
    }

    clearWorld();
    shutdownUI();
    shutdownRenderer();
    glfwTerminate();
    return result;
}
