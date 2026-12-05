# Smart Racing Championship - build configuration (C++17, raylib GUI).
cmake_minimum_required(VERSION 3.16)
project(SmartRacing LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
# Experiments are reported for -O2 (CMake's default Release flags would be -O3).
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")

option(BUILD_GUI "Build the raylib GUI" ON)
option(SANITIZE  "Build with AddressSanitizer + UBSan" OFF)

# Strict warnings, applied only to our own targets (not to raylib).
set(OUR_WARNINGS -Wall -Wextra -Wpedantic)
if(SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

# ---- core library: data model + all algorithms + game logic ----
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS
     src/core/*.cpp src/algo/*.cpp src/game/*.cpp)
add_library(racing_core STATIC ${CORE_SOURCES})
target_include_directories(racing_core PUBLIC src)
target_compile_options(racing_core PRIVATE ${OUR_WARNINGS})
# Fallback location of data/ so binaries work from any working directory.
target_compile_definitions(racing_core PUBLIC
    PROJECT_DATA_DIR="${CMAKE_SOURCE_DIR}/data")

# ---- headless executables ----
add_executable(racing_cli src/main_cli.cpp)
target_link_libraries(racing_cli PRIVATE racing_core)
target_compile_options(racing_cli PRIVATE ${OUR_WARNINGS})

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)
add_executable(racing_tests ${TEST_SOURCES})
target_link_libraries(racing_tests PRIVATE racing_core)
target_compile_options(racing_tests PRIVATE ${OUR_WARNINGS})

add_executable(racing_bench experiments/bench.cpp)
target_link_libraries(racing_bench PRIVATE racing_core)
target_compile_options(racing_bench PRIVATE ${OUR_WARNINGS})
target_compile_definitions(racing_bench PRIVATE PROJECT_RESULTS_DIR="${CMAKE_SOURCE_DIR}/results")

# ---- GUI (raylib fetched automatically) ----
if(BUILD_GUI)
  include(FetchContent)
  set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(BUILD_GAMES    OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_X11     ON  CACHE BOOL "" FORCE)
  FetchContent_Declare(raylib
      URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz)
  FetchContent_MakeAvailable(raylib)
  # Silence warnings inside third-party raylib only; our targets keep -Wall -Wextra -Wpedantic.
  target_compile_options(raylib PRIVATE -w)
  target_compile_options(glfw PRIVATE -w)

  file(GLOB GUI_SOURCES CONFIGURE_DEPENDS src/gui/*.cpp)
  add_executable(racing_gui ${GUI_SOURCES})
  target_link_libraries(racing_gui PRIVATE racing_core raylib)
  target_compile_options(racing_gui PRIVATE ${OUR_WARNINGS})
endif()
