# runs a world on its own thread. no window code, so it can be tested headless
find_package(Threads REQUIRED)
add_library(le_sim STATIC runner.cpp)
target_link_libraries(le_sim PUBLIC le_core Threads::Threads)
