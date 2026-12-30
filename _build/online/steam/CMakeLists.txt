cmake_minimum_required(VERSION 3.20)
project(rb4_steam CXX)
if(WIN32)
    enable_language(RC)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# The friend's program must run on a PC without Visual Studio's runtime.
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)

# No Steamworks SDK is needed to build: Valve's steam_api64.dll (Linux: libsteam_api.so) is looked up when the program
# starts.
add_library(steam_common STATIC src/steam.cpp src/tunnel.cpp src/notice.cpp)
if(WIN32)
    target_link_libraries(steam_common PUBLIC ws2_32 winmm)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(steam_common PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
endif()

# The host's side and the friend's side.
add_executable(steam_host src/host.cpp)
target_link_libraries(steam_host PRIVATE steam_common)
add_executable(steam_join src/join.cpp)
target_link_libraries(steam_join PRIVATE steam_common)

# What each program is, in its properties.
if(WIN32)
    target_sources(steam_host PRIVATE src/steam_host.rc)
    target_include_directories(steam_host PRIVATE ..)
    target_sources(steam_join PRIVATE src/steam_join.rc)
    target_include_directories(steam_join PRIVATE ..)
endif()

# A stand-in for Valve's library, to try the two programs without Steam. Built by name only (test/README.md).
if(NOT WIN32)
    add_library(fake_steam_api MODULE EXCLUDE_FROM_ALL test/fake_steam_api.cpp)
    target_include_directories(fake_steam_api PRIVATE src)
    set_target_properties(fake_steam_api PROPERTIES PREFIX "" OUTPUT_NAME libsteam_api
                          LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/fake)
endif()
