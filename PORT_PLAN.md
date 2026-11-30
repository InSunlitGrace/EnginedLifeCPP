# Life Engine: C++ port plan (Ubuntu/Linux desktop app)

## How to use this file
One part per session. Start a session with this file, the repo (or only the files the part lists) and "Do Part N".
At the end of a part: tests pass, commit, tick the box and add notes under Status.
Source of truth: the JS game with all patches up to seasons-table.patch (about 5200 lines).

## Excluded: Sticky (honey) cell
Do not port the Sticky cell, glue bonds, group movement, `Glue.js` or the glue settings.
- Organisms always move and rotate on their own, as before glue was added.
- Parity: the Node harness removes `sticky` from both the living and the full cell-type lists, so random type picks match, and the C++ list keeps the same order without it (13 living types).
- Loading JS saves: drop sticky cells and ignore glue settings. Skip an organism with no cells left, and report what was dropped.

## Stack
| Need | Choice | Why |
|---|---|---|
| Language / build | C++20, CMake + Ninja | |
| Window, GPU | raylib (OpenGL) | small, simple on Linux |
| UI | Dear ImGui + rlImGui | floating, resizable, collapsible windows built in |
| Charts | ImPlot | fast live plots, ImGui tables beside them |
| Saves | nlohmann/json | reads the JS save files |
| Tests | doctest, plus JS parity | |

Pin every dependency to a release tag (FetchContent).

## Layout
    src/core/   simulation only, no raylib or ImGui
    src/app/    window, rendering, UI
    src/cli/    headless runner and benchmark
    tests/      unit tests, parity scripts

## Performance design (decide now, hard to retrofit)
- Grid: flat arrays indexed r*cols+c. `uint8_t type[]`, `uint32_t owner[]`, `uint16_t cellIdx[]`. Food age and zone values in separate arrays, so hot data stays small.
- A one-cell out-of-bounds border, so rays and neighbour checks need no bounds test. Body placement still checks bounds.
- Cells are plain structs dispatched by `switch` on an enum. No virtual calls or per-cell heap objects.
- Organisms live in a pool with a free list, referenced by index+generation. Update order is a separate list of indices; dead ones are removed in one compaction pass.
- Small bodies stored inline (about 8 cells), larger ones in pooled storage. No allocation inside a tick once warm.
- Skip passive cells (mover, armor) using a per-organism list of active cells, kept in body order.
- Rendering: upload cell types as a texture and colour them with a palette shader. Only changed rows are re-uploaded. Zones are a second texture. Camera does zoom and pan.
- Simulation on its own thread; the UI sends commands through a queue and reads a snapshot once per frame.
- Flags: `-O3 -march=native -flto -ffp-contract=off`, then profile-guided optimisation. No `-ffast-math` (it breaks parity). Drop `-march=native` for builds shared with other machines.

    struct CellRef{uint32_t org; uint16_t idx;};
    inline size_t at(int c,int r) const{return size_t(r+1)*(cols+2)+c+1;}

## Verification: parity with the JS
- Use the same mulberry32 generator and make random calls in exactly the JS order, including short-circuit cases.
- Node script and C++ CLI both print a hash every 100 ticks (grid types, organism positions, food, damage). Same seed and settings must match.
- Replicate order-dependent behaviour: organism order, body cell order, food rot's insertion order, species naming if it draws random numbers.
- Keep JS bugs during the port (move_range mutation biased downward, random generator layer 4 never spawning). Fix them afterwards, in both or behind a flag.
- Perlin maps: compare with a tolerance, or load them from a save, if the last digits differ.
- Faster changes that alter random call order (e.g. sampling when a producer next fires instead of rolling every tick) go behind a `fast mode` flag after parity is complete.

## Parts
Size: S fits a short session, M a normal one, L should be split if tokens are low.

- [x] **0. Baseline (S)**: CMake skeleton; Node headless script that runs a seed, prints hashes and ticks/s. Record numbers for small and large grids.
      JS: WorldEnvironment, Random, Hyperparameters. Done: baseline numbers saved.
- [x] **1. Foundations (S)**: RNG, grid, cell enum, directions, neighbours, hyperparameters struct.
      JS: Grid/, CellStates, Directions, Random. Done: unit tests; RNG matches JS.
- [x] **2. Life cycle (L)**: organism pool, anatomy, mouth, producer, mover, eating, movement, rotation, reproduction, death, species counts.
      JS: Organism, Anatomy, BodyCell. Done: parity with mutation off, and with mouth, producer and mover mutating.
