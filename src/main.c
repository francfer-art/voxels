#if !defined(__APPLE__)
#define _DEFAULT_SOURCE        // popen/pclose on Linux with -std=c11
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

// ============ GLOBAL STATE ============
GLFWwindow* window      = NULL;
unsigned int seed       = 0;
float     globalTime    = 0.0f;
GameState gameState     = GAME_PLAYING;
bool      fastDayNight  = false;
int       currentRenderDistance = DEFAULT_RENDER_DISTANCE;
CloudMode cloudMode     = CLOUDS_VOXEL;
int windowWidth = WINDOW_WIDTH, windowHeight = WINDOW_HEIGHT;
int framebufferWidth = WINDOW_WIDTH, framebufferHeight = WINDOW_HEIGHT;

// ============ COMMAND-LINE OPTIONS ============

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
    int         bench;     // Frames to measure with --bench
    const char* video;     // MP4 video (needs ffmpeg)
    int         frames, fps;
    const char* anim;      // orbit | fly | timelapse
    float       speed;
    int         shotW, shotH;
} Options;

static void usage(const char* prog) {
    printf("Usage: %s [options]\n"
           "  --seed N            World seed\n"
           "  --pos X Y Z         Start position (Y may be 'auto' = above the terrain)\n"
           "  --look YAW PITCH    Camera orientation in degrees\n"
           "  --orbit X Y Z D H A Look at (X,Y,Z) from D blocks away, H blocks higher, at angle A\n"
           "  --time T            Time of day (0 sunrise, 0.25 noon, 0.5 sunset, 0.75 night)\n"
           "  --distance N        Render distance in chunks (4..%d)\n"
           "  --clouds MODE       voxel | flat | off\n"
           "  --coverage C        Fixed cloud coverage between 0 and 1\n"
           "  --showcase          Flat world with every tree and block on display\n"
           "  --screenshot F.png  Render offscreen, save the image and exit\n"
           "  --size WxH          Capture size (default 1600x900)\n"
           "  --bench N           Measure loading and frame time (N frames, offscreen)\n"
           "  --video F.mp4       Record a video offscreen (needs ffmpeg)\n"
           "  --frames N          Video length in frames (default 240)\n"
           "  --fps N             Video frame rate (default 30)\n"
           "  --anim MODE         orbit (with --orbit) | fly | timelapse\n"
           "  --speed S           Degrees/s for orbit, blocks/s for fly, days per video for timelapse\n", prog, RENDER_DISTANCE);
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

// ============ SCREENSHOTS ============

static void saveInteractiveScreenshot(void) {
    char path[128];
    time_t now = time(NULL);
#ifdef __EMSCRIPTEN__
    // On the web, write to the in-memory file system and download it
    strftime(path, sizeof(path), "/screenshot_%Y%m%d_%H%M%S.png", localtime(&now));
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
    strftime(path, sizeof(path), "screenshots/screenshot_%Y%m%d_%H%M%S.png", localtime(&now));
    if (saveScreenshot(path, framebufferWidth, framebufferHeight)) printf("Screenshot saved: %s\n", path);
    else fprintf(stderr, "Could not save %s\n", path);
#endif
}

// Places the camera on an orbit around the --orbit target
static void placeOrbitCamera(const Options* o, float angleDeg) {
    float a = angleDeg * (float)M_PI / 180.0f;
    float px = o->tx - cosf(a) * o->dist, pz = o->tz - sinf(a) * o->dist;
    float ground = (float)terrainHeight((int)floorf(px), (int)floorf(pz));
    if (ground < SEA_LEVEL) ground = SEA_LEVEL;
    camera.position = vec3(px, fmaxf(o->ty + o->height, ground + 4.0f), pz);
    lookAtPoint(o->tx, o->ty, o->tz);
}

// Records a video: each frame is rendered with MSAA and piped into ffmpeg
static int recordVideo(const Options* o, GLuint msFbo, GLuint fbo, int w, int h) {
#ifdef __EMSCRIPTEN__
    (void)o; (void)msFbo; (void)fbo; (void)w; (void)h;
    return 1;   // No external processes in the browser
#else
    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
             "ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s %dx%d -r %d -i - "
             "-vf vflip -c:v libx264 -preset slow -crf 22 -pix_fmt yuv420p -movflags +faststart \"%s\"",
             w, h, o->fps, o->video);
    FILE* pipe = popen(cmd, "w");
    if (!pipe) { fprintf(stderr, "Could not start ffmpeg\n"); return 1; }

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
            // Smoothly keeps the camera above the terrain
            float ground = 0.0f;
            for (int k = 0; k <= 3; k++) {   // Also looks at the terrain ahead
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
    printf("\r%s %s (%d frames, %dx%d)\n", status == 0 ? "Video saved:" : "ffmpeg ERROR:", o->video, o->frames, w, h);
    return status == 0 ? 0 : 1;
#endif
}

// Renders offscreen with 4x MSAA and saves the result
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

    // Load every visible chunk and get the camera out of any blocks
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
        printf("Loading: %d chunks in %.2f s (%d frames)\n", chunks, loadTime, frames);
        printf("Vertices: %ld solid + %ld water = %.0f MB on the GPU\n", verts, water,
               (double)(verts + water) * sizeof(Vertex) / (1024.0 * 1024.0));
        renderWorld(w, h); glFinish();
        double r0 = glfwGetTime();
        for (int i = 0; i < o->bench; i++) { updateClouds(1.0f / 60.0f); renderWorld(w, h); }
        glFinish();
        double ms = (glfwGetTime() - r0) * 1000.0 / o->bench;
        printf("Render %dx%d: %.2f ms/frame (%.0f FPS)\n", w, h, ms, 1000.0 / ms);
        double u0 = glfwGetTime();
        for (int i = 0; i < o->bench; i++) updateChunks();
        printf("updateChunks (no pending work): %.3f ms\n", (glfwGetTime() - u0) * 1000.0 / o->bench);
        u0 = glfwGetTime();
        updateWaterSimulation();
        printf("updateWaterSimulation: %.2f ms\n", (glfwGetTime() - u0) * 1000.0);

        // Straight flight at sprint speed (30 blocks/s at 60 FPS),
        // chaining frames like the game does (the GPU works in parallel)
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
        printf("Flight: %.2f ms/frame (%.0f FPS), updateChunks %.2f ms, worst frame %.1f ms, %d/%d > 16.7 ms\n",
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
    printf("%s %s (%dx%d)\n", ok ? "Screenshot saved:" : "ERROR saving", o->screenshot, w, h);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &msFbo);
    glDeleteFramebuffers(1, &fbo);
    glDeleteRenderbuffers(1, &msColor);
    glDeleteRenderbuffers(1, &msDepth);
    glDeleteRenderbuffers(1, &color);
    return ok ? 0 : 1;
}

