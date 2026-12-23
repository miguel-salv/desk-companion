cmake_minimum_required(VERSION 3.16)
project(kirby_sim C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(APPLE)
  execute_process(
    COMMAND brew --prefix sdl2
    OUTPUT_VARIABLE SDL2_BREW_PREFIX
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
  if(SDL2_BREW_PREFIX)
    list(APPEND CMAKE_PREFIX_PATH "${SDL2_BREW_PREFIX}")
  endif()
  list(APPEND CMAKE_PREFIX_PATH /opt/homebrew /usr/local)
endif()

find_package(SDL2 REQUIRED)

include(FetchContent)
FetchContent_Declare(
  lvgl
  GIT_REPOSITORY https://github.com/lvgl/lvgl.git
  GIT_TAG        v8.4.0
  GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(lvgl)

# Pick up sim/lv_conf.h and esp_timer.h via include directories instead.
target_include_directories(lvgl BEFORE PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/stubs")
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)

# LVGL 8.4 always adds examples/demos to ALL; skip them for this host app.
if(TARGET lvgl_examples)
  set_target_properties(lvgl_examples PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()
if(TARGET lvgl_demos)
  set_target_properties(lvgl_demos PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

set(MAIN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../firmware/main")

add_executable(kirby_sim
  main.cpp
  stubs/arduino_compat.cpp
  "${MAIN_DIR}/src/kirby_font_48.c"
  "${MAIN_DIR}/ui/phos_font_8.c"
  "${MAIN_DIR}/ui/phos_font_16.c")

target_include_directories(kirby_sim PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/stubs"
  "${CMAKE_CURRENT_SOURCE_DIR}/overrides"
  "${MAIN_DIR}"
  "${MAIN_DIR}/ui")

target_compile_definitions(kirby_sim PRIVATE
  LV_CONF_INCLUDE_SIMPLE
  KIRBY_SIM=1)

if(TARGET SDL2::SDL2)
  target_link_libraries(kirby_sim PRIVATE lvgl SDL2::SDL2)
elseif(TARGET SDL2::SDL2-static)
  target_link_libraries(kirby_sim PRIVATE lvgl SDL2::SDL2-static)
else()
  target_include_directories(kirby_sim PRIVATE ${SDL2_INCLUDE_DIRS})
  target_link_libraries(kirby_sim PRIVATE lvgl ${SDL2_LIBRARIES})
endif()
