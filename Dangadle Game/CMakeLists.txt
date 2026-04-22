cmake_minimum_required(VERSION 3.20)
project(Dangadle VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ─────────────────────────────────────────────
# Options
# ─────────────────────────────────────────────
set(DANGADLE_DATA_FILE "" CACHE FILEPATH "Path to the xlsx data file")

# ─────────────────────────────────────────────
# FetchContent Dependencies
# ─────────────────────────────────────────────
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# ── SDL3 ──
FetchContent_Declare(
    SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG        release-3.4.4
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON  CACHE BOOL "" FORCE)
set(SDL_TEST   OFF CACHE BOOL "" FORCE)

# Fetch SDL3 first so its generated package config is visible to SDL3_mixer.
FetchContent_MakeAvailable(SDL3)
set(SDL3_DIR "${CMAKE_SOURCE_DIR}/cmake" CACHE PATH "" FORCE)
list(PREPEND CMAKE_PREFIX_PATH "${CMAKE_SOURCE_DIR}/cmake")

# ── SDL3_mixer ──
FetchContent_Declare(
    SDL3_mixer
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_mixer.git
    GIT_TAG        main
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
set(SDL3MIXER_VENDORED  ON  CACHE BOOL "" FORCE)
set(SDL3MIXER_SAMPLES   OFF CACHE BOOL "" FORCE)
set(SDL3MIXER_INSTALL    OFF CACHE BOOL "" FORCE)

# Keep the dependency graph static so SDL3_mixer links against the static
# SDL3 target produced above instead of looking for shared artifacts.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

# ── Dear ImGui ──
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.91.8-docking
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)

# ── EnTT ──
FetchContent_Declare(
    entt
    GIT_REPOSITORY https://github.com/skypjack/entt.git
    GIT_TAG        v3.14.0
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)

# ── OpenXLSX (native only, not for web/Emscripten) ──
if(NOT EMSCRIPTEN)
    set(FETCHCONTENT_SOURCE_DIR_OPENXLSX "${CMAKE_BINARY_DIR}/_deps/openxlsx-src" CACHE PATH "" FORCE)
    set(FETCHCONTENT_FULLY_DISCONNECTED_OPENXLSX ON CACHE BOOL "" FORCE)
    FetchContent_Declare(
        OpenXLSX
        GIT_REPOSITORY https://github.com/troldal/OpenXLSX.git
        GIT_TAG        master
        UPDATE_DISCONNECTED TRUE
        GIT_SHALLOW    TRUE
        GIT_PROGRESS   TRUE
    )
    FetchContent_MakeAvailable(SDL3_mixer imgui entt OpenXLSX)
else()
    FetchContent_MakeAvailable(SDL3_mixer imgui entt)
endif()

if(NOT EMSCRIPTEN)
    set(_DANGADLE_DATA_FILE "")
    if(DANGADLE_DATA_FILE)
        if(IS_ABSOLUTE "${DANGADLE_DATA_FILE}")
            set(_DANGADLE_DATA_FILE "${DANGADLE_DATA_FILE}")
        else()
            set(_DANGADLE_DATA_FILE "${CMAKE_SOURCE_DIR}/${DANGADLE_DATA_FILE}")
        endif()
    endif()

    if(NOT _DANGADLE_DATA_FILE)
        set(_DANGADLE_DATA_CANDIDATES
            "${CMAKE_SOURCE_DIR}/assets/data.xlsx"
            "${CMAKE_SOURCE_DIR}/Dangadle  (1).xlsx"
        )
        foreach(_CANDIDATE ${_DANGADLE_DATA_CANDIDATES})
            if(EXISTS "${_CANDIDATE}")
                set(_DANGADLE_DATA_FILE "${_CANDIDATE}")
                break()
            endif()
        endforeach()
    endif()

    if(_DANGADLE_DATA_FILE)
        set(DANGADLE_DATA_FILE "${_DANGADLE_DATA_FILE}" CACHE FILEPATH "Path to the xlsx data file" FORCE)
    else()
        message(WARNING "No XLSX data file found; assets/characters.json will not be regenerated during the build.")
    endif()
endif()

# ─────────────────────────────────────────────
# ImGui library (built from fetched sources)
# ─────────────────────────────────────────────
add_library(imgui_lib STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp
)
target_include_directories(imgui_lib PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui_lib PUBLIC SDL3::SDL3)

# ─────────────────────────────────────────────
# Dangadle executable
# ─────────────────────────────────────────────
set(DANGADLE_SOURCES
    src/main.cpp
    src/Core/Application.cpp
    src/Data/CharacterDB.cpp
    src/Data/CharacterDBJSON.cpp
    src/States/MainMenuState.cpp
    src/States/PlayState.cpp
    src/States/ImagePlayState.cpp
)

add_executable(${PROJECT_NAME} ${DANGADLE_SOURCES})

if(MSVC)
    # Ensure UTF-8 source/execution charset so Polish literals compile correctly.
    target_compile_options(${PROJECT_NAME} PRIVATE /utf-8)
endif()

if(WIN32)
    # Hide the console window for Release while keeping Debug console-friendly.
    set_target_properties(${PROJECT_NAME} PROPERTIES
        WIN32_EXECUTABLE "$<$<CONFIG:Release>:TRUE>"
    )
endif()

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

if(NOT EMSCRIPTEN AND DANGADLE_DATA_FILE)
    add_executable(dangadle_character_json_generator
        src/Tools/CharacterJsonGenerator.cpp
        src/Data/CharacterDB.cpp
        src/Data/CharacterDBJSON.cpp
    )

    target_include_directories(dangadle_character_json_generator PRIVATE
        ${CMAKE_SOURCE_DIR}/include
    )

    target_link_libraries(dangadle_character_json_generator PRIVATE SDL3::SDL3 OpenXLSX::OpenXLSX)

    add_custom_command(
        OUTPUT "${CMAKE_SOURCE_DIR}/assets/characters.json"
        COMMAND $<TARGET_FILE:dangadle_character_json_generator>
            "${DANGADLE_DATA_FILE}"
            "${CMAKE_SOURCE_DIR}/assets/characters.json"
        DEPENDS dangadle_character_json_generator "${DANGADLE_DATA_FILE}"
        COMMENT "Regenerating assets/characters.json from XLSX"
        VERBATIM
    )

    add_custom_target(update_characters_json
        DEPENDS "${CMAKE_SOURCE_DIR}/assets/characters.json"
    )

    add_dependencies(${PROJECT_NAME} update_characters_json)
endif()

if(EMSCRIPTEN)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        SDL3::SDL3
        SDL3_mixer::SDL3_mixer
        imgui_lib
        EnTT::EnTT
    )
