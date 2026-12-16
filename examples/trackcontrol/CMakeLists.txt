#
# Please run the following commands to build the OCORAPI Application
#
# cmake -S . -B build -DAPP_TARGET_ARCH=x86_64 -DCMAKE_TOOLCHAIN_FILE=../../toolchains/x86_64-linux.cmake
# cmake --build build --target install
#

cmake_minimum_required(VERSION 3.20)
project(SimpleTrackControl_actors LANGUAGES C)

include(GNUInstallDirs)

if(NOT APP_TARGET_ARCH)
    message(FATAL_ERROR "APP_TARGET_ARCH is not set. Pass -DAPP_TARGET_ARCH=x86_64 or aarch64")
endif()

# Enable each module of the OCORA PI middleware
add_compile_definitions(
    OCORAPI_FLOW_ENABLED=1          # Enable (1) or disable (0) Flow
    OCORAPI_RUNTIME_ENABLED=1       # Enable (1) or disable (0) Runtime of Flow
    OCORAPI_ADAPTER_ENABLED=1       # Enable (1) or disable (0) Adapter of Flow
    OCORAPI_CYCLONEDDS_ENABLED=1    # Enable (1) or disable (0) CycloneDDS of Flow
    OCORAPI_VOTING_ENABLED=1        # Enable (1) or disable (0) Voting
    OCORAPI_CONSENSUS_ENABLED=1     # Enable (1) or disable (0) Consensus
)
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/install/${APP_TARGET_ARCH}" CACHE PATH "Default install path" FORCE)
endif()
set(CYCLONEDDS_DIR "/path/to/project/ocora-pi/deps/cyclonedds/${APP_TARGET_ARCH}")
set(RAFT_DIR "/path/to/project/ocora-pi/deps/raft/${APP_TARGET_ARCH}")
set(OCORAPI_DIR "/path/to/project/ocora-pi/install/${APP_TARGET_ARCH}")

find_package(Threads REQUIRED)

set(APP_IDL_DIR ${CMAKE_CURRENT_LIST_DIR}/idl)
file(GLOB_RECURSE APP_IDL_GENERATED_C "${APP_IDL_DIR}/*.c")
file(GLOB_RECURSE APP_IDL_GENERATED_H "${APP_IDL_DIR}/*.h")

add_custom_target(app_idl_codegen DEPENDS ${APP_IDL_GENERATED_C} ${APP_IDL_GENERATED_H})

set(APP_EXTERNAL_LIBS
    "${OCORAPI_DIR}/lib/libocorapi.a"
    "${CYCLONEDDS_DIR}/lib/libddsc.a"
    "${RAFT_DIR}/lib/libraft.a"
    "m"
    "rt"
    "dl"
)

set(APP_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}
    ${APP_IDL_DIR}
    ${OCORAPI_DIR}/include
    ${CYCLONEDDS_DIR}/include
    ${RAFT_DIR}/include
)

# ================================
# Common function for executables
# ================================
function(configure_app TARGET_NAME SOURCE_FILE)
    add_executable(${TARGET_NAME}
        ${SOURCE_FILE}
        ${CMAKE_CURRENT_LIST_DIR}/src/app.manifest.c
        ${APP_IDL_GENERATED_C}
    )
    target_include_directories(${TARGET_NAME} PRIVATE ${APP_INCLUDE_DIRS})
    target_link_libraries(${TARGET_NAME} PRIVATE Threads::Threads ${APP_EXTERNAL_LIBS})
    target_compile_features(${TARGET_NAME} PRIVATE c_std_99)
    target_compile_definitions(${TARGET_NAME} PRIVATE _POSIX_C_SOURCE=200809L)
    add_dependencies(${TARGET_NAME} app_idl_codegen)
    install(TARGETS ${TARGET_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_PREFIX})
endfunction()
# ================================
# Targets
# ================================


configure_app(axlecounterentrance ${CMAKE_CURRENT_LIST_DIR}/src/axlecounterentrance.c)
configure_app(axlecounterexit ${CMAKE_CURRENT_LIST_DIR}/src/axlecounterexit.c)
configure_app(signalentrance ${CMAKE_CURRENT_LIST_DIR}/src/signalentrance.c)
configure_app(trackcontrol ${CMAKE_CURRENT_LIST_DIR}/src/trackcontrol.c)

message(STATUS "Configured ${PROJECT_NAME} with ${EXTERNAL_LIB_DIR}")