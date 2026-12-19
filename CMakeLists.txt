cmake_minimum_required(VERSION 3.22)
project(hudplus LANGUAGES CXX)

if(NOT ANDROID)
  message(FATAL_ERROR "Build with the Android NDK toolchain (see build.sh).")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Path to the unpacked preloader-android-0.2.3 folder (provides headers + SDK deps).
set(PRELOADER_DIR "" CACHE PATH "Path to preloader-android-0.2.3")
if(NOT PRELOADER_DIR OR NOT EXISTS "${PRELOADER_DIR}/CMakeLists.txt")
  message(FATAL_ERROR "Set -DPRELOADER_DIR=/path/to/preloader-android-0.2.3")
endif()
add_subdirectory(${PRELOADER_DIR} preloader_build EXCLUDE_FROM_ALL)

find_library(egl-lib EGL REQUIRED)
find_library(log-lib log REQUIRED)

add_library(hudplus SHARED
  src/main.cpp
  src/Game.cpp
  src/Overlay.cpp)

target_include_directories(hudplus PRIVATE src)
target_compile_options(hudplus PRIVATE -fvisibility=hidden -fvisibility-inlines-hidden)
target_link_libraries(hudplus PRIVATE
  preloader
  nlohmann_json::nlohmann_json
  Boost::pfr
  magic_enum::magic_enum
  ${egl-lib} ${log-lib})