- [x] **3. Original behaviour (M)**: killer, armor, eye, brain (including brain mutation), random organism generator.
      Mutation can pick any of the 13 types, so parity here restricts the type list to implemented ones in both programs.
- [x] **4. Added cells A (M)**: healer, scavenger, parasite, kamikaze, transporter, kin rule.
- [x] **5. Added cells B (S)**: drill and armor durability, regrower. Done: full-type parity.
- [x] **6. World rules (M)**: food drop, rot, seasons (multiplier), meteors, fertility and mutation zones, Perlin.
      JS: WorldRules, ZoneMaps, Perlin. Done: parity with every rule on.
- [x] **7. Data (M)**: fossil record, world/organism/controls save and load compatible with JS files.
- [x] **8. Speed pass (M)**: perf profiling, memory layout, PGO, fast mode. Done: hashes unchanged in parity mode; speed compared with Part 0.
- [x] **9. Window (M)**: raylib app, palette shader, zoom/pan, pause, speed, max-speed mode, simulation thread.
- [x] **10. Controls (L)**: sidebar with all sections and per-cell rules, seed controls, brushes (shape, size, intensity), zone overlays, file dialogs.
- [x] **11. Creature editor (M)**: floating window, any grid size, paint, rotate, brain table, load/save/drop.
- [x] **12. Stats (M)**: population, species, mutation and organism-structure plots, plus the cell contribution table.
- [ ] **13. Release (S)**: icons, .desktop file, community creations, .deb through CPack or an AppImage.
- [ ] **14. Optional**: many headless worlds in parallel (easy, one per core). Multithreading one world (checkerboard chunks) is hard, changes results, and is worth it only if profiling shows a need.

## Setup on Ubuntu
    sudo apt install build-essential cmake ninja-build git libasound2-dev libx11-dev libxrandr-dev libxi-dev libgl1-mesa-dev libglu1-mesa-dev libxcursor-dev libxinerama-dev libwayland-dev libxkbcommon-dev doctest-dev nodejs nlohmann-json3-dev

## Code style
No spaces around = + - * / in code.

## Status
(notes per finished part: commit, deviations, benchmark numbers)

### Parts 0 and 1
- Build: `cmake --preset release`, `cmake --build --preset release`, `ctest --preset release`. `debug` adds sanitizers. All tests pass in both.
- JavaScript tools: `tools/jsref/run.js` (hashes, speed), `bench.sh`, `foundations.js`. They load `reference/src` directly and need no npm packages. Baseline: `docs/baseline.md`.
- C++: `src/core/` has rng, cells (with restrictable type lists), directions (body rotation too), neighbors, hyperparams, grid, hash. `le_cli` only has the `foundations` command so far.
- Grid: `index(c,r)` includes the border; types may be read one step outside. Zones are `uint16_t` hundredths (the JavaScript rounds them to 2 decimals), exposed as `double`.
- Grid hash and every JavaScript iteration go column by column (c outer, r inner), although C++ storage is row by row.
- Neighbor settings are a `NeighborSet` enum. Save loading (Part 7) must map the JavaScript arrays to it.

### Notes for Part 2
- Add a `run` command to `le_cli` with the same options and output line as `run.js`. `organismHash` in `tools/jsref/common.js` defines the field order. Add a parity test with `--no-mutation`.
- Creating a species draws one random number (its name), including in OriginOfLife.
- Keep organisms in update order. Newborns are first updated on the next tick (checked in Node). An organism killed after its turn stays in the list, and counts toward maxOrganisms, until the next tick removes it.
- Food age tracking (Part 6) needs insertion order; it is not in the grid yet.

### Part 2
- `le_cli run` takes the same options as `run.js` and prints the same lines, which now include the living species count. It rejects cell types and settings that are not ported.
- Core: `organism` (BodyCell, Anatomy, Organism), `species`, `world` (tick, add, reset), `life.cpp` (update, reproduce, mutate, die, move, rotate), `behaviours.cpp` (mouth, producer).
- Organisms sit in a `std::deque` pool with a free list. The grid owner id is the pool slot. A slot is reused only after its dead organism is removed.
- Living organisms are always inside the grid, so behaviours skip bounds checks. Save loading and later parts (cells breaking off the centre) must keep this true.
- 12 tests pass in release and debug (sanitizers). Speed: see `docs/baseline.md`.

### Notes for Part 3
- Add each new type to `kPorted` in `src/cli/run.cpp`, new settings to `set()`, and parity cases to `tests/CMakeLists.txt`.
- Hooks are marked "Part 3" in `life.cpp`: brain decision before moving, and the brain mutation branch. The JavaScript calls `brain.mutate()` there only for organisms with eyes.
- `addRandomizedCell` calls `brain.randomizeDecisions()` before adding the first eye. `Anatomy::addRandomized` only draws the eye direction, so the brain draw must come first.
- Offspring copy the brain only if the parent is a mover with eyes.
- Cells can break off from Part 5 on: the cell loop in `World::update` and the grid's cell index then need care.
- `World::spawn` is for tests and the editor. The generator needs the brain, so it belongs to this part.

### Parts 3 to 5
- All 13 cell types work. Parity holds with default settings and in the `all_*` cases in `tests/CMakeLists.txt`. 19 tests pass in release and debug (sanitizers).
- New core files: `brain`, `generator`. `behaviours.cpp` has every cell's action; harm, losing and regrowing cells are in `life.cpp`.
- `BodyCell::wear` is armor damage taken or drill damage dealt. `fresh()` gives the copy used for offspring and regrowth.
- The cell loop in `World::update` relies on a body only changing, during its own turn, by the acting drill breaking off or a regrower appending. A new behaviour that changes this must revisit the loop.
- Grid cell indices are kept correct (`reindex`), and drills use them to find the armor cell.
- A body can lose its centre cell, so the centre may leave the grid. Body cells never do.
- `World::spawn` copies a prototype like dropping an organism in the JavaScript (brain only for sighted movers). `--random-orgs N` uses it with the generator.
- The life hash now covers brains, lost cells and cell counters. Sightings of nothing outside the world are not stored in C++ and are not counted in the hash.
- Eye range is a plain number. The JavaScript UI can turn it into text, which makes `lookRange+1` join strings there. That was not copied.

### Notes for Part 6
- Add food drop, rot, seasons, meteors and their settings to `set()` in `src/cli/run.cpp`. `produce` has the hook for seasons.
- Food rot needs insertion order. All food changes go through `grid_.set` (mouth, scavenger, producer, blasts) or `changeCell` (death, erase, draw, setCell), so track ages in one shared place.
- Meteors must kill through `die`. `kamikaze` blasts can chain during it.
- Order in `step`: organisms, removal, food drop, meteor, rot, tick count, statistics.

### Part 6
- New core files: `rules.cpp` (food drop, rot, seasons, meteors, zone maps, noise walls), `noise`, `stats.hpp`.
- All new food goes through `World::setFood`, so rot knows its age and order.
- Parity holds with every rule on, including Perlin zones and walls (`parity_rules_*`). No tolerance was needed on the test machine.

### Part 7
- `src/io` (library `le_io`) reads and writes JavaScript world, organism and control files. JSON library: nlohmann.
- Loading follows the JavaScript: numbers given as text are accepted, a list or object where a value belongs is ignored, sticky cells are dropped and reported.
- Settings far outside their range are capped (a community world uses -999999999999). Food counts are 64-bit for the same reason.
- Saves leave out glue settings and the JavaScript's internal organism ids. Either program loads the other's saves and continues identically.
- Species names now match the JavaScript exactly (the last digit could differ before).
- Loading does not restore the random generator's position or food ages, in either program.

### Part 8
- Profiled with valgrind's callgrind (`perf` was not available). At these grid sizes the data fits in the CPU caches, so instruction cost matters more than layout.
- Changes: `OrganismPool` (fixed blocks) instead of `std::deque`, cell positions computed only by cells that need them, no bounds tests when drawing living bodies, integer `Rng::below`. About 1.3x to 1.4x faster, hashes unchanged.
- `tools/pgo.sh` makes a profile-guided build: usually a few percent more, sometimes nothing.
- Tried and dropped: storing small bodies inside the organism (no gain).
- No fast mode: replacing the random generator with a nearly free one gained only about 4% to 14%, which is not worth losing parity. Revisit if later profiles differ.

### Notes for Part 9
- The window needs only `le_core` and `le_io`. `Grid::types()` is the array to upload, including its border.
- `World` is not thread safe: the simulation thread owns it.
- `World::history()` has the samples for the Part 12 plots.

