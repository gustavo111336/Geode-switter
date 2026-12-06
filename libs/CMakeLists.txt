include(FetchContent)

add_library(external_libs INTERFACE)

# Fetch ImGui (sem backend Win32/OpenGL desktop para compilar limpo no Android64)
set(FETCHCONTENT_QUIET OFF)
FetchContent_Declare(
    imgui_src
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui_src)

add_library(
    imgui STATIC
    ${imgui_src_SOURCE_DIR}/imgui.cpp
    ${imgui_src_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_src_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_src_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_src_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
)

target_include_directories(
    imgui PUBLIC
    ${imgui_src_SOURCE_DIR}
    ${imgui_src_SOURCE_DIR}/misc/cpp
)

# Fetch nlohmann/json caso alguma parte do codigo inclua <nlohmann/json.hpp>
FetchContent_Declare(
    nlohmann_json_src
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(nlohmann_json_src)

if (WIN32)
    target_link_libraries(external_libs INTERFACE opengl32)
endif()

target_link_libraries(
    external_libs INTERFACE
    imgui
    nlohmann_json::nlohmann_json
)
