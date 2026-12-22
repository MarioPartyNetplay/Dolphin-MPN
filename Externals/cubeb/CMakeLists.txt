if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cubeb/CMakeLists.txt")
  message(FATAL_ERROR "cubeb submodule missing. Run git submodule update --init --recursive")
endif()

set(BUILD_SHARED_LIBS OFF)
set(USE_AAUDIO OFF CACHE INTERNAL "Force-disable AAudio (Requires Android >= 8.0 and we target 7.0)" FORCE)
set(CMAKE_DISABLE_FIND_PACKAGE_Doxygen ON)
set(BUILD_TESTS OFF)
set(BUILD_TOOLS OFF)
set(USE_SANITIZERS OFF)
set(BUNDLE_SPEEX ON)

find_program(CARGO_BIN cargo)
if(CARGO_BIN)
  set(BUILD_RUST_LIBS ON)
endif()

add_subdirectory(cubeb "${CMAKE_CURRENT_BINARY_DIR}/cubeb" EXCLUDE_FROM_ALL)

add_library(cubeb::cubeb ALIAS cubeb)
