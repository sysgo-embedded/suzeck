# Target System Configuration
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

# Define the Cross-Compilers
# Check the location with `which aarch64-linux-gnu-gcc`
set(CMAKE_C_COMPILER /usr/bin/aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER /usr/bin/aarch64-linux-gnu-g++)

# Sysroot for standard libraries of target architecture
# set(CMAKE_SYSROOT /usr/aarch64-linux-gnu)

# Dependency library path
get_filename_component(PROJ_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(CYCLONEDDS_ARM64_LIB_DIR "${PROJ_ROOT}/deps/cyclonedds/aarch64")
list(APPEND CMAKE_LIBRARY_PATH "${CYCLONEDDS_ARM64_LIB_DIR}")
list(APPEND CMAKE_FIND_ROOT_PATH "${CYCLONEDDS_ARM64_LIB_DIR}")

# Search for headers and libraries in the TARGET (Sysroot)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
