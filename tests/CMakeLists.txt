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
add_test(NAME unit COMMAND le_tests)