// ============ INTERACTIVE LOOP ============

#ifdef __EMSCRIPTEN__
// The canvas fills the browser window: match its resolution to the CSS size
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
    // Once the player's chunk exists, avoid spawning inside a tree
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

    if (!glfwInit()) { fprintf(stderr, "Error initialising GLFW\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_SAMPLES, 4);
    if (offscreen) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    window = glfwCreateWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Voxel World - C", NULL, NULL);
    if (!window) { fprintf(stderr, "Error creating the window\n"); glfwTerminate(); return 1; }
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

    // Start position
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
        // Spawn flying above the terrain, with a panoramic view
        px = (float)sx + 0.5f; py = (float)sy + PLAYER_HEIGHT + 20.0f; pz = (float)sz + 0.5f;
    }
    initCamera(px, py, pz);
    if (!opt.posSet && !opt.orbitSet) camera.pitch = -18.0f;
    if (opt.lookSet) { camera.yaw = opt.yaw; camera.pitch = opt.pitch; updateCamera(); }
    if (opt.orbitSet) lookAtPoint(opt.tx, opt.ty, opt.tz);

    printf("Voxel World - seed %u\n", seed);

    int result = 0;
    if (offscreen) {
        result = runOffscreenCapture(&opt);
    } else {
        printf("Controls: WASD move, mouse look, Space/Shift up/down, R/Ctrl sprint\n"
               "          C collisions, T +1 hour, K clouds, F1 HUD, F2 screenshot, ESC menu\n");
#ifdef __EMSCRIPTEN__
        initWebInput();
        emscripten_set_main_loop(runFrame, 0, true);   // Does not return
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
