#!/bin/bash
#
# This script is to build OCORA PI middleware as a shared library
# Please run the following command:
#
# ./build.sh x86_64 
# or
# ./build.sh aarch64
# 

set -e

if [ $# -lt 1 ]; then
    echo "Usage: $0 <x86_64|aarch64>"
    exit 1
fi

ARCH=$1

case "$ARCH" in
    x86_64)
        TOOLCHAIN=./toolchains/x86_64-linux.cmake
        DEPS_CYCLONEDDS=deps/cyclonedds/x86_64
        DEPS_RAFT=deps/raft/x86_64
        ;;
    aarch64)
        TOOLCHAIN=./toolchains/aarch64-linux.cmake
        DEPS_CYCLONEDDS=deps/cyclonedds/aarch64
        DEPS_RAFT=deps/raft/aarch64
        ;;
    *)
        echo "Unsupported architecture: $ARCH"
        echo "Supported: x86_64 aarch64"
        exit 1
        ;;
esac

BUILD_DIR=build-${ARCH}

cmake -S . -B ${BUILD_DIR} \
      -DAPP_TARGET_ARCH=${ARCH} \
      -DCMAKE_INSTALL_PREFIX=./install/${ARCH} \
      -DLIB_CYCLONEDDS_DIR=${DEPS_CYCLONEDDS} \
      -DLIB_RAFT_DIR=${DEPS_RAFT} \
      -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_C_FLAGS="-DOCORAPI_DEBUG" \
      -DCMAKE_TOOLCHAIN_FILE=${TOOLCHAIN}

cmake --build ${BUILD_DIR} --target install
