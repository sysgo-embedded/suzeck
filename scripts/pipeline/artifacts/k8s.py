"""Generation helper for k8s artifacts."""

from __future__ import annotations
import yaml
from pathlib import Path
from .shared import write_file


def _literal_str_representer(dumper, data):
    if '\n' in data:
        return dumper.represent_scalar('tag:yaml.org,2002:str', data, style='|')
    return dumper.represent_scalar('tag:yaml.org,2002:str', data)


yaml.add_representer(str, _literal_str_representer)


def generate_k8s_resources(
    filename: str,
    out_dir: Path,
    discovery_service: str,
    deployment_name: str,
    label_name: str,
    replica_count: int = 1,
    image_tag: str = "<DOCKER_ACCOUNT>/<APPLICATION>:<VERSION>",
    peer_services: list = None,
    ):
    """Generate Kubernetes Service + StatefulSet YAML.

    All actors use an entrypoint script that resolves peer IPs at runtime and
    sets CYCLONEDDS_URI with explicit addresses.

    peer_services is a list of dicts: {"service": str, "count": int}
    representing the other actors this actor needs to discover.
    """
    peer_services = peer_services or []
    resources = []

    discovery_svc = {
        "apiVersion": "v1",
        "kind": "Service",
        "metadata": {"name": discovery_service.lower()},
        "spec": {
            "clusterIP": "None",
            "publishNotReadyAddresses": True,
            "selector": {"app": label_name.lower()},
            "ports": [{"port": 80, "name": "http"}]
        }
    }
    resources.append(discovery_svc)

    # OCORAPI_PEERS: space-separated "service:count" pairs consumed by the
    # entrypoint script to wait for DNS and build CYCLONEDDS_URI.
    peers_value = " ".join(
        f"{p['service']}:{p['count']}" for p in peer_services
    )

    env = [
        {"name": "OCORAPI_ACTOR_IP",     "valueFrom": {"fieldRef": {"fieldPath": "status.podIP"}}},
        {"name": "OCORAPI_ACTOR_NAME",   "valueFrom": {"fieldRef": {"fieldPath": "metadata.name"}}},
        {"name": "OCORAPI_K8S_NAMESPACE","valueFrom": {"fieldRef": {"fieldPath": "metadata.namespace"}}},
        {"name": "OCORAPI_PEERS",        "value": peers_value.lower()},
    ]

    discovery_deployment = {
        "apiVersion": "apps/v1",
        "kind": "StatefulSet",
        "metadata": {"name": deployment_name.lower()},
        "spec": {
            "serviceName": discovery_service.lower(),
            "replicas": replica_count,
            "selector": {"matchLabels": {"app": label_name.lower()}},
            "template": {
                "metadata": {"labels": {"app": label_name.lower()}},
                "spec": {
                    "containers": [{
                        "name": "ocorapi-containers",
                        "image": image_tag.lower(),
                        "imagePullPolicy": "Always",
                        "env": env,
                    }]
                }
            }
        }
    }
    resources.append(discovery_deployment)

    yaml_content = yaml.dump_all(resources, sort_keys=False, default_flow_style=False)
    file_path = Path(out_dir) / f"{filename.lower()}.yaml"
    write_file(file_path, yaml_content)
    print(f"Generated {filename} (Replicas: {replica_count})")