else()
    target_link_libraries(${PROJECT_NAME} PRIVATE
        SDL3::SDL3
        SDL3_mixer::SDL3_mixer
        imgui_lib
        EnTT::EnTT
        OpenXLSX::OpenXLSX
    )
endif()

# Define SDL_MAIN_USE_CALLBACKS for the main translation unit
target_compile_definitions(${PROJECT_NAME} PRIVATE SDL_MAIN_USE_CALLBACKS=1)

# ─────────────────────────────────────────────
# Platform-specific configuration
# ─────────────────────────────────────────────
if(EMSCRIPTEN)
    # ── Common Emscripten flags ──
    set(EM_COMMON_FLAGS
        "-sUSE_SDL=0"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sSTACK_SIZE=1048576"
        "--preload-file" "${CMAKE_SOURCE_DIR}/assets@/assets"
    )

    # ── Debug build ──
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        list(APPEND EM_COMMON_FLAGS
            "-gsource-map"
            "-sASSERTIONS=2"
            "-sSAFE_HEAP=1"
            "-sSTACK_OVERFLOW_CHECK=2"
        )
    # ── Release build ──
    else()
        list(APPEND EM_COMMON_FLAGS
            "-O3"
            "-flto"
            "-sASSERTIONS=0"
        )
    endif()

    target_link_options(${PROJECT_NAME} PRIVATE ${EM_COMMON_FLAGS})
    target_compile_options(${PROJECT_NAME} PRIVATE ${EM_COMMON_FLAGS})

    set_target_properties(${PROJECT_NAME} PROPERTIES
        SUFFIX ".html"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/web"
    )

    # Also provide an index.html entry file for easier static hosting.
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE_DIR:${PROJECT_NAME}>/$<TARGET_FILE_BASE_NAME:${PROJECT_NAME}>.html"
            "$<TARGET_FILE_DIR:${PROJECT_NAME}>/index.html"
        COMMAND ${CMAKE_COMMAND} -E rm -f
            "$<TARGET_FILE_DIR:${PROJECT_NAME}>/$<TARGET_FILE_BASE_NAME:${PROJECT_NAME}>.html"
        COMMENT "Copying web entry file to index.html"
    )

    target_link_options(${PROJECT_NAME} PRIVATE
        "--shell-file" "${CMAKE_SOURCE_DIR}/cmake/dangadle_shell.html"
    )
else()
    # ── Native: copy assets to build directory ──
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets"
            "$<TARGET_FILE_DIR:${PROJECT_NAME}>/assets"
        COMMENT "Copying assets to build directory"
    )

    # ── Copy xlsx data file if it exists ──
    set(_XLSX_CANDIDATES
        "${CMAKE_SOURCE_DIR}/assets/data.xlsx"
        "${CMAKE_SOURCE_DIR}/Dangadle  (1).xlsx"
    )
    foreach(_CANDIDATE ${_XLSX_CANDIDATES})
        if(EXISTS "${_CANDIDATE}")
            add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${_CANDIDATE}"
                    "$<TARGET_FILE_DIR:${PROJECT_NAME}>/assets/data.xlsx"
                COMMENT "Copying data.xlsx to build assets"
            )
            break()
        endif()
    endforeach()
endif()
