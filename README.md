# EnginedLifeCPP

A C++ port of [The Life Engine](https://thelifeengine.net/), an evolution simulator by Max Robinson, with added features. It runs as an application on Linux.

The JavaScript version with these added features is at [InSunlitGrace/EnginedLife](https://github.com/InSunlitGrace/EnginedLife). The original is at [MaxRobinsonTheGreat/LifeEngine](https://github.com/MaxRobinsonTheGreat/LifeEngine). The Sticky (honey) cell of the JavaScript version is not part of this port.

## Download
Get the x86_64 AppImage from the [releases page](https://github.com/InSunlitGrace/EnginedLifeCPP/releases), then:

    chmod +x EnginedLife-*-x86_64.AppImage
    ./EnginedLife-*-x86_64.AppImage

If it fails because FUSE is missing, add `--appimage-extract-and-run`.

### Build system of releases
- The current release, 0.1.0, was built on **Ubuntu 22.04 LTS**.
- Future releases will be built on **Ubuntu 26.04 or newer, when available**, and each release will mention the system it was built on. A release may not run on systems older than the one it was built on.

## Differences from the JavaScript version
**Releases from 1.0.0 onwards will not necessarily behave the same as the JavaScript version.** Rules, behaviour and the save format may change.

## Save compatibility (plan)
Versions are written as major.minor.patch.

| Versions | Saves open in each other | Same behaviour |
|---|---|---|
| Same major and minor (1.3.1 and 1.3.10) | yes | yes |
| Same major only (1.1 and 1.3) | yes | not necessarily |
| Different major (0.9 and 1.1) | no | not necessarily |

- 0.1.0 does not yet record or check a version number in saves. Saves without one are planned to count as 0.x.
- 0.1.0 reads and writes the same files as the JavaScript version, without Sticky cells. The JavaScript version has no wrap around, so worlds using it will not behave the same there.

## Build from source (Ubuntu)
    sudo apt install build-essential cmake ninja-build git doctest-dev nlohmann-json3-dev \
        libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev libgl1-mesa-dev
    cmake --preset release
    cmake --build --preset release
    ctest --preset release

The first configure downloads raylib 5.5, Dear ImGui and rlImGui. To build without the window, add `-DLE_APP=OFF`.

## Run
    build/release/src/app/le_app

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
`--load world.json` and `--save world.json` read and write world files.

For the fastest build, run `tools/pgo.sh` (GCC). The result is `build/pgo/src/cli/le_cli`; run the script again after changing code.

The tests are in the repository, but not in the source archives of releases. To build from such an archive, leave out `doctest-dev` and the `ctest` step.

## Thanks
A heartfelt thank you to [MaxRobinsonTheGreat](https://github.com/MaxRobinsonTheGreat), Max Robinson, the creator of the original [thelifeengine.net](https://thelifeengine.net/). Without him and his work, this would never have been possible in the first place.

## Licence
GPL-3.0, see LICENSE.
