CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS = -Isrc
LDLIBS = -lglut -lGLU -lGL -lm
ifeq ($(OS),Windows_NT)
LDLIBS = -lfreeglut -lopengl32 -lglu32 -lwinhttp -lbcrypt -lws2_32 -liphlpapi -lm
EXE = .exe
endif
.PHONY: all test test-zombies test-grapple test-integration clean
all: a_casa$(EXE)
a_casa$(EXE): src/main.c src/lan.c src/zombie_render.c src/grapple_render.c src/game.c src/world.c src/zombies.c src/grapple.c src/game.h src/zombies.h src/zombie_render.h src/grapple.h src/grapple_render.h src/lan.h
	$(CC) $(CPPFLAGS) $(CFLAGS) src/main.c src/lan.c src/zombie_render.c src/grapple_render.c src/game.c src/world.c src/zombies.c src/grapple.c -o $@ $(LDLIBS)
test: test-grapple test-zombies tests/test_game.c src/game.c src/world.c src/game.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG tests/test_game.c src/game.c src/world.c -o test_game$(EXE) -lm
	./test_game$(EXE)
clean:
	$(RM) a_casa a_casa.exe test_game test_game.exe test_zombies test_zombies.exe test_integration test_integration.exe test_grapple test_grapple.exe test_lan test_lan.exe test_waves test_waves.exe test_hybrids test_hybrids.exe test_update test_update.exe

test-zombies: tests/test_zombies.c src/game.c src/world.c src/zombies.c src/grapple.c src/zombies.h src/game.h src/grapple.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG tests/test_zombies.c src/game.c src/world.c src/zombies.c src/grapple.c -o test_zombies$(EXE) -lm
	./test_zombies$(EXE)

test-integration: tests/test_integration.c src/main.c src/lan.c src/zombie_render.c src/grapple_render.c src/game.c src/world.c src/zombies.c src/grapple.c src/game.h src/zombies.h src/zombie_render.h src/grapple.h src/grapple_render.h src/lan.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG tests/test_integration.c src/lan.c src/zombie_render.c src/grapple_render.c src/game.c src/world.c src/zombies.c src/grapple.c -o test_integration$(EXE) $(LDLIBS)
	./test_integration$(EXE)

test-grapple: tests/test_grapple.c src/game.c src/world.c src/zombies.c src/grapple.c src/game.h src/zombies.h src/grapple.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG tests/test_grapple.c src/game.c src/world.c src/zombies.c src/grapple.c -o test_grapple$(EXE) -lm
	./test_grapple$(EXE)

.PHONY: test-lan
test: test-lan
test-lan: tests/test_lan.c src/lan.c src/game.c src/world.c src/zombies.c src/grapple.c src/lan.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG $(filter %.c,$^) -o test_lan$(EXE) $(if $(EXE),-lws2_32 -liphlpapi) -lm
	./test_lan$(EXE)

.PHONY: test-waves
test: test-waves
test-waves: tests/test_waves.c src/game.c src/world.c src/zombies.c src/grapple.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG $^ -o test_waves$(EXE) -lm
	./test_waves$(EXE)

a_casa$(EXE) test-integration: src/fists.inc
a_casa$(EXE) test-integration test-zombies test-grapple test-lan: src/melee.inc
.PHONY: test-hybrids
test: test-hybrids
test-hybrids: tests/test_hybrids.c src/lan.c src/game.c src/world.c src/zombies.c src/grapple.c src/melee.inc
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG $(filter %.c,$^) -o test_hybrids$(EXE) $(if $(EXE),-lws2_32 -liphlpapi) -lm
	./test_hybrids$(EXE)
a_casa$(EXE) test-integration: src/lighting.inc
a_casa$(EXE) test-integration test-lan test-hybrids: src/versus.inc
a_casa$(EXE) test-integration: src/updater.inc src/update.h
.PHONY: test-update
test: test-update
test-update: tests/test_update.c src/update.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG tests/test_update.c -o test_update$(EXE)
	./test_update$(EXE)
a_casa$(EXE) test-integration: src/loadout.inc
a_casa$(EXE) test-integration: src/spectator.inc
