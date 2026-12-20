cmake_minimum_required(VERSION 3.14)
project(MathTemplate LANGUAGES CXX C)

# Use C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# -------------------------------
# Warning flags (GCC/Clang)
# -------------------------------
add_library(project_warnings INTERFACE)

target_compile_options(project_warnings INTERFACE
  -Wall
  -Wextra
  -Wpedantic
  -Wconversion
  -Wshadow
  -Wsign-conversion
  -Wswitch-enum
  -Wnull-dereference
  -Wno-gnu-zero-variadic-macro-arguments
  -Wno-c2y-extensions
)

# -------------------------------
# Source variables
# -------------------------------


# -------------------------------
# Executable
# -------------------------------
add_executable(FolderSync)
set_target_properties(FolderSync PROPERTIES OUTPUT_NAME folder_sync)

# Executable sources
target_sources(FolderSync
  PRIVATE
  include/jwrap/yyjson/yyjson.c
  src/GlobMatcher.cpp
  src/main.cpp
  src/main_pipeline.cpp
  src/sync/sync_pipeline.cpp
  include/diff-match-patch/diff_match_patch.cc
  src/utils/diff/diff.cpp
  src/utils/file.cpp
  src/utils/str.cpp
  src/utils/time.cpp
)

# Executable include directories
target_include_directories(FolderSync
  PUBLIC
  src
  include
)

# Link executable to warning flags
target_link_libraries(FolderSync PRIVATE project_warnings)

# Vendored diff-match-patch is third-party code; keep project warnings off that file
set_source_files_properties(include/diff-match-patch/diff_match_patch.cc PROPERTIES COMPILE_OPTIONS "-w")

# -------------------------------
# Project generator
# -------------------------------
add_executable(ProjectGenerator)
set_target_properties(ProjectGenerator PROPERTIES OUTPUT_NAME project_generator)

target_sources(ProjectGenerator
  PRIVATE
  include/jwrap/yyjson/yyjson.c
  project_generator/main.cpp
)

target_include_directories(ProjectGenerator
  PUBLIC
  project_generator
  src
  include
)

target_link_libraries(ProjectGenerator PRIVATE project_warnings)

# -------------------------------
# Installation
# -------------------------------

# Install binary
install(TARGETS FolderSync ProjectGenerator
  RUNTIME DESTINATION bin
)

# Install headers
install(DIRECTORY include/ DESTINATION include FILES_MATCHING PATTERN "*.hpp")
