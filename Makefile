# Makefile - Voxel World (C + OpenGL 3.3 + GLFW)
# Probado en macOS con GLFW instalado vía Homebrew.

CC      ?= clang
CFLAGS  ?= -O2
CFLAGS  += -std=c11 -Wall -Wextra -Iinclude -MMD -MP

UNAME := $(shell uname -s)
ifeq ($(UNAME),Darwin)
  BREW_PREFIX := $(shell brew --prefix 2>/dev/null || echo /usr/local)
  CFLAGS  += -I$(BREW_PREFIX)/include
  LDFLAGS += -L$(BREW_PREFIX)/lib -lglfw -framework OpenGL -framework Cocoa -framework IOKit -lz
else
  LDFLAGS += -lglfw -lGL -lm -lz
endif

TARGET   = minecraft_voxel
BUILD    = build
SRC      = $(wildcard src/*.c)
OBJ      = $(SRC:src/%.c=$(BUILD)/%.o)

# Herramienta de mapas: solo necesita la generación del mundo (sin OpenGL)
MAP_TOOL = $(BUILD)/worldmap
MAP_SRC  = tools/worldmap.c src/noise.c src/terrain.c src/trees.c src/structures.c src/blocks.c src/image.c

.PHONY: all run clean map screenshots videos web serve install-deps help

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDFLAGS)

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $(BUILD)

$(MAP_TOOL): $(MAP_SRC) | $(BUILD)
	$(CC) $(CFLAGS) $(MAP_SRC) -o $@ -lz -lm

run: $(TARGET)
	./$(TARGET)

map: $(MAP_TOOL)
	./$(MAP_TOOL) --seed 1234 --size 3072 --scale 3 --out worldmap.png --stats

# Regenera las imágenes del README (ver tools/screenshots.sh)
screenshots: $(TARGET) $(MAP_TOOL)
	./tools/screenshots.sh

# Vídeos de docs/ (necesita ffmpeg; ver tools/videos.sh)
videos: $(TARGET)
	./tools/videos.sh

# ============ VERSIÓN WEB (Emscripten -> WebAssembly + WebGL 2) ============
WEB_OUT   = $(BUILD)/web
WEB_FLAGS = -O3 -std=gnu11 -Iinclude \
            -sUSE_GLFW=3 -sUSE_ZLIB=1 \
            -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 \
            -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=268435456 -sMAXIMUM_MEMORY=2147483648 \
            -sENVIRONMENT=web -sFORCE_FILESYSTEM=1 \
            -sDEFAULT_LIBRARY_FUNCS_TO_INCLUDE='$$UTF8ToString' \
            --shell-file web/shell.html

web: $(WEB_OUT)/index.html

$(WEB_OUT)/index.html: $(SRC) $(wildcard include/*.h) web/shell.html
	mkdir -p $(WEB_OUT)
	emcc $(WEB_FLAGS) $(SRC) -o $@

serve: web
	python3 -m http.server 8080 --directory $(WEB_OUT)

clean:
	rm -rf $(BUILD) $(TARGET)

install-deps:
	brew install glfw

help:
	@echo "make              Compilar"
	@echo "make run          Compilar y ejecutar"
	@echo "make map          Generar un mapa de biomas (worldmap.png)"
	@echo "make screenshots  Regenerar las imágenes de docs/"
	@echo "make videos       Regenerar los vídeos y GIF de docs/ (ffmpeg)"
	@echo "make web          Compilar la versión web en build/web (emscripten)"
	@echo "make serve        Compilar la versión web y servirla en http://localhost:8080"
	@echo "make clean        Borrar binarios"
	@echo "make install-deps Instalar GLFW con Homebrew"

-include $(OBJ:.o=.d)
