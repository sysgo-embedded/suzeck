# Declare the automatic buildx variable so Docker fills it
ARG TARGETARCH

# Stage 1: Map Docker's target architecture to your custom directory names
# If TARGETARCH is amd64
FROM scratch AS binary-selector-amd64
COPY install/x86_64/subscribers /chosen-install

# If TARGETARCH is arm64
FROM scratch AS binary-selector-arm64
COPY install/aarch64/subscribers /chosen-install

FROM binary-selector-${TARGETARCH} AS final-binary-source

# Stage 2: Runtime environment
FROM ubuntu:24.04

# Set up work directory
WORKDIR /app

# 1. Install system runtime dependencies if needed
RUN apt-get update && apt-get install -y  gdb libstdc++6     ca-certificates     && rm -rf /var/lib/apt/lists/*


# 2. Copy the executable binaries
COPY --from=final-binary-source /chosen-install /app/bin/subscribers

RUN chmod +x /app/bin/subscribers

# 3. Set the entrypoint
ENTRYPOINT ["/app/bin/subscribers"]
