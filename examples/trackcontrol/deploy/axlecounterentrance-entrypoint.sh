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
        PEERS_XML="${PEERS_XML}<Peer Address=\"${ip}\"/>"
    done
done

export CYCLONEDDS_URI="<CycloneDDS><Domain><General><AllowMulticast>spdp</AllowMulticast></General><Discovery><Peers>${PEERS_XML}</Peers></Discovery></Domain></CycloneDDS>"
echo "[entrypoint] CYCLONEDDS_URI=${CYCLONEDDS_URI}"

exec /app/bin/axlecounterentrance "$@"
