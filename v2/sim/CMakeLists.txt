cmake_minimum_required(VERSION 3.16)
project(desk_companion C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

set(FIRMWARE "${CMAKE_CURRENT_SOURCE_DIR}/../firmware/main")
set(TESTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests")

include(FetchContent)
FetchContent_Declare(ArduinoJson
  GIT_REPOSITORY https://github.com/bblanchon/ArduinoJson.git
  GIT_TAG v7.4.3
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(ArduinoJson)

if(APPLE)
  list(APPEND CMAKE_PREFIX_PATH /opt/homebrew /usr/local /opt/homebrew/opt/openssl@3 /usr/local/opt/openssl@3)
endif()
find_package(OpenSSL REQUIRED)

# The clock's logic: plain C++, no Arduino and no LVGL.
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS "${FIRMWARE}/src/core/*.cpp")
# Built twice: one clock on its own, and the linked pair (see core/two_clocks.h).
foreach(core clock_core pair_core)
  add_library(${core} STATIC ${CORE_SOURCES} cipher_mac.cpp)
  target_include_directories(${core} PUBLIC "${FIRMWARE}/src")
  target_link_libraries(${core} PUBLIC ArduinoJson PRIVATE OpenSSL::Crypto)
  target_compile_options(${core} PRIVATE -Wall -Wextra)
endforeach()
target_compile_definitions(pair_core PUBLIC TWO_CLOCKS=1)

enable_testing()
add_executable(clock_tests "${TESTS}/tests.cpp" "${TESTS}/link_tests.cpp" "${TESTS}/setup_tests.cpp" "${TESTS}/play_tests.cpp" "${TESTS}/voice_tests.cpp")
target_include_directories(clock_tests PRIVATE "${TESTS}")
target_link_libraries(clock_tests PRIVATE pair_core)
add_test(NAME clock_tests COMMAND clock_tests)
add_executable(one_clock_tests "${TESTS}/one_clock_tests.cpp")
target_include_directories(one_clock_tests PRIVATE "${TESTS}")
target_link_libraries(one_clock_tests PRIVATE clock_core)
add_test(NAME one_clock_tests COMMAND one_clock_tests)

# The simulator: the board's real screens, in a window.
find_package(SDL2 REQUIRED)

FetchContent_Declare(lvgl
  GIT_REPOSITORY https://github.com/lvgl/lvgl.git
  GIT_TAG v8.4.0
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(lvgl)
target_include_directories(lvgl BEFORE PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/stubs")
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
foreach(extra lvgl_examples lvgl_demos)
  if(TARGET ${extra})
    set_target_properties(${extra} PROPERTIES EXCLUDE_FROM_ALL TRUE)
  endif()
endforeach()

file(GLOB UI_SOURCES CONFIGURE_DEPENDS
  "${FIRMWARE}/src/ui/*.cpp" "${FIRMWARE}/src/ui/*.c" "${FIRMWARE}/src/audio/*.cpp")
foreach(sim clock_sim pair_sim)
  add_executable(${sim} main.cpp sim_platform.cpp "${FIRMWARE}/src/device/relay_socket.cpp" "${FIRMWARE}/src/device/page_server.cpp" ${UI_SOURCES})
  target_link_libraries(${sim} PRIVATE lvgl SDL2::SDL2)
  target_compile_options(${sim} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wno-missing-field-initializers>)
endforeach()
target_link_libraries(clock_sim PRIVATE clock_core)
target_link_libraries(pair_sim PRIVATE pair_core)
set_target_properties(pair_sim PROPERTIES EXCLUDE_FROM_ALL TRUE)  # only pair.sh needs it
