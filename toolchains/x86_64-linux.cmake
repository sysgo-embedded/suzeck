# Target System Configuration
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

# Define the Cross-Compilers
# The standard naming convention for this cross-compiler is "x86_64-linux-gnu-*"
set(CMAKE_C_COMPILER x86_64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER x86_64-linux-gnu-g++)

# Dependency library path
get_filename_component(PROJ_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(CYCLONEDDS_X86_LIB_DIR "${PROJ_ROOT}/deps/cyclonedds/x86")
list(APPEND CMAKE_LIBRARY_PATH "${CYCLONEDDS_X86_LIB_DIR}")
list(APPEND CMAKE_FIND_ROOT_PATH "${CYCLONEDDS_X86_LIB_DIR}")

# Search for headers and libraries in the TARGET (Sysroot)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