### Part 9
- `src/sim` (library `le_sim`, no window code): `Runner` ticks the world on its own thread. The UI sends commands with `post`, asks for a frame with `requestFrame` and copies it with `takeFrame` (changed rows only).
- `src/app`: raylib 5.5. The grid is a one-byte-per-cell texture (type, plus eye direction) coloured by a palette shader. `view.hpp` holds the camera.
- Dear ImGui is not added yet. The status bar and help use raylib text.
- The zone texture moves to Part 10, with the overlays.
- Zoomed out below one pixel per cell, some cells are not drawn (nearest sampling).
- `World::spawn` now checks the space facing up, which is how it draws (as the JavaScript does). Before, a rotated prototype could be placed over other cells.
- Tested on a virtual display with software OpenGL, not on a real GPU. The thread sanitizer reported nothing on the runner tests.

### Notes for Part 10
- Change the world only through `Runner::post`. Anything the sidebar displays should be added to `FrameInfo`.
- Left drag currently pans. Brushes will take the left button.
- Zones need a second array in `Frame` and a second texture sampler.

### Part 10
- Dear ImGui 1.92.5 with rlImGui (pinned commit), fetched by CMake. `src/app`: `sidebar` (all controls), `file_dialog`, `grid_renderer` (second texture for the zone maps).
- `src/sim/session` holds every control action without any window code, so the tests cover it. The interface thread owns a copy of the settings and sends it with `apply`.
- `src/core/brush` paints like the JavaScript brushes. Intensity uses a separate generator, so painting does not move the simulation's random sequence by itself.
- Numbers reach the simulation only when an edit is finished and are limited to the panel's ranges. Values from loaded files stay as they are until edited.
- Differences from the JavaScript: no grid cell size setting (zoom instead), speed up to 1000 or unlimited, A fits the view, R resets, the file browser is built in.
- Parity hashes are unchanged. Tests pass in release, debug and profile-guided builds; the thread sanitizer reported nothing on the runner and session tests.
- Tested on a virtual display with software OpenGL, not on a real GPU.

### Notes for Part 11
- Z, X and C are free for the editor hotkeys. The editor window can be another ImGui window drawn from `Sidebar` or beside it.
- `World::spawn` places a prototype. Dropping an organism needs a `Session` action that posts it to the simulation.
- Organism save and load are in `src/io`. `FileDialog` handles choosing the file.
- Clicking an organism to copy it needs a request that returns its data from the simulation thread (`post`, then `wait`).
- While a dialog is open (`Sidebar::busy`) the main window ignores keys and the grid.

### Part 11
- `src/core/design` holds the edited organism and its rules, so the tests cover them. `src/app/editor` is the window.
- Picking, dropping and resetting go through `Session`. A drop is refused where the body does not fit, and a reset is refused, leaving the world as it is, if the body does not fit at the centre.
- Dropped copies join the species with the same name. Changing a body gives it a new name. Renaming renames the world's species only if the design came from, or was dropped into, the world.
- Differences from the JavaScript: the editor can always be edited (no edit mode), the grid can be 5 to 201 squares, and clicking an eye turns it.
- `Dialogs` now owns the confirmations, notices and file browser used by the sidebar and the editor.

### Part 12
- The graphs are drawn with Dear ImGui (`src/app/plot`) instead of ImPlot, which avoids another dependency. They support zoom, hiding lines and a larger window.
- The history is copied to the interface only when a new sample is added.
- Parity hashes are unchanged. Tests pass in release, debug and profile-guided builds; the thread sanitizer reported nothing on the runner, session and editor tests.
- Tested on a virtual display with software OpenGL, not on a real GPU.

### Notes for Part 13
- The app loads nothing from disk at startup; community creations are in `reference/dist/assets` and need an install location and a menu to load them.
- The file browser starts in the working directory, which a desktop launcher may set to something unhelpful.
- Release packages must be built without `-march=native`.

### Wrap around (extra, C++ only)
- Settings `wrapX` and `wrapY`, saved in world and controls files. The JavaScript ignores them.
- `Grid::locate`, `near` and `beside` apply wrapping. New code that reaches across the grid must use them.
- A body as wide as a wrapped axis cannot be placed, as it would overlap itself.
- `World::applyWrap` kills organisms lying across an edge that stops wrapping.
- Noise walls and zone maps do not tile, so they can show a seam.
- With both options off, results are unchanged (parity tests pass).
