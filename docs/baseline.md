# Speed baseline (JavaScript)

Measured with `tools/jsref/bench.sh`: Node v22.23.5, headless, no rendering, sticky removed.
Machine: cloud container, 2 vCPUs, Intel Xeon 2.10GHz. Run the script on your own machine and add those numbers, because speeds are only comparable on the same hardware.

Population size drives the speed and differs between seeds, so compare only the same seed, size and tick count.
With parity, C++ simulates exactly the same populations. The 1000x1000 runs are short and cover only early growth.

## Default settings
| Grid | Seed | Ticks | Seconds | Ticks/s | M organism-updates/s | Organisms at end | Resets |
|---|---|---|---|---|---|---|---|
| 100x100 | 1 | 50000 | 9.47 | 5282 | 1.09 | 460 | 2 |
| 500x500 | 1 | 10000 | 86.09 | 116 | 0.45 | 3902 | 0 |
| 1000x1000 | 1 | 3000 | 1.73 | 1730 | 0.84 | 1764 | 0 |
| 100x100 | 2 | 50000 | 15.08 | 3315 | 0.92 | 225 | 1 |
| 500x500 | 2 | 10000 | 47.89 | 209 | 0.47 | 4174 | 0 |
| 1000x1000 | 2 | 3000 | 1.53 | 1966 | 0.92 | 2181 | 0 |
| 100x100 | 3 | 50000 | 14.75 | 3390 | 0.81 | 249 | 0 |
| 500x500 | 3 | 10000 | 23.78 | 421 | 0.59 | 2250 | 0 |
| 1000x1000 | 3 | 3000 | 0.73 | 4084 | 1.08 | 1076 | 0 |

## Life cycle only (`--no-mutation`), comparable after Part 2
| Grid | Seed | Ticks | Seconds | Ticks/s | M organism-updates/s | Organisms at end | Resets |
|---|---|---|---|---|---|---|---|
| 500x500 | 1 | 10000 | 5.24 | 1909 | 1.40 | 75 | 0 |
| 500x500 | 2 | 10000 | 5.75 | 1740 | 1.27 | 67 | 0 |
| 500x500 | 3 | 10000 | 4.97 | 2011 | 1.47 | 29 | 0 |

## After Part 2: JavaScript and C++
Same machine, release build with `-march=native` and LTO, no speed pass yet. Each pair ended with the same population.
C++ run: `tools/jsref/bench.sh "build/release/src/cli/le_cli run"`.

| Cases | Grid | Seed | Ticks | Organisms at end | JS ticks/s | C++ ticks/s | Speed-up |
|---|---|---|---|---|---|---|---|
| mouth, producer, mover | 200x200 | 1 | 10000 | 2468 | 553 | 7258 | 13.1x |
| mouth, producer, mover | 500x500 | 1 | 5000 | 8639 | 411 | 4532 | 11.0x |
| mouth, producer, mover | 200x200 | 2 | 10000 | 2518 | 576 | 7012 | 12.2x |
| mouth, producer, mover | 500x500 | 2 | 5000 | 5045 | 725 | 8394 | 11.6x |
| mouth, producer, mover | 200x200 | 3 | 10000 | 2669 | 537 | 6370 | 11.9x |
| mouth, producer, mover | 500x500 | 3 | 5000 | 6335 | 408 | 6482 | 15.9x |
| no mutation | 500x500 | 1 | 10000 | 75 | 2337 | 26811 | 11.5x |
| no mutation | 500x500 | 2 | 10000 | 67 | 2779 | 26987 | 9.7x |
| no mutation | 500x500 | 3 | 10000 | 29 | 3109 | 26411 | 8.5x |

## After Part 5: all cell types, default settings
Same machine, no speed pass yet. Each pair ended with the same population.
The mouth, producer and mover cases run about 15% slower in C++ than after Part 2 (larger body cells and more per-organism work), to be addressed in Part 8.

| Grid | Seed | Ticks | Organisms at end | JS ticks/s | C++ ticks/s | Speed-up |
|---|---|---|---|---|---|---|
| 200x200 | 1 | 10000 | 586 | 1687 | 15277 | 9.1x |
| 500x500 | 1 | 5000 | 5725 | 484 | 6592 | 13.6x |
| 200x200 | 2 | 10000 | 840 | 1431 | 15524 | 10.8x |
| 500x500 | 2 | 5000 | 3258 | 716 | 8612 | 12.0x |
| 200x200 | 3 | 10000 | 661 | 926 | 14064 | 15.2x |
| 500x500 | 3 | 5000 | 2439 | 1018 | 11705 | 11.5x |

## After Part 8: speed pass
C++ only, same type of machine, best of 3 runs. The cases are those of the first table, and every run ended with the same population and resets as the JavaScript.
Release is the `release` preset; PGO is the build made by `tools/pgo.sh`.

| Grid | Seed | Ticks | JS ticks/s | C++ release | C++ PGO | Release speed-up over JS |
|---|---|---|---|---|---|---|
| 100x100 | 1 | 50000 | 5282 | 69858 | 74429 | 13x |
| 500x500 | 1 | 10000 | 116 | 2333 | 2355 | 20x |
| 1000x1000 | 1 | 3000 | 1730 | 36434 | 37188 | 21x |
| 100x100 | 2 | 50000 | 3315 | 53291 | 55347 | 16x |
| 500x500 | 2 | 10000 | 209 | 5035 | 4518 | 24x |
| 1000x1000 | 2 | 3000 | 1966 | 41273 | 41910 | 21x |
| 100x100 | 3 | 50000 | 3390 | 62857 | 63532 | 19x |
| 500x500 | 3 | 10000 | 421 | 8344 | 9606 | 20x |
| 1000x1000 | 3 | 3000 | 4084 | 74408 | 77147 | 18x |

### Effect of the speed pass itself
Release builds before and after, run alternately, best of 6.

| Case | Before (ticks/s) | Release | PGO |
|---|---|---|---|
| all types, 200x200, seed 1, 20000 ticks | 15109 | 20023 (1.33x) | 20479 (1.36x) |
| all types, 500x500, seed 1, 5000 ticks | 6075 | 8189 (1.35x) | 8084 (1.33x) |
| all types, 500x500, seed 3, 5000 ticks | 10624 | 14604 (1.37x) | 14864 (1.40x) |
| mouth, producer, mover, 200x200, seed 2, 10000 ticks | 5671 | 7377 (1.30x) | 7592 (1.34x) |
| no mutation, 500x500, seed 1, 10000 ticks | 20284 | 28547 (1.41x) | 28651 (1.41x) |

Timings on this shared machine vary by up to about 20% between single runs.
