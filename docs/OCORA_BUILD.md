![Header banner](./images/header.png)

## OCORA PI Middleware Build Configuration

To build it as static library, `build.sh` script should be run for a specific target architecture:
```bash
./build.sh <TARGET_ARCH> 
```
For ARM-64 architecture, `./build.sh aarch64`  
For x86-64 architecture, `./build.sh x86_64`

If you want to build the middleware from cmake instead of using `build.sh` script,the following options should be considered.
In addition to the standard CMake options, the OCORA PI middleware build supports the following configuration parameters defined through CMake variables:
* `-DAPP_TARGET_ARCH=<TARGET_ARCH> `: Defines the target architecture.
* `-DCMAKE_INSTALL_PREFIX=<INTSALL_DIR>`: Specifies the installation directory for the OCORA PI library.
* `-DLIB_CYCLONEDDS_DIR=/deps/cyclonedds/<TARGET_ARCH>`: Defines the path to the CycloneDDS dependency. CycloneDDS is already precompiled for both __x86__ and __ARM64__ architectures.
* `-DLIB_RAFT_DIR=/deps/raft/<TARGET_ARCH>`: Defines the path to the Redis Raft dependency. Raft is already precompiled for both __x86__ and __ARM64__ architectures.
* `-DCMAKE_C_FLAGS="-DOCORAPI_DEBUG"`: Enables debug mode for the OCORA PI library.
* `-DCMAKE_TOOLCHAIN_FILE=./toolchains/<TARGET_ARCH>.cmake`: Selects the toolchain file used for cross-compilation for the target architecture.

The following build instructions have been tested on Ubuntu/Linux systems.

Build on Ubuntu for x86-64 architecture:

```bash
cmake -S . -B build \
    -DCMAKE_INSTALL_PREFIX=./install/x86_64 \
    -DAPP_TARGET_ARCH=x86_64 \
    -DLIB_CYCLONEDDS_DIR=/deps/cyclonedds/x86_64 \
    -DLIB_RAFT_DIR=/deps/raft/x86_64 \
    -DCMAKE_TOOLCHAIN_FILE=./toolchains/x86_64-linux.cmake
cmake --build build --target install
```

After executing these commands, the OCORA PI shared library will be installed in the directory specified by CMAKE_INSTALL_PREFIX.