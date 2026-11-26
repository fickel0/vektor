RAYLIB_TAG := 6.2
RAYLIB     := vendor/raylib
CFLAGS     := -std=gnu11 -O2 -Wall -Isrc -Ivendor/opensans -I$(RAYLIB)/src
LDLIBS     := -lm -lpthread -ldl -lX11

SRC := $(wildcard src/*.c)
BIN := build/vektor

build: $(BIN)

help:
	@echo "make build   compile build/vektor (default; fetches raylib on first run)"
	@echo "make run     build and run"
	@echo "make clean   delete build/"

run: $(BIN)
	./$(BIN)

$(RAYLIB)/src/Makefile:
	git clone --depth 1 --branch $(RAYLIB_TAG) https://github.com/raysan5/raylib.git $(RAYLIB)

$(RAYLIB)/src/libraylib.a: $(RAYLIB)/src/Makefile
	$(MAKE) -C $(RAYLIB)/src PLATFORM=PLATFORM_DESKTOP GLFW_LINUX_ENABLE_WAYLAND=FALSE

$(BIN): $(SRC) $(wildcard src/*.h) $(RAYLIB)/src/libraylib.a
	@mkdir -p build
	$(CC) $(CFLAGS) $(SRC) $(RAYLIB)/src/libraylib.a $(LDLIBS) -o $@

clean:
	rm -rf build

.PHONY: help build run clean
