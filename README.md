# EnginedLifeCPP

C++ port of [The Life Engine](https://github.com/MaxRobinsonTheGreat/LifeEngine) by Max Robinson, with added features.

Licensed under GPL-3.0, see LICENSE.

## Build (Ubuntu)
    sudo apt install build-essential cmake ninja-build git doctest-dev nlohmann-json3-dev nodejs \
        libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev libgl1-mesa-dev
    cmake --preset release
    cmake --build --preset release
    ctest --preset release

The first configure downloads raylib 5.5, Dear ImGui and rlImGui. To build without the window, add `-DLE_APP=OFF`.

## Run
    build/release/src/app/le_app
    build/release/src/app/le_app --load reference/dist/assets/worlds/ComputerZoo.json --speed max

The panel on the right has the brushes, world, seed, save and load, evolution controls and statistics.

The World tab has "Wrap around X" and "Wrap around Y", which join the left and right sides, or the top and bottom. Organisms, eyes and every cell action then reach across those edges. Turning one off kills the organisms lying across that edge. The headless runner takes `--set wrapX=true` and `--set wrapY=true`.

The creature editor (X, or the Editor button) is a floating window. Paint an organism with the left button, erase with the right, and click an eye to turn it. It can copy an organism from the world, drop copies into it, reset the world with it, and save or load organism files.

In the graphs, drag to zoom, double click to see everything again, and click a name to hide its line.

| Key or mouse | Action |
|---|---|
| Left / right button | paint / erase with the brush |
| Middle drag, arrow keys | move around (left drag with the drag tool) |
| Wheel | zoom |
| F D G S | food, wall, kill and drag tools |
| X | creature editor |
| Z | click an organism to copy it into the editor |
| C | drop the edited organism into the world |
| Space | pause / run |
| . | one tick |
| + - | faster / slower |
| M | maximum speed on / off |
| H | draw the world on / off |
| Q | show / hide the panel |
| A | fit the grid to the window |
| B | clear all walls |
| R | reset the world |
| F11 | full screen |
| Ctrl+Q | quit |

`le_app --help` lists the options. On high-resolution screens try `--ui-scale 1.5`. The window needs OpenGL 3.3, and X11 or XWayland.

Headless run: `build/release/src/cli/le_cli run --ticks 3000` (add `--random-orgs 100` to start with random creatures).

World rules are set with `--set name=value` (JavaScript setting names), `--zones SEED` and `--walls SEED`.
`--load world.json` and `--save world.json` read and write the same files as the JavaScript game.

For the fastest build, run `tools/pgo.sh` (GCC). The result is `build/pgo/src/cli/le_cli`; run the script again after changing code.

Node is only needed for the tests that compare against the JavaScript. See PORT_PLAN.md for progress.
