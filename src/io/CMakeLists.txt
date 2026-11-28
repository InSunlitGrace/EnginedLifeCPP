# save files, compatible with the JavaScript game
find_package(nlohmann_json 3.2 CONFIG QUIET)
if(NOT nlohmann_json_FOUND)
    include(FetchContent)
    FetchContent_Declare(nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
        DOWNLOAD_EXTRACT_TIMESTAMP ON
        SYSTEM)
    FetchContent_MakeAvailable(nlohmann_json)
endif()

add_library(le_io STATIC save.cpp)
target_link_libraries(le_io PUBLIC le_core nlohmann_json::nlohmann_json)
