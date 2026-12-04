# HyperVox

HyperVox is a small, first-person voxel sandbox written in C++20. Explore a
procedurally generated world, mine blocks, and build with the nine-block hotbar.
The game uses a native software renderer and X11; no game engine or external
asset downloads are required.

Block colors are loaded from [`textures/blocks.ppm`](textures/blocks.ppm), then
turned into repeating pixel textures by the renderer. Faces are lit with
directional sunlight and ambient fill, with distance fog to soften the horizon.

## Build

### Linux (Debian or Ubuntu)

Install a C++ compiler, CMake, and the X11 development headers:

```sh
sudo apt install build-essential cmake libx11-dev
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

### Windows

Install CMake and a C++ compiler such as Visual Studio 2022 with the **Desktop
development with C++** workload, then run these commands from a Developer
PowerShell:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### GitHub Actions

Push a branch, open a pull request, or manually run the workflow to build and
run the headless gameplay checks on both Linux and Windows. Each run also
uploads downloadable Linux and Windows game binaries. The workflow is in
[`.github/workflows/build.yml`](.github/workflows/build.yml).

Run the game from a desktop session:

```sh
./build/hypervox
```

On Windows, run `build\Release\hypervox.exe`.

Run the headless gameplay checks without opening a window:

```sh
ctest --test-dir build --output-on-failure
# or: ./build/hypervox --self-test
```

## Controls

- **W / A / S / D**: move
- **Space**: jump
- **Shift**: sprint
- **Mouse**: look around
- **Left click**: mine the block under the crosshair
- **Right click**: place the selected block
- **1–9 / mouse wheel**: select a hotbar block
- **Escape**: release the mouse; press Escape again to quit
- **F1**: show or hide the controls
