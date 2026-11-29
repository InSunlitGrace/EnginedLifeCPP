# the window. uses a system raylib 5.5 when there is one, otherwise builds it
find_package(raylib 5.5 QUIET)
if(NOT raylib_FOUND)
    include(FetchContent)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(CMAKE_POLICY_DEFAULT_CMP0069 NEW) # lets raylib follow the link-time optimisation setting
    FetchContent_Declare(raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 5.5
        GIT_SHALLOW TRUE
        SYSTEM)
    FetchContent_MakeAvailable(raylib)
endif()

add_executable(le_app grid_renderer.cpp main.cpp)
target_link_libraries(le_app PRIVATE le_sim le_io raylib)
