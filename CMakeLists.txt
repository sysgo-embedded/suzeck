#
# Please use build.sh
# 
# ./build.sh x86_64 
# or
# ./build.sh aarch64
#
# It will creates /build and /install folders in the project root,
# and will install the built library into /install folder.
#
# cmake -S . -B build -DAPP_TARGET_ARCH=x86_64 -DBUILD_SHARED_LIBS=OFF -DCMAKE_TOOLCHAIN_FILE=./toolchains/x86_64-linux.cmake -DCMAKE_BUILD_TYPE=Debug
# cmake --build build --target install
#

cmake_minimum_required(VERSION 3.27)

project(ocorapi
  DESCRIPTION
    "OCORA PI is the Railway Safety Middleware."
  VERSION "1.5.0"
  LANGUAGES C
)

# Set C Standard
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# 2. Extract the current Git commit hash (short 7-character version)
execute_process(
    COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_VARIABLE GIT_ERROR
)

# Fallback in case Git is not installed or repo is uninitialized
if(NOT GIT_COMMIT_HASH)
    set(GIT_COMMIT_HASH "unknown")
endif()

# 3. Check if an exact tag ALREADY exists on this commit
execute_process(
    COMMAND git describe --tags --exact-match HEAD
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_EXACT_TAG
    ERROR_QUIET
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

# 4. Set the final string based on whether the tag exists yet
if(GIT_EXACT_TAG)
    # Post-tag build
    set(FULL_VERSION_STRING "${GIT_EXACT_TAG}")
else()
    # Pre-tag / Test-run build (e.g., "1.2.0-g1a2b3c4")
    set(FULL_VERSION_STRING "${PROJECT_VERSION}-${GIT_COMMIT_HASH}")
endif()

# 5. Generate version.h in the build directory
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/templates/version.h.in
    ${CMAKE_CURRENT_SOURCE_DIR}/include/version.h
    @ONLY
)

# Enable each module of the OCORA PI middleware
add_compile_definitions(
    OCORAPI_FLOW_ENABLED=1          # Enable (1) or disable (0) Flow
    OCORAPI_RUNTIME_ENABLED=1       # Enable (1) or disable (0) Runtime of Flow
    OCORAPI_ADAPTER_ENABLED=1       # Enable (1) or disable (0) Adapter of Flow
    OCORAPI_CYCLONEDDS_ENABLED=1    # Enable (1) or disable (0) CycloneDDS of Flow
    OCORAPI_VOTING_ENABLED=1        # Enable (1) or disable (0) Voting
    OCORAPI_CONSENSUS_ENABLED=1     # Enable (1) or disable (0) Consensus
)

# Enable debug mode of each module
add_compile_definitions(
    OCORAPI_DEBUG_OCORA=0       # Enable (1) or disable (0) debug mode of OCORA
    OCORAPI_DEBUG_FLOW=0        # Enable (1) or disable (0) debug mode of Flow
    OCORAPI_DEBUG_RUNTIME=0     # Enable (1) or disable (0) debug mode of Runtime of Flow
    OCORAPI_DEBUG_ADAPTER=0     # Enable (1) or disable (0) debug mode of Adapter of Flow
    OCORAPI_DEBUG_VOTING=0      # Enable (1) or disable (0) debug mode of Voting
    OCORAPI_DEBUG_CONSENSUS=0   # Enable (1) or disable (0) debug mode of Consensus
)

# Target architecture
if(NOT APP_TARGET_ARCH)
    message(FATAL_ERROR "APP_TARGET_ARCH not defined. Please provide it using -DAPP_TARGET_ARCH=x86_64 or aarch64")
endif()

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/install/${APP_TARGET_ARCH}" CACHE PATH "Default install path" FORCE)
endif()

set(LIB_CYCLONEDDS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/cyclonedds/${APP_TARGET_ARCH}" 
    CACHE PATH "Path to CycloneDDS install directory")

set(LIB_RAFT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/raft/${APP_TARGET_ARCH}" 
    CACHE PATH "Path to Raft install directory")

#set(LIB_OPEN62541_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/open62541/${APP_TARGET_ARCH}"
#    CACHE PATH "Path to Open62541 install directory")


add_library(CycloneDDS::ddsc STATIC IMPORTED GLOBAL)
set_target_properties(CycloneDDS::ddsc PROPERTIES
    IMPORTED_LOCATION "${LIB_CYCLONEDDS_DIR}/lib/libddsc.a"
    INTERFACE_INCLUDE_DIRECTORIES "${LIB_CYCLONEDDS_DIR}/include"
)

add_library(Raft::raft STATIC IMPORTED GLOBAL)
set_target_properties(Raft::raft PROPERTIES
    IMPORTED_LOCATION "${LIB_RAFT_DIR}/lib/libraft.a"
    INTERFACE_INCLUDE_DIRECTORIES "${LIB_RAFT_DIR}/include"
)

# Collect Source Files
file(GLOB_RECURSE SOURCES 
    "src/log.c"
    "src/ocora.c"
    "src/flow/*.c"
    "src/flow/runtime/*.c"
    "src/flow/adapter/*.c"
    "src/flow/adapter/cyclonedds/*.c"
    "src/voting/*.c"
    "src/helpers/*.c"
    "src/consensus/*.c"
)

# Define the OCORA PI Library
add_library(ocorapi STATIC ${SOURCES})

target_include_directories(ocorapi 
    PUBLIC 
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE 
        # Internal headers needed only for compilation
        ${CMAKE_CURRENT_SOURCE_DIR}/src/flow
        ${CMAKE_CURRENT_SOURCE_DIR}/src/flow/runtime
        ${CMAKE_CURRENT_SOURCE_DIR}/src/flow/adapter
        ${CMAKE_CURRENT_SOURCE_DIR}/src/flow/adapter/cyclonedds
        ${CMAKE_CURRENT_SOURCE_DIR}/src/voting
        ${CMAKE_CURRENT_SOURCE_DIR}/src/helpers
        ${CMAKE_CURRENT_SOURCE_DIR}/src/consensus
)

# Link External Libraries
target_link_libraries(ocorapi 
    PUBLIC 
        CycloneDDS::ddsc 
        Raft::raft 
        )

include(GNUInstallDirs)

install(TARGETS ocorapi
    EXPORT ocorapiTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# This creates ocorapiTargets.cmake so other projects can find_package(ocorapi)
install(EXPORT ocorapiTargets
    FILE ocorapiTargets.cmake
    NAMESPACE ocorapi::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ocorapi
)