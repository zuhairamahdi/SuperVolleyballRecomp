# Super Volleyball Recomp

An experimental Linux x86-64 port of the Sega Genesis cartridge with serial
`GM T-30016 -00`. The build recompiles the 68000 boot and interrupt routines.
The runner interprets the game's stack-switching task code and Z80 audio driver.

## Build on Linux

Install Git, CMake 3.24 or newer, Ninja, Python 3.11 or newer, a C/C++ compiler,
pkg-config, and the SDL2 and OpenGL development packages. Initialize the pinned
dependencies from the repository root.

```sh
git submodule update --init --recursive
```

Place your own matching 262,144-byte cartridge dump at `game/game.bin`.
Its CRC32 is `85102799`. The ROM is required at build and run time.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target SuperVolleyballRecomp
./run.sh
```

## Play

Use the arrow keys to move, Enter for Start, and Z, X, and C for the Genesis
A, B, and C buttons.

```sh
./run.sh --widescreen 16:9
```

The 16:9 renderer shows more of the arena without horizontally stretching the
game pixels. It keeps the scoreboard and menus centered and retains player
sprites beyond the original screen edges. Use `--widescreen off` for the
original view.

The engine and launcher retain their respective upstream licenses.
