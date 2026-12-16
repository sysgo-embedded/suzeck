![Header banner](./images/header.png)

# Manifest Generation Pipeline

`scripts/run.py` orchestrates the OCORA PI build pipeline. When invoked with
`--target <TARGET_ARCH> --skip-build`, it performs the manifest parsing and artifact generation steps described below.

The Code generator outputs files across four directories:

* `/root/src`: Contains __app.manifest.h__, __app.manifest.c__, and the functional actor template source code for core C/C++ implementation.
* `/root/idl`: Contains the flow message IDL (Interface Definition Language) files and its source files used to define communication structures.
* `/root`: Contains __CMakeLists.txt__ for building the codebase and __README.md__ for instructions on how to build applications, and how to deploy through k8s.
* `/root/deploy`: Contains the dockerfile, kubernetes deployment yaml, and entrypoint script required for containerization and Kubernetes orchestration.

## Usage

```bash
  scripts/run.py \
  --manifest examples/1to1/trackcontrol.json \
  --target x86_64 \
  --skip-build
```

### Key Arguments
- `--manifest` (required): Path to the functional application JSON manifest.
- `--target`: Target architecture of the applications. For example, if a target is ARM64, it would be `aarch64`.
- `--skip-build`: Skip the CMake build/install portion of the pipeline when only code generation is required.

### Output Layout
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
