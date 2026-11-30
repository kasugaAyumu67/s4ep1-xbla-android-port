cmake_minimum_required(VERSION 3.22.1)
project(s4ep1_android LANGUAGES C CXX)

# SDL3 from the copy in sdk/thirdparty. SDLActivity loads libSDL3.so before libs4ep1.so.
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../../sdk/thirdparty/sdl3 sdl3 EXCLUDE_FROM_ALL)

add_library(s4ep1 SHARED s4_entry.cpp)
target_link_libraries(s4ep1 PRIVATE SDL3::SDL3 android log)
