if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../mGBA/mgba/CMakeLists.txt")
  message(FATAL_ERROR "mGBA submodule missing. Run git submodule update --init --recursive")
endif()

set(LIBMGBA_ONLY ON)
set(USE_LZMA ON)

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../mGBA/mgba"
                 "${CMAKE_CURRENT_BINARY_DIR}/mgba")

# Use crc32 function from zlib rather than a handrolled one.
target_compile_definitions(mgba PRIVATE HAVE_CRC32)
target_link_libraries(mgba ZLIB::ZLIB)

# We use these API features to load BIOS, ROM and save files.
target_compile_definitions(mgba INTERFACE ENABLE_VFS ENABLE_DIRECTORIES)

if(ANDROID)
  # We use VFileFromFD API with OpenAndroidContent.
  target_compile_definitions(mgba INTERFACE ENABLE_VFS_FD)
  # Missing function.
  target_compile_definitions(mgba PRIVATE futimes=futimens)
endif()

add_library(mGBA::mgba ALIAS mgba)