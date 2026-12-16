from __future__ import annotations
from pathlib import Path
from .shared import write_file


def generate_dockerfile(
    filename: str,
    out_dir: Path,
    base_ubuntu: str = "24.04",
):
    _generate_dockerfile(filename.lower(), out_dir, base_ubuntu)
    _generate_entrypoint_script(filename.lower(), out_dir)


def _generate_dockerfile(filename: str, out_dir: Path, base_ubuntu: str) -> None:
    content = f"""
# Declare the automatic buildx variable so Docker fills it
ARG TARGETARCH

# Stage 1: Map Docker's target architecture
# If TARGETARCH is amd64
FROM scratch AS binary-selector-amd64
COPY install/x86_64/{filename} /chosen-install

# If TARGETARCH is arm64
FROM scratch AS binary-selector-arm64
COPY install/aarch64/{filename} /chosen-install

FROM binary-selector-${{TARGETARCH}} AS final-binary-source

# Stage 2: Runtime environment
FROM ubuntu:{base_ubuntu}

# Set up work directory
WORKDIR /app

# Install system runtime dependencies if needed
RUN apt-get update && apt-get install -y     libstdc++6     ca-certificates     dnsutils     && rm -rf /var/lib/apt/lists/*


# Copy the executable binaries
COPY --from=final-binary-source /chosen-install /app/bin/{filename}
COPY deploy/{filename}-entrypoint.sh /app/bin/{filename}-entrypoint.sh

RUN chmod +x /app/bin/{filename} /app/bin/{filename}-entrypoint.sh

# Set the entrypoint
ENTRYPOINT ["/app/bin/{filename}-entrypoint.sh"]
"""
    out_path = out_dir / f"{filename}.dockerfile"
    write_file(out_path, content)
    print(f"Successfully generated {filename}.dockerfile")


def _generate_entrypoint_script(filename: str, out_dir: Path) -> None:
    # OCORAPI_PEERS is a space-separated list of "service:expected_count" pairs.
    # The script waits for each service to have the expected number of IPs in DNS
    # (using nslookup, which queries CoreDNS directly and returns all A records),
    # then builds CYCLONEDDS_URI with explicit IPs for every peer replica.
    # This bypasses glibc getaddrinfo returning only the first IP for a headless service.
    script = """\
#!/bin/sh
# OCORAPI_PEERS: space-separated "service:expected_count" pairs.
# Waits for each peer service to have the expected number of pod IPs in DNS,
# then builds CYCLONEDDS_URI with explicit IP addresses so CycloneDDS discovers
# all replicas.  nslookup queries CoreDNS directly and returns all A records;
# glibc getaddrinfo (used by CycloneDDS internally) returns only the first.

PEERS_XML=""

for peer_spec in ${OCORAPI_PEERS}; do
    svc=$(echo "$peer_spec"   | cut -d: -f1)
    want=$(echo "$peer_spec"  | cut -d: -f2)

    echo "[entrypoint] Waiting for ${want} replica(s) of ${svc} in DNS..."
    while true; do
        IPS=$(nslookup "$svc" 2>/dev/null | awk '/^Name:/{p=1} p && /^Address:/{print $NF}')
        n=0
        for ip in $IPS; do n=$((n + 1)); done
        if [ "$n" -ge "$want" ]; then
            echo "[entrypoint] ${svc}: found ${n} IP(s)"
            break
        fi
        echo "[entrypoint] ${svc}: found ${n}/${want}. Retrying in 2s..."
        sleep 2
    done

    for ip in $IPS; do
        PEERS_XML="${PEERS_XML}<Peer Address=\\"${ip}\\"/>"
    done
done

export CYCLONEDDS_URI="<CycloneDDS><Domain><General><AllowMulticast>spdp</AllowMulticast></General><Discovery><Peers>${PEERS_XML}</Peers></Discovery></Domain></CycloneDDS>"
echo "[entrypoint] CYCLONEDDS_URI=${CYCLONEDDS_URI}"

exec /app/bin/""" + filename + """ "$@"
"""
    script_path = out_dir / f"{filename}-entrypoint.sh"
    write_file(script_path, script)
    script_path.chmod(0o755)
    print(f"Successfully generated {filename}-entrypoint.sh")


if __name__ == "__main__":
    generate_dockerfile()
