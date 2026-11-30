# use the system package (doctest-dev) when present, otherwise download it
find_package(doctest 2.4 CONFIG QUIET)
if(NOT doctest_FOUND)
    include(FetchContent)
    FetchContent_Declare(doctest
        URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.12.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP ON
        SYSTEM)
    set(DOCTEST_NO_INSTALL ON)
    FetchContent_MakeAvailable(doctest)
endif()

add_executable(le_tests main.cpp rng_test.cpp cells_test.cpp grid_test.cpp world_test.cpp behaviour_test.cpp rules_test.cpp data_test.cpp
    runner_test.cpp view_test.cpp session_test.cpp editor_test.cpp wrap_test.cpp)
target_link_libraries(le_tests PRIVATE le_io le_sim doctest::doctest)
target_compile_definitions(le_tests PRIVATE LE_REFERENCE_ASSETS="${PROJECT_SOURCE_DIR}/reference/dist/assets")
add_test(NAME unit COMMAND le_tests)

# compare against the JavaScript when Node is installed
find_program(NODE_EXECUTABLE NAMES node nodejs)
function(le_parity name command args)
    add_test(NAME parity_${name}
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:le_cli>
            -DNODE=${NODE_EXECUTABLE}
            -DSCRIPT=${PROJECT_SOURCE_DIR}/tools/jsref/${command}.js
            -DCOMMAND=${command}
            "-DARGS=${args}"
            -DOUT=${CMAKE_CURRENT_BINARY_DIR}/${name}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/parity.cmake)
endfunction()

if(NODE_EXECUTABLE)
    foreach(seed 1 2 123456789 4294967295)
        le_parity(foundations_${seed} foundations ${seed})
    endforeach()

    set(moving "--types mouth,producer,mover")
    le_parity(life_no_mutation run "--no-mutation --ticks 2000")
    le_parity(life_moving run "${moving} --ticks 2000")
    le_parity(life_extinctions run "${moving} --seed 11 --cols 12 --rows 9 --ticks 20000 --every 10")
    le_parity(life_tiny run "--no-mutation --seed 9 --cols 3 --rows 3 --ticks 3000 --every 1")
    le_parity(life_rules run "${moving} --seed 3 --ticks 2500 --set rotationEnabled=false --set foodBlocksReproduction=false --set moversCanProduce=true")
    le_parity(life_limits run "${moving} --seed 4 --ticks 2500 --set useGlobalMutability=true --set globalMutability=80 --set maxOrganisms=150 --set extraMoverFoodCost=3")
    le_parity(life_zones run "${moving} --seed 6 --ticks 2000 --set addProb=90 --set changeProb=90 --set removeProb=90 --set fertilityEnabled=true --set mutationZonesEnabled=true")
    le_parity(all_default run "--ticks 3000")
    le_parity(all_random run "--seed 4 --random-orgs 200 --ticks 2000 --cols 100 --rows 100 --every 20")
    le_parity(all_senses run "--seed 6 --random-orgs 100 --ticks 3000 --set instaKill=true --set lookRange=5 --set seeThroughSelf=true")
    le_parity(all_kin run "--seed 7 --random-orgs 400 --ticks 1500 --cols 100 --rows 100 --set kinRecognition=true --set foodProdProb=30")
    le_parity(all_drills run "--seed 8 --random-orgs 400 --ticks 2000 --cols 80 --rows 80 --set armorDurability=3 --set drillDamage=2 --set drillInterval=0 --set drillBreakDamage=4 --set regrowCost=0 --set regrowInterval=1 --set mutationZonesEnabled=true --set addProb=90 --set foodProdProb=25")
    le_parity(all_blasts run "--seed 9 --random-orgs 500 --ticks 1500 --cols 90 --rows 90 --set kamikazeRange=6 --set parasiteStealPercent=100 --set parasiteCooldown=0 --set transportAgeGap=0 --set transportAmount=5 --set healProb=60 --set scavengeProb=80 --set foodProdProb=40 --every 10")
    le_parity(all_blind run "--seed 11 --random-orgs 150 --ticks 2000 --cols 60 --rows 60 --set rotationEnabled=false --set foodBlocksReproduction=false --set moversCanProduce=true --set lookRange=0")

    # every world rule at once
    string(CONCAT rules "--set foodDropProb=5 --set foodRotEnabled=true --set foodRotTicks=200"
        " --set seasonsEnabled=true --set 'seasons=[{\"ticks\":300,\"multiplier\":2},{\"ticks\":200,\"multiplier\":0.3}]'"
        " --set meteorEnabled=true --set meteorInterval=250 --set meteorRadius=12"
        " --set fertilityEnabled=true --set mutationZonesEnabled=true")
    le_parity(rules_all run "${rules} --zones 5 --walls 3 --cols 100 --rows 100 --ticks 3000")
    le_parity(rules_stats run "${rules} --zones 9 --walls 4 --octaves 4 --random-orgs 50 --cols 120 --rows 90 --seed 2 --ticks 2500 --stats")
    # community worlds
    set(worlds "${PROJECT_SOURCE_DIR}/reference/dist/assets/worlds")
    foreach(name ComputerZoo huggers zoo Sand_Grid)
        le_parity(load_${name} run "--load ${worlds}/${name}.json --seed 3 --ticks 200 --every 20 --stats")
    endforeach()
    # huge values in its controls. short, because the JavaScript is slow on it
    le_parity(load_BobBreeder run "--load ${worlds}/BobBreeder.json --seed 3 --ticks 40 --every 10 --stats")
else()
    message(STATUS "Node not found: JavaScript parity tests are skipped")
endif()
