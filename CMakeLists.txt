cmake_minimum_required(VERSION 3.25)
project(IconiQuest VERSION 1.0.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# Keep third-party dependencies local to the repo as git submodules.
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/lib)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/lib/fmt EXCLUDE_FROM_ALL)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/lib/lunasvg EXCLUDE_FROM_ALL)

# ImGui static library (kept separate so engine PCH and strict warnings only apply to src/)
set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lib/imgui")
add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdlrenderer3.cpp
)
target_include_directories(imgui PUBLIC
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)
target_link_libraries(imgui PUBLIC SDL3::SDL3)

# Engine sources
file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_executable(iconiquest ${ENGINE_SOURCES})

target_precompile_headers(iconiquest PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/pch.hpp")

target_include_directories(iconiquest PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/lib/tweeny/include
)

if(MSVC)
    target_compile_options(iconiquest PRIVATE /W4)
else()
    target_compile_options(iconiquest PRIVATE -Wall -Wextra)
endif()

if(ENABLE_SANITIZERS)
    if(MSVC)
        target_compile_options(iconiquest PRIVATE /fsanitize=address)
    else()
        target_compile_options(iconiquest PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(iconiquest PRIVATE -fsanitize=address,undefined)
    endif()
endif()

target_link_libraries(iconiquest PRIVATE
    imgui
    SDL3::SDL3
    SDL3_mixer::SDL3_mixer
    SDL3_ttf::SDL3_ttf
    pugixml::pugixml
    fmt::fmt
    lunasvg
)

if(APPLE)
    target_link_libraries(iconiquest PRIVATE
        "-framework CoreAudio"
        "-framework AudioToolbox"
        "-framework CoreFoundation"
    )
endif()
