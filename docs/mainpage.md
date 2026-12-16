![Header banner](./images/header.png)

# 1. Overview
The OCORA PI middleware design decisions have been made in accordance with the OCORA PI specification. However, the specification remains relatively generic and high-level, providing limited guidance on the concrete implementation of the middleware.

Orchestration, replication, and deployment aspects are addressed through established cloud-native technologies, namely Kubernetes and containerization, to meet maintainability, availability, and reliability requirements.

From a safety perspective, OCORA PI needs to address several key aspects, including communication and voting mechanisms between system components distributed across the network, fault detection and recovery mechanisms, and local state synchronization among replicas.

Within the scope of the SUZECK project, our primary focus has been on these safety-related middleware aspects, particularly local state synchronization, communication with voting mechanisms, and fault detection and recovery.

The architecture has four main levels:

* OS: Operating system providing the underlying execution environment.
* Compute Element: Physical or virtual computing platform hosting the container infrastructure.
* Container Runtime: Execution environment hosting containers and their processes.
* OCORA PI Middleware and Application: Middleware services supporting the OCORA PI application.

The diagram also illustrates:

Multiple Compute Elements (CEs) can exist on different hardware platforms.
Multiple containers can run within the container environment, associated with different Functional Actors (FAs).
Kubernetes and Kubelet are used for orchestration and container management.

# 2. Architectural Design for OCORA PI middleware

\image html ocora.png "OCORA PI architectural design"

## 2.1. Operating System (OS)

The OS is the foundation of the architecture. It provides:

* Process and thread management.
* Memory management.
* CPU scheduling.
* Device drivers and hardware access.
* Networking stack.
* System calls and POSIX interfaces.

The OS is responsible for providing the basic execution environment. It does not inherently provide the safety properties required by the complete distributed OCORA PI system.

## 2.2. Compute Element (CE)

A Compute Element represents a computing platform on which the OCORA PI software is deployed. 

The diagram explicitly indicates that multiple CEs, but at different HWs. This means that an OCORA PI system can consist of several computing nodes, potentially using different hardware platforms.

For example:

* CE1: Industrial x86 computer.
* CE2: ARM-based embedded computer.
* CE3: Another independent computing platform.

Each CE has its own OS and container infrastructure. This is particularly important for distributed fault-tolerant architectures because replicas can be deployed across different computing elements.

Deploying replicas on different CEs can reduce the impact of certain hardware or node failures. However, it does not automatically guarantee fault independence.

## 2.3. Kubelet

Kubelet is the Kubernetes node agent. It runs on each Compute Element and communicates with the Kubernetes control plane.

Its responsibilities include:

* Managing containers assigned to its node.
* Monitoring container and pod status.
* Ensuring that the desired workloads are running.
* Reporting node and workload status.
* Interacting with the container runtime.

For example, if a container terminates unexpectedly, Kubelet can work with the container runtime and Kubernetes reconciliation mechanisms to restart it, depending on the configured workload policy.

Important distinction: Kubelet is not the OCORA PI fault-handling mechanism. It handles infrastructure-level workload management. Application-level fault detection, voting, and state recovery require additional mechanisms that are addressed by OCORA PI middleware.

## 2.4. Container Engine

The Container Engine provides the functionality required to execute and manage containers.

It is responsible for:

* Creating and starting containers.
* Stopping and removing containers.
* Managing container images.
* Managing container lifecycle operations.
* Providing the runtime interface used by Kubernetes.

In a typical Kubernetes deployment, Kubelet communicates with the container runtime through the Container Runtime Interface (CRI).

Examples of container runtimes include containerd and CRI-O.

## 2.5. Container Runtime

The Container Runtime is the execution environment in which the application and OCORA PI middleware components operate.

The diagram explicitly indicates that Multiple containers, but different Functional Actors (FA). This means that multiple containers that run different Functional Actors can be deployed on same compute element.

For example, one functional actor might contain a control application, while another contains a monitoring or communication application.

The main benefits of this separation include:

* Deployment isolation.
* Independent lifecycle management.
* Common failure preventation for replicas of same functional actor at same compute element.
* Maintainability.
* Software modularity.

However, container isolation should not be confused with complete fault isolation. Containers may still share the same kernel, hardware, memory subsystem, and network infrastructure.

## 2.6. OCORA PI Application

This is the application layer. It contains the actual railway application functionality implemented using OCORA PI middleware services.

For example, an application could implement:

* Train control functions.
* Railway subsystem coordination.
* Interlocking-related functionality.
* Monitoring and supervision.

The application uses OCORA PI services rather than implementing all distributed communication, coordination, and fault-management mechanisms itself.

## 2.7. OCORA PI middleware layer

The OCORA PI middleware consists of several components that collectively support distributed application execution.

### 2.7.1 OCORA PI Flow

The Flow component is represented as a major middleware component responsible for managing or supporting the execution of application communications within OCORA PI.

### 2.7.2 OCORA PI Flow Adaptor

The Flow Adaptor is positioned between OCORA PI Flow and DDS. It provides an adaptation layer between the OCORA PI Flow abstraction and the underlying communication middleware.

* Adapting flow communication to DDS.
* Mapping application-level communication to middleware communication.
* Hiding some details of the underlying transport mechanism for portability of a different DDS implementations.

The architectural separation is useful because it decouples the application flow logic from the communication implementation.

### 2.7.3 DDS (Data Distribution Service)

DDS is a middleware standard for data-centric distributed communication. It is commonly used in distributed and real-time systems. Its communication model is based on the publish-subscribe paradigm.

DDS provides communication-related Quality of Service (QoS) policies, including:

* Reliability.
* Durability.
* Deadline.
* Liveliness.
* History.

DDS reliability is not equivalent to application-level fault tolerance. Reliable message delivery does not guarantee that the received data is correct, that a sender is functioning correctly, or that distributed replicas have consistent application states.

### 2.7.4 OCORA PI Voting

Voting is an important mechanism in redundant distributed systems. When multiple replicas execute the same application functionality, their messages that are sent through the flow can be compared to detect inconsistencies or tolerate certain faults based on MooN configuration.

### 2.7.5 OCORA PI Consensus

While voting typically compares outputs or values, consensus concerns achieving agreement among distributed participants on a local system state and selection of leader.

For example, distributed components need to agree on:

* Which replica is active.
* Whether a particular state transition is accepted.
* Which a participant is authoritative to communicate with external parties.

Consensus protocols generally require mechanisms for coordinating participants despite communication delays and failures.

### 2.7.6 OCORA PI Health Monitoring

Health Monitoring is responsible for monitoring the operational status of OCORA PI components. Typical monitoring aspects include:

* Component availability.
* Heartbeat monitoring.
* Communication status.
* Execution status.
* Detection of unresponsive components.

For example, a component periodically send heartbeat messages. If the expected heartbeat is not received within a configured timeout, the monitoring mechanism can identify a potential failure.

Health Monitoring can provide information to the Fault Handling component. It is important to distinguish between detecting a failure and determining that a component is faulty. A missing heartbeat might also result from network congestion, scheduling delays, or temporary communication problems.

### 2.7.7 OCORA PI Fault Handling

Fault Handling is responsible for managing faults detected within the system. Typical responsibilities may include:

* Processing fault notifications.
* Initiating recovery procedures.
* Handling failed components.
* Coordinating component restart or replacement.
* Supporting degraded operation or system recovery.