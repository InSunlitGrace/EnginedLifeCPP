# the window. uses a system raylib 5.5 when there is one, otherwise builds it
include(FetchContent)
find_package(raylib 5.5 QUIET)
if(NOT raylib_FOUND)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(CMAKE_POLICY_DEFAULT_CMP0069 NEW) # lets raylib follow the link-time optimisation setting
    FetchContent_Declare(raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 5.5
        GIT_SHALLOW TRUE
        SYSTEM)
    FetchContent_MakeAvailable(raylib)
endif()

# Dear ImGui and its raylib backend have no build files of their own
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.5
    GIT_SHALLOW TRUE)
FetchContent_Declare(rlimgui
    GIT_REPOSITORY https://github.com/raylib-extras/rlImGui.git
    GIT_TAG 118221c8a532501a3c2c236b62950877cbefc2b4)
FetchContent_MakeAvailable(imgui rlimgui)

add_library(le_imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${rlimgui_SOURCE_DIR}/rlImGui.cpp)
target_include_directories(le_imgui SYSTEM PUBLIC ${imgui_SOURCE_DIR} ${rlimgui_SOURCE_DIR})
target_compile_definitions(le_imgui PUBLIC NO_FONT_AWESOME)
target_link_libraries(le_imgui PUBLIC raylib)

add_executable(le_app dialogs.cpp editor.cpp file_dialog.cpp grid_renderer.cpp main.cpp plot.cpp
    sidebar.cpp stats_view.cpp)
target_link_libraries(le_app PRIVATE le_sim le_imgui)
