![Header banner](./docs/images/header.png)

## OCORA PI Middleware
This project provides a reference implementation of the [the OCORA PI Standard](https://github.com/OCORA-Public/Publications/blob/master/12_OCORA%20Release%20R6/OCORA-TWS03-030_SCP_Specification_of_the_PI_API_between_Application_and_Platform.pdf).   
For details on the architectural design, interface specifications and building the middleware, please refer to the [Doxygen documentation](./docs/html/index.html).

### Dependencies required for OCORA PI middleware

To build the OCORA PI middleware, the following software must be installed on a Linux host:

  * GCC compiler;
  * GIT version control system;
  * Python;
  * [CMake](https://cmake.org/download/), version 3.27 or later;
  * [CycloneDDS](https://github.com/eclipse-cyclonedds/cyclonedds/tree/master) built and installed `./deps` folder as a static library;
  * [Raft](https://github.com/RedisLabs/raft), please note that it has been built and installed `./deps` folder as a static library;
  * [Kubernetes](https://ubuntu.com/kubernetes/install) on test computers;
  * [Docker](https://docs.docker.com/engine/install/) on test computers;

### Testing OCORA PI middleware

To test the compiled applications, the following setup is required:

- **At least two host machines**
  - One machine configured as the **Kubernetes control plane**
  - One machine configured as a **Kubernetes worker node**

Both machines must have the following software installed:

- **Kubernetes (k8s)**
- **Docker Engine**

## Clone the Repository

To clone the project, run:

```bash
git clone https://git.sysgo.com/enj/ocora-pi.git
cd ocora-pi
```

## Build instructions

1. [Instructions to build OCORA PI middleware library](docs/OCORA_BUILD.md)
2. [Instructions to generate OCORA PI application source codes and compile them](docs/APP_BUILD.md)
3. [Detailed documentation about the code generation](docs/CODE_GEN.md)
