![Header banner](./images/header.png)

## Compile application from source code along with OCORA PI middleware

### 1. Generate Source Code from the Application Manifest
Run the following command:
`scripts/run.py --manifest <PATH/TO/MANIFEST>/<MANIFEST>.json --target <TARGET_ARCH> --skip-build`

This command generates the following folders and files in `<PATH/TO/MANIFEST>`:
```
<PATH/TO/MANIFEST>/
├── src/
│   ├── app.manifest.h
│   ├── app.manifest.c
│   └── <FUNCTIONAL ACTORS>.c
├── idl/
|   |── <FLOW NAMES>.h
│   |── <FLOW NAMES>.c
│   └── <FLOW NAMES>.idl
├── deploy/
|   |── <FUNCTIONAL ACTORS>-entrypoint.sh
│   |── <FUNCTIONAL ACTORS>.dockerfile
|   └── <FUNCTIONAL ACTORS>.yaml
|── README.md
└── CMakeLists.txt
```
### 2. Implement Application Logic
Update the generated <FUNCTIONAL_ACTORS>.c source files located in:
`<PATH/TO/MANIFEST>/src`
Add the application logic as required.

### 3. Build the Application
There are two stages to build the application and prepare a docker image.

#### 3.1. Compile Using the CMake File to generate the app binary
Run the following commands:
`cmake -S . -B build -DAPP_TARGET_ARCH=x86_64 -DCMAKE_TOOLCHAIN_FILE=../../toolchains/x86_64-linux.cmake`
`cmake --build build --target install`
After running these commands, the final executables will be generated in `<PATH/TO/MANIFEST>/install` folder.

#### 3.2. Build a Docker Image
Use the generated Dockerfile located in the deploy directory.  
Run the following commands from the <PATH/TO/MANIFEST> directory:
`docker buildx build --platform linux/amd64 -f deploy/<APPLICATION-NAME>.dockerfile -t <DOCKER-ACCOUNT>/<APPLICATION-NAME>-x86:<VERSION> --push .`  
After these commands complete, the Docker image will be available in the repository of <DOCKER_ACCOUNT> in the Docker registry.