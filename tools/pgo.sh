#!/bin/sh
# profile-guided build in build/pgo: build with counters, run typical simulations,
# then build again using what they recorded. run it again after changing the code
set -e
cd "$(dirname "$0")/.."

cmake --preset pgo -DLE_PGO=generate
rm -rf build/pgo/profile
cmake --build --preset pgo --target le_cli

echo "training..."
run="build/pgo/src/cli/le_cli run --bench"
$run --seed 33 --cols 150 --rows 150 --ticks 20000
$run --seed 36 --cols 150 --rows 150 --ticks 15000
$run --seed 35 --cols 100 --rows 100 --ticks 12000 --random-orgs 300 --set foodProdProb=25
$run --seed 32 --cols 100 --rows 100 --ticks 10000 --random-orgs 300 --set foodProdProb=25
$run --seed 23 --cols 200 --rows 200 --ticks 4000 --types mouth,producer,mover
$run --seed 36 --cols 100 --rows 100 --ticks 4000 --set wrapX=true --set wrapY=true
$run --seed 22 --cols 300 --rows 300 --ticks 5000 --no-mutation
$run --seed 25 --cols 200 --rows 200 --ticks 4000 --zones 1 --walls 2 \
    --set foodDropProb=5 --set foodRotEnabled=true --set seasonsEnabled=true \
    --set 'seasons=[{"ticks":500,"multiplier":2},{"ticks":500,"multiplier":0.5}]' \
    --set meteorEnabled=true --set fertilityEnabled=true --set mutationZonesEnabled=true

cmake --preset pgo -DLE_PGO=use
cmake --build --preset pgo
echo "done: build/pgo/src/cli/le_cli"
