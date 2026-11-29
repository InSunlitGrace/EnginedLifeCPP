# simulation only: no window or UI code belongs here
add_library(le_core STATIC
    behaviours.cpp
    brush.cpp design.cpp
    brain.cpp
    cells.cpp
    generator.cpp
    grid.cpp
    life.cpp
    noise.cpp
    organism.cpp
    rules.cpp
    species.cpp
    world.cpp)
target_include_directories(le_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(le_core PUBLIC le_options)
