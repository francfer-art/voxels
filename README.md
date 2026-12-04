# Voxel World

A procedurally generated block world written in **C11 + OpenGL 3.3** with GLFW, which also
runs in the browser through WebAssembly and WebGL 2.

It has 16 biomes, 17 tree types, 15 kinds of structures (villages, castles, pyramids,
temples…), voxel clouds, a day/night cycle with lanterns that cast light, and 100 %
procedural textures. There are no image files: every block is painted in the shader.

### ▶ [Play it in your browser](https://francfer-art.github.io/voxels/)

![Flying over the world](docs/img/flyover.gif)

| | |
|:-:|:-:|
| ![Village](docs/img/aldea.jpg) | ![Village at night](docs/img/aldea_noche.jpg) |
| Savanna village | The same village at night, lit by lanterns |
| ![Castle](docs/img/castillo.jpg) | ![Pagoda](docs/img/pagoda.jpg) |
| Mountain castle | Pagoda in a cherry grove |

## Videos

Click a preview to open the full 720p video.

| | |
|:-:|:-:|
| [![Village](docs/img/village.gif)](https://francfer-art.github.io/voxels/videos/village.mp4) | [![Day/night time-lapse](docs/img/timelapse.gif)](https://francfer-art.github.io/voxels/videos/timelapse.mp4) |
| Orbiting a village | A full day in 15 seconds |
| [![Castle](docs/img/castle.gif)](https://francfer-art.github.io/voxels/videos/castle.mp4) | [![Flyover](docs/img/flyover.gif)](https://francfer-art.github.io/voxels/videos/flyover.mp4) |
| Castle on a mountain ridge | Flying across several biomes |

All the images and videos in this README are rendered by the engine itself with
`make screenshots` and `make videos`.

---

## Building

**Desktop** (macOS or Linux): a C11 compiler, **GLFW 3** and **zlib**.

```bash
make install-deps   # brew install glfw (macOS)
make                # builds ./minecraft_voxel
make run            # builds and runs
```

On Linux: `sudo apt install libglfw3-dev zlib1g-dev`, then `make`.

**Web**: requires [Emscripten](https://emscripten.org/) (`brew install emscripten`).

```bash
make web            # build/web/index.html + index.js + index.wasm
make serve          # builds and serves it at http://localhost:8080
```

On every push to `main`, a GitHub Actions workflow (`.github/workflows/pages.yml`) compiles
the web version and publishes it to GitHub Pages.

Other targets:

| Command | What it does |
|---|---|
| `make map` | Writes `worldmap.png`, a biome map with structures marked |
| `make screenshots` | Re-renders every image in `docs/img/` |
| `make videos` | Re-records the videos in `docs/videos/` and their GIF previews (needs ffmpeg) |
| `make clean` | Removes `build/` and the executable |

## Controls

| Key | Action |
|---|---|
| `W A S D` + mouse | Move and look around |
| `Space` / `Shift` | Fly up / down |
| `R` or `Ctrl` | Sprint (3× speed) |
| `C` | Toggle collisions |
| `T` | Skip one hour |
| `K` | Cycle clouds: voxel → flat → off |
| `F1` | Toggle the HUD (FPS, position, biome, time, seed) |
| `F2` | Save a screenshot to `screenshots/` (downloads it in the browser) |
| `Esc` | Menu: resume, settings, quit |

In the browser, click the page to capture the mouse. Sprint with `R`, because `Ctrl+W`
closes the tab. The URL accepts `?seed=1234&distance=12&time=0.5`.

The settings menu changes collisions, day length, render distance, cloud mode and time
of day, and can generate a new world with a random seed. The in-game menu and HUD are
in Spanish.

## Command-line options

```
./minecraft_voxel [options]
  --seed N            World seed
  --pos X Y Z         Start position (Y may be 'auto' = above the terrain)
  --look YAW PITCH    Camera orientation in degrees
  --orbit X Y Z D H A Look at (X,Y,Z) from D blocks away, H blocks higher, at angle A
  --time T            Time of day (0 sunrise, 0.25 noon, 0.5 sunset, 0.75 night)
  --distance N        Render distance in chunks (4..24)
  --clouds MODE       voxel | flat | off
  --coverage C        Fixed cloud coverage between 0 and 1
  --showcase          Flat world with every tree and block on display
  --screenshot F.png  Render offscreen, save the image and exit
  --size WxH          Capture size (default 1600x900)
  --bench N           Measure loading and frame time (N frames, offscreen)
  --video F.mp4       Record a video offscreen (needs ffmpeg)
  --frames N          Video length in frames (default 240)
  --fps N             Video frame rate (default 30)
  --anim MODE         orbit (with --orbit) | fly | timelapse
  --speed S           Degrees/s for orbit, blocks/s for fly, days per video for timelapse
```

For example, to photograph the seed-1234 village at sunset:

```bash
./minecraft_voxel --seed 1234 --orbit 52 40 -54 40 28 45 --time 0.47 --screenshot village.png
```

---

## The world

### Biomes

The terrain is built from several layers of Perlin noise:

- continentalness decides ocean or land;
- rolling hills;
- a mountain mask made with ridged noise;
- rivers that carve their beds;
- swamps that flatten the ground.

Each column's biome depends on its **temperature**, its **humidity** and a third
"weirdness" noise that makes the rarer biomes appear.

![Biome map](docs/img/mapa.jpg)

*A 2400×2400-block map of seed 1234 (`make map`). White squares are structures.*

| Biome | % of area | Surface | Trees | Structures |
|---|--:|---|---|---|
| Ocean | 18.0 | sand, gravel, clay | — | — |
| River | 3.4 | sand, gravel, clay | — | — |
| Beach | 9.1 | sand, gravel | palm | lighthouse, camp |
| Plains | 8.0 | grass and flowers | oak, bush | village, stone circle, camp, house |
| Forest | 6.4 | grass | oak, birch, big oak | house, ruins, watchtower, camp |
| Birch forest | 4.4 | grass | birch, tall birch | house, ruins, stone circle |
| Autumn forest | 1.5 | ochre grass | autumn oak | house, ruins, camp |
| Cherry grove | 2.7 | grass | cherry | pagoda, camp |
| Taiga | 7.4 | grass, podzol | spruce, pine | cabin, watchtower, camp |
| Snowy tundra | 8.5 | snow, frozen water | spruce | igloo, cabin |
| Desert | 4.7 | sand over sandstone | cactus, dead tree | pyramid, well, sandstone village |
| Badlands | 2.6 | red sand, banded terracotta | cactus, dead tree | ruins, well |
| Savanna | 7.3 | dry grass | acacia | village, camp, ruins |
| Jungle | 4.7 | grass, moss | jungle tree (2×2 trunk, vines), jungle bush | temple |
| Swamp | 2.2 | grass, mud | swamp oak, giant mushroom | witch hut |
| Mountains | 9.3 | stone, gravel, snowy peaks | spruce, pine | castle, watchtower |

Grass and leaf colours change with the biome. Underground there are clustered veins of
coal, iron, gold and diamond ore.

### Trees

There are 17 tree types. Each tree is grown with a deterministic random generator and
written in world coordinates, so a tree is **never cut off at a chunk border**.

![Trees](docs/img/arboles.jpg)

Oak · Big oak · Birch · Tall birch · Spruce · Pine · Jungle tree · Jungle bush · Acacia ·
Cherry · Palm · Swamp oak · Autumn oak · Dead tree · Bush · Giant mushroom · Cactus

### Blocks

There are 84 blocks: dirt, mud, moss, ores, terracottas, 7 woods and 11 leaf types,
bricks, stone bricks, glass, wool, hay, pumpkins, bookshelves, lanterns, crops, flowers…
All their textures are generated in the fragment shader on a 16×16 pixel grid.

![Blocks](docs/img/bloques.jpg)

### Structures

There is at most one structure per 112×112-block cell. Its type depends on the biome. It
is rotated to one of four directions, and it is skipped if the ground is too steep.

| | |
|:-:|:-:|
| ![Temple](docs/img/templo.jpg) | ![Pyramid](docs/img/piramide.jpg) |
| Jungle temple | Desert pyramid |
| ![Lighthouse](docs/img/faro.jpg) | ![Watchtower](docs/img/atalaya.jpg) |
| Coastal lighthouse | Mountain watchtower |
| ![Witch hut](docs/img/choza_bruja.jpg) | ![Igloo](docs/img/iglu.jpg) |
| Witch hut on stilts | Igloo in the tundra |
| ![Stone circle](docs/img/circulo.jpg) | ![Sunset](docs/img/nubes_atardecer.jpg) |
| Stone circle | Sunset |

| Structure | Description |
|---|---|
| **Village** | Two crossing streets with up to 16 plots: houses with furnished interiors, farms, a well and street lamps. The style depends on the biome: wood, wool or brick in temperate areas; sandstone in the desert; terracotta and acacia in the savanna; spruce in taiga and tundra. |
| **House / Cabin** | Standalone houses with gable or flat roofs. |
| **Watchtower** | Round stone tower with battlements and a lantern. |
| **Castle** | Curtain walls, four corner towers with conical roofs, a keep and a banner. |
| **Ruins** | Crumbling mossy walls and columns with rubble. |
| **Pyramid** | Stepped sandstone with terracotta bands and an inner chamber with gold and diamonds. |
| **Desert well** | Small sandstone well with four posts and a roof. |
| **Igloo** | Snow dome with an entrance tunnel, ice windows and a lantern. |
| **Witch hut** | Cabin on stilts in the swamp. |
| **Jungle temple** | Stepped mossy-stone pyramid with a stairway, chambers and vines. |
| **Stone circle** | Standing stones with lintels around a lantern. |
| **Lighthouse** | Red-and-white striped tower with a balcony and a lamp room. |
| **Camp** | Wool tents, a campfire and logs to sit on. |
| **Pagoda** | Three floors, each narrower than the one below, with eaves and lanterns. |

Village roads turn into plank bridges where they cross water. Trees do not grow on top of
structures.

### Sky and clouds

![Clouds](docs/img/nubes.jpg)

- **Voxel clouds** come in two layers: puffy cumulus (up to 5 levels with rounded edges)
  and high translucent stratus. The wind moves them and the coverage changes over time.
- The sky has a sun with a halo, a moon, stars and cirrus clouds.
- **Day/night cycle** with noon, sunset and night palettes. The fog follows the render
  distance and picks up the sun's colour near the horizon.
- **Lanterns**: the 32 nearest to the camera act as warm point lights, most visible at night.
- Plants and leaves sway in the wind, and the water is translucent with waves.

---

## Performance

`--bench` loads the world offscreen and measures rendering with a still camera. It then
simulates 600 frames flying in a straight line at sprint speed:

```bash
./minecraft_voxel --seed 1234 --distance 24 --bench 60 --size 2880x1800
```

Measured on the development Mac (Apple Silicon) at 2880×1800 with 4× MSAA, using seed 1234.
That seed spawns next to a mountain range, which is one of the heaviest areas:

| Render distance | Chunks | Vertex memory | Flying |
|--:|--:|--:|--:|
| 8 | 289 | 24 MB | ~210 FPS |
| 16 | 1089 | 113 MB | ~170 FPS |
| 24 | 2401 | 246 MB | ~125 FPS (14 of 600 frames over 16.7 ms) |

These techniques make it possible:

- **24-byte vertices** and **indexed quads**. Position is stored as `float`; normal,
  colour, UV, material and AO are bytes. One shared index buffer means 4 vertices per
  face instead of 6.
- **Faces grouped by direction**: only the faces of each chunk that can point towards the
  camera are sent to the GPU (`glMultiDrawElements`).
- **Plants in a separate mesh**: one quad per plane, drawn without back-face culling, and
  only in the 8 nearest chunks.
- **Two variants of the block shader.** Opaque terrain uses a version without `discard`,
  so the GPU can skip hidden pixels before shading them. Only plants and glass go through
  the version with `discard`, because they need cut-out silhouettes.
- **A time budget** of 4 ms per frame for generating and meshing chunks. An extra ring of
  chunks is generated without a mesh, so border chunks are never meshed twice.

---

## Code layout

```
include/            Headers
src/
  main.c            Command line, main loop (desktop and browser), screenshots, video, bench
  world.c           Chunks in a ring buffer, ring-by-ring loading, water
  terrain.c         Height noise, climate, biomes, decoration, showcase world
  trees.c           The 17 tree types and their distribution per biome
  structures.c      The 15 structures (rotatable frame, villages, houses…)
  blocks.c          Block and material tables (X-macros in blocks.h)
  noise.c           Hashing, 2D Perlin, fbm, ridged noise
  mesh.c            Chunk meshes: visible faces, ambient occlusion, plants, water
  shaders.c         GLSL: procedural textures, water, sky, clouds, UI
  renderer.c        Programs, frustum culling, draw order, point lights, screenshots
  clouds.c          The two voxel cloud layers
  lighting.c        Matrices and the light palette for each time of day
  camera.c          Movement, collisions, input (GLFW and browser pointer lock)
  ui.c              Menu, settings, HUD and pixel font
  image.c           PNG writer using zlib
web/shell.html      Web page that hosts the WebAssembly build
tools/
  worldmap.c        Biome map and structure list (no OpenGL needed)
  screenshots.sh    Re-renders the README images
  videos.sh         Re-records the README videos
```

Some design decisions:

- **Deterministic, seamless generation.** Trees and structures are described in world
  coordinates, but each chunk only writes the blocks that belong to it (`GenCtx` in
  `gen.h`). This works because the random numbers a feature uses never depend on what the
  chunk contains; per-block variation comes from a hash of the position.
- **Chunks in a ring buffer** indexed by `floorMod(cx, N)`. Crossing a chunk border only
  generates the new chunks. Blocks, water and biome are stored as `uint8_t` per chunk.
- **X-macro tables.** Blocks and materials are defined once in `blocks.h`. Material IDs are
  injected into the GLSL as `#define`s when the shaders are compiled.
- **One codebase for desktop and web.** The GLSL is shared: the header switches between
  `#version 330 core` and `#version 300 es`. The browser build only replaces the main loop
  (`emscripten_set_main_loop`), mouse capture (pointer lock) and screenshot saving
  (download).
- **Offscreen capture.** `--screenshot` and `--video` open a hidden window, render into a 4×
  MSAA framebuffer and wait for every chunk to load. They then save a PNG or pipe the frames
  into ffmpeg.
