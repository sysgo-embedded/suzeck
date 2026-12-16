"""Pipeline step that emits manifest headers, template sources, and IDL artifacts."""

from __future__ import annotations
from pathlib import Path
from .artifacts import (
    generate_app_manifest,
    generate_app_source,
    generate_actor_source,
    generate_cmake,
    generate_idl,
    generate_idl_header,
    generate_dds_types,
    generate_dockerfile,
    generate_k8s_resources,
    generate_readme
)
from .parse_manifest import ManifestParseResult
import time


def generate_artifacts(
    manifest_result: ManifestParseResult,
    target_arch: str,
    src_dir: Path,
    idl_dir: Path,
    deploy_dir: Path,
    project_dir: Path,
) -> None:
    """Generate manifest headers, template source, and IDL artifacts for the application manifest."""

    metadata = manifest_result.metadata
    actors = manifest_result.actors
    flows = manifest_result.flows
    timestamp = time.time_ns()

    generate_app_manifest(metadata, actors, flows, src_dir)
    generate_app_source(metadata, actors, flows, src_dir, timestamp)
    generate_cmake(metadata, target_arch, actors, flows, src_dir)
    generate_readme(src_dir)
    generate_idl_header("FlowMessageHeader.idl", idl_dir)

    actors_by_name = {actor['name']: actor for actor in actors}

    # Build a peer map for CycloneDDS peer discovery: actor_name -> [{"service": str, "count": int}]
    # An actor's peers are all other actors it shares a flow with.
    peer_map: dict[str, list[dict]] = {actor['name']: [] for actor in actors}
    for flow in flows:
        participants = set(flow.get('publishers', [])) | set(flow.get('subscribers', []))
        for actor_name in participants:
            for other_name in participants:
                if other_name == actor_name:
                    continue
                other_actor = actors_by_name.get(other_name)
                if not other_actor:
                    continue
                svc = f"ocorapi-discovery-{other_name}".lower()
                if not any(p['service'] == svc for p in peer_map[actor_name]):
                    peer_map[actor_name].append({
                        "service": svc,
                        "count": other_actor['replicas'],
                    })

    for index, actor in enumerate(actors):
        actor_filename = f"{actor['name']}.c".lower()
        image_tag = f"{metadata['docker_account']}/{actor['name']}:v1.0".lower()
        discovery_service = f"ocorapi-discovery-{actor['name']}".lower()
        deployment_name = f"ocorapi-actor-{actor['name']}".lower()
        label_name = f"ocorapi-selector-{actor['name']}".lower()

        generate_actor_source(actor, flows, index, actor_filename, src_dir)
        generate_k8s_resources(
            actor['name'], deploy_dir,
            discovery_service, deployment_name, label_name,
            actor['replicas'], image_tag,
            peer_services=peer_map[actor['name']],
        )
        generate_dockerfile(actor['name'], deploy_dir)

    for flow in flows:
        idl_filename = f"{flow['identifier']}.idl"
        generate_idl(flow, idl_filename, idl_dir)
        generate_dds_types(target_arch, idl_filename, idl_dir, project_dir)
