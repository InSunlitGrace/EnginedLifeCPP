# EnginedLifeCPP

C++ port of [The Life Engine](https://github.com/MaxRobinsonTheGreat/LifeEngine) by Max Robinson, with added features.

Licensed under GPL-3.0, see LICENSE.

## Build (Ubuntu)
    sudo apt install build-essential cmake ninja-build git doctest-dev nlohmann-json3-dev nodejs \
        libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev libgl1-mesa-dev
    cmake --preset release
    cmake --build --preset release
    ctest --preset release

The first configure downloads raylib 5.5. To build without the window, add `-DLE_APP=OFF`.

## Run
    build/release/src/app/le_app
    build/release/src/app/le_app --load reference/dist/assets/worlds/ComputerZoo.json --speed max

| Key or mouse | Action |
|---|---|
| Space | pause / run |
| . | one tick |
| + - | faster / slower |
| M | maximum speed on / off |
| R | reset the world |
| Wheel | zoom |
| Drag, arrow keys | move around |
| F | fit the grid to the window |
| F11 | full screen |
| H | help |
| Ctrl+Q | quit |

`le_app --help` lists the options. It needs OpenGL 3.3, and X11 or XWayland.

Headless run: `build/release/src/cli/le_cli run --ticks 3000` (add `--random-orgs 100` to start with random creatures).

World rules are set with `--set name=value` (JavaScript setting names), `--zones SEED` and `--walls SEED`.
`--load world.json` and `--save world.json` read and write the same files as the JavaScript game.

For the fastest build, run `tools/pgo.sh` (GCC). The result is `build/pgo/src/cli/le_cli`; run the script again after changing code.

Node is only needed for the tests that compare against the JavaScript. See PORT_PLAN.md for progress.
