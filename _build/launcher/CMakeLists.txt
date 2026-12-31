# Rock Band 4 Launcher: RecompLauncher (ElGuslml, MIT; recomp_launcher/, version 4.0.0 with its PlayStation 4
# support, GAME_PS4_TITLE_ID) with Rock Band 4's profile (launcher/, src/project.h, res/). Its Play button starts
# RB4.exe, which also installs the player's packages on the first run. Since 4.0 the launcher is gxnova.dll, opened by
# "Rock Band 4 Launcher.exe" (rb4_launcher); both ship.
#
# The launcher's libraries come from a ReXGlue SDK tree (REXSDK_DIR): Dear ImGui, SDL3, toml++, inja's nlohmann
# json and stb, built here as the SDK builds them (static SDL3, imgui as an object library).

cmake_minimum_required(VERSION 3.25)
project(rb4_launcher LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The parts of the SDK the launcher uses are kept in sdk\ next to this file (copied from the ReXGlue SDK:
# thirdparty\imgui, sdl3, tomlplusplus, stb, gameinput, inja's third_party\include, src\input\sdl), so the
# project builds on its own. -DREXSDK_DIR=<a full SDK tree> still works.
if(NOT REXSDK_DIR)
    set(REXSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/sdk")
endif()
if(NOT EXISTS "${REXSDK_DIR}/thirdparty/imgui/imgui.cpp")
    message(FATAL_ERROR "No ReXGlue SDK at ${REXSDK_DIR} (set REXSDK_DIR)")
endif()

# Dear ImGui, as the SDK builds it.
set(IMGUI_DIR "${REXSDK_DIR}/thirdparty/imgui")
add_library(imgui OBJECT
    ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_demo.cpp ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp)
target_include_directories(imgui PUBLIC "${IMGUI_DIR}")
target_compile_definitions(imgui PUBLIC IMGUI_DEFINE_MATH_OPERATORS)

# SDL3, static, with the SDK's subsystem choices (no renderer, no OpenGL; dialogs on).
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_RENDER OFF CACHE BOOL "" FORCE)
set(SDL_HAPTIC OFF CACHE BOOL "" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "" FORCE)
set(SDL_POWER OFF CACHE BOOL "" FORCE)
set(SDL_FILESYSTEM OFF CACHE BOOL "" FORCE)
set(SDL_LOCALE ON CACHE BOOL "" FORCE)
set(SDL_FILE OFF CACHE BOOL "" FORCE)
set(SDL_MISC OFF CACHE BOOL "" FORCE)
set(SDL_DIALOG ON CACHE BOOL "" FORCE)
set(SDL_TRAY OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_OPENGL OFF CACHE BOOL "" FORCE)
set(SDL_OPENGLES OFF CACHE BOOL "" FORCE)
# Linux draws with SDL's GPU API, which needs Vulkan; Windows draws with Direct3D 11.
if(WIN32)
    set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
else()
    set(SDL_VULKAN ON CACHE BOOL "" FORCE)
endif()
set(SDL_DISKAUDIO OFF CACHE BOOL "" FORCE)
set(SDL_DUMMYAUDIO OFF CACHE BOOL "" FORCE)
set(SDL_DUMMYVIDEO OFF CACHE BOOL "" FORCE)
# GameInput 3's header for SDL, before the Windows SDK's, which is too old for SDL to read Xbox One guitars and drum kits
# (PDP Riffmaster) with. SDL's own check for the header is in C, which this one refuses: it is answered here.
set(GAMEINPUT_INCLUDE "${REXSDK_DIR}/thirdparty/gameinput/include")
if(WIN32 AND EXISTS "${GAMEINPUT_INCLUDE}/GameInput.h")
    set(HAVE_GAMEINPUT_H 1 CACHE INTERNAL "")
endif()
add_subdirectory("${REXSDK_DIR}/thirdparty/sdl3" sdl3 EXCLUDE_FROM_ALL)
if(WIN32 AND TARGET SDL3-static AND EXISTS "${GAMEINPUT_INCLUDE}/GameInput.h")
    target_include_directories(SDL3-static BEFORE PRIVATE "${GAMEINPUT_INCLUDE}")
endif()
if(NOT TARGET SDL3::SDL3)
    add_library(SDL3::SDL3 ALIAS SDL3-static)
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/recomp_launcher/RecompLauncher.cmake")
recomp_launcher_add(rb4_launcher
    OUTPUT_NAME "Rock Band 4 Launcher"
    GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/launcher"
    RC "${CMAKE_CURRENT_SOURCE_DIR}/res/launcher.rc"
    SDK_DIR "${REXSDK_DIR}"
    INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/res" "${CMAKE_CURRENT_SOURCE_DIR}/web")
target_compile_definitions(rb4_launcher PRIVATE RECOMP_HAS_ICON)

# The web page that controls the game from a phone (web/): its server, in the launcher, with cpp-httplib (MIT; one
# header, sdk/thirdparty/cpp-httplib), and the page's files (web/page/), resources of gxnova.dll (res/launcher.rc).
# On Linux the launcher is one executable, with these in it.
set(web_target rb4_launcher)
if(WIN32)
    set(web_target rb4_launcher_dll)
endif()
target_sources(${web_target} PRIVATE web/app_web.cpp web/server.cpp web/game_link.cpp web/song_queue.cpp
    web/song_library.cpp web/play_stats.cpp web/vote.cpp)
target_include_directories(${web_target} SYSTEM PRIVATE "${REXSDK_DIR}/thirdparty/cpp-httplib")
file(GLOB web_page CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/web/page/*")
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/res/launcher.rc" APPEND PROPERTY OBJECT_DEPENDS "${web_page}")
