CC ?= cc
WINCC ?= x86_64-w64-mingw32-gcc
NASM ?= nasm
WARNINGS = -Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes
FLAGS = -std=c11 -O2 $(WARNINGS) -Isrc
WINDOW = src/main.c src/playback.c src/music.S
CORE = src/arena.c src/dialogue.c src/health.c src/battle.c src/render.c src/audio.c
DEPS = src/fill.h src/arena.h src/render.h src/dialogue.h assets/dialogue_sprites.h \
       src/health.h src/battle.h src/audio.h assets/fonts.h assets/pcm.h assets/sprites.h assets/hud.h
WINLIBS = -Lvendor/raylib -lraylib -lopengl32 -lgdi32 -lwinmm -static -mwindows -s

.PHONY: windows linux test test-asm test-sanitize video clean
windows: build/SansBattle.exe

build:
	mkdir -p build

build/fill.obj: src/fill.asm | build
	$(NASM) -f win64 $< -o $@

build/fill.o: src/fill.asm | build
	$(NASM) -f elf64 $< -o $@

build/SansBattle.exe: $(WINDOW) src/playback.h assets/megalovania.ogg $(CORE) $(DEPS) build/fill.obj \
                       vendor/raylib/libraylib.a vendor/raylib/raylib.h | build
	$(WINCC) $(FLAGS) -DUSE_ASM -Ivendor/raylib $(WINDOW) $(CORE) build/fill.obj $(WINLIBS) -o $@

linux: build/SansBattle

build/SansBattle: $(WINDOW) src/playback.h assets/megalovania.ogg $(CORE) $(DEPS) | build
	$(CC) $(FLAGS) $(WINDOW) $(CORE) $$(pkg-config --cflags --libs raylib) -lm -o $@

build/replay: tests/replay.c $(CORE) $(DEPS) | build
	$(CC) $(FLAGS) $(CORE) $< -lm -o $@

test: build/replay
	$(CC) $(FLAGS) $(CORE) tests/test.c -lm -o build/tests
	./build/tests
	./build/replay
	./build/replay --demo
	./build/replay --spare

test-asm: build/fill.o
	$(CC) $(FLAGS) -DUSE_ASM $(CORE) tests/test.c $< -lm -o build/tests_asm
	./build/tests_asm
	$(CC) $(FLAGS) -DUSE_ASM $(CORE) tests/replay.c $< -lm -o build/replay_asm
	./build/replay_asm
	./build/replay_asm --demo
	./build/replay_asm --spare

test-sanitize: | build
	$(CC) -std=c11 $(WARNINGS) -Isrc -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer \
	    $(CORE) tests/test.c -lm -o build/tests_sanitize
	./build/tests_sanitize

ENDING ?= --spare
video: SHELL := /bin/bash
video: .SHELLFLAGS := -eo pipefail -c
video: build/replay
	./build/replay --video build/audio.raw $(ENDING) | \
	    ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgba -s 640x480 \
	    -framerate 30 -i - -vf scale=1280:960:flags=neighbor -pix_fmt yuv420p \
	    -c:v libx264 -preset fast -crf 13 -threads 5 build/frames.mp4
	ffmpeg -loglevel error -y -i build/frames.mp4 -f s16le -ar 24000 -ac 1 -i build/audio.raw \
	    -stream_loop -1 -i assets/megalovania.ogg \
	    -filter_complex "[1:a]aresample=48000,pan=stereo|c0=c0|c1=c0[sfx];[2:a]volume=0.30[bg];[sfx][bg]amix=inputs=2:duration=first:normalize=0[out]" \
	    -map 0:v -map "[out]" -c:v copy -c:a aac -b:a 192k -movflags +faststart build/SansBattle.mp4

clean:
	rm -rf build

BENCH = build/fill_o0.o build/fill_o2.o build/fill_o3.o
.PHONY: bench bench-c
build/fill_o%.o: tests/fill_c.c src/fill.h | build
	$(CC) -std=c11 $(WARNINGS) -Isrc -O$* -DFILL_NAME=fill_o$* -c $< -o $@

bench-c: $(BENCH)
	$(CC) $(FLAGS) tests/bench.c $(BENCH) -o build/bench_c
	./build/bench_c

bench: $(BENCH) build/fill.o
	$(CC) $(FLAGS) -DUSE_ASM tests/bench.c $(BENCH) build/fill.o -o build/bench
	./build/bench
