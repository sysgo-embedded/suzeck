![Header banner](./docs/images/header.png)

## OCORA PI Middleware
This project provides a reference implementation of the [the OCORA PI Standard](https://github.com/OCORA-Public/Publications/blob/master/12_OCORA%20Release%20R6/OCORA-TWS03-030_SCP_Specification_of_the_PI_API_between_Application_and_Platform.pdf).   
For details on the architectural design, interface specifications and building the middleware, please refer to the [Doxygen documentation](https://sysgo-embedded.github.io/suzeck/html).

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
git clone https://github.com/sysgo-embedded/suzeck.git
cd suzeck
```

## Build instructions

1. [Instructions to build OCORA PI middleware library](docs/OCORA_BUILD.md)
2. [Instructions to generate OCORA PI application source codes and compile them](docs/APP_BUILD.md)
3. [Detailed documentation about the code generation](docs/CODE_GEN.md)


**SuzECK** (Secure, safe, authorized & certifiable Edge & Cloud Key components) is the open reference materials for a **Safe Computing Platform (SCP)** aimed at safety-critical rail connectivity—from edge to cloud. This repository supports the [OCORA SCP PI API](https://github.com/OCORA-Public/Publications/blob/master/00_OCORA%20Latest%20Publications/Latest%20Release/OCORA-TWS03-030_SCP_Specification_of_the_PI_API_between_Application_and_Platform.pdf) with a functional open-source reference implementation and related project assets; proprietary safety adaptations are maintained separately.
### Repository contents
| Path | Description |
|------|-------------|
| `docker/` | Container-based setup for the SCP reference environment |
| `20240705 RT-Cloud 2024 Keynote speech/` | RT-Cloud 2024 keynote presentation and supporting materials |
| `graphics/` | Project and funding logos (e.g. EU / sponsor artwork) |
| 'benchmarks-k8s-vs-k3s' | framework for benchmarking and comparing Kubernetes distributions |
Root-level assets include `SuzECK_Project_Graphic.png`, `SuzECK_logo_white.png`, and project documentation below. The repository is under the [MIT License](LICENSE).

# Other Suzeck-related work

<img src="/SuzECK_Project_Graphic.png" width="250">

## Description:
The networking of safety-critical systems in the rail sector, requires the use of intelligent and  safe and functional connectivity platforms, such as Cloud services. The Suzeck project creates a safe computing platform (SCP). A platform-independent application programming interface (PI API) is planned between safety-relevant areas in the rail sector and Cloud and Edge applications. This creates a safety layer and supports portability between applications from different providers. The safe computing platform is supported by a functional open source reference implementation and other proprietary safety adaptations. The project is based on the SCP PI standard, which was developed in collaboration with European railroads (Germany, France, Netherlands, Switzerland).

## Project outcome: 
Suzeck – Secure, safe, authorized & certifiable Edge & Cloud Key components – provides a safe compute platform for a decentralised environment, enabling a software infrastructure for the advanced usage of data processing resources from Cloud to Edge for safety-critical environments. The SuzECK project creates a safe computing platform (SCP), which includes a reference implementation of the platform-independent application programming interface (OCORA PI API https://github.com/OCORA-Public/Publications/blob/master/00_OCORA%20Latest%20Publications/Latest%20Release/OCORA-TWS03-030_SCP_Specification_of_the_PI_API_between_Application_and_Platform.pdf).

## Acknowlegdment
The Suzeck project gratefully acknowledges (partial) public funding from the European Union NextGenerationEU within the Important Project of Common European Interest – Cloud Infrastructures and Services (IPCEI-CIS) under grant agreement 13IPC023.

<img src="/graphics/8ra-logo.jpg" width="250">
<img src="/graphics/logo_sponsored_funding_eu_de.png" width="250">
