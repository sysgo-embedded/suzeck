
# Declare the automatic buildx variable so Docker fills it
ARG TARGETARCH

# Stage 1: Map Docker's target architecture
# If TARGETARCH is amd64
FROM scratch AS binary-selector-amd64
COPY install/x86_64/axlecounterentrance /chosen-install

# If TARGETARCH is arm64
FROM scratch AS binary-selector-arm64
COPY install/aarch64/axlecounterentrance /chosen-install

FROM binary-selector-${TARGETARCH} AS final-binary-source

# Stage 2: Runtime environment
FROM ubuntu:24.04

# Set up work directory
WORKDIR /app

# Install system runtime dependencies if needed
RUN apt-get update && apt-get install -y     libstdc++6     ca-certificates     dnsutils     && rm -rf /var/lib/apt/lists/*


# Copy the executable binaries
COPY --from=final-binary-source /chosen-install /app/bin/axlecounterentrance
COPY deploy/axlecounterentrance-entrypoint.sh /app/bin/axlecounterentrance-entrypoint.sh

RUN chmod +x /app/bin/axlecounterentrance /app/bin/axlecounterentrance-entrypoint.sh

# Set the entrypoint
ENTRYPOINT ["/app/bin/axlecounterentrance-entrypoint.sh"]
