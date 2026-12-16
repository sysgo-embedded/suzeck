"""Pipeline step for reading and validating an application manifest."""

from __future__ import annotations

import json
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Dict, List, Sequence, Tuple

from .common import DEFAULT_SCHEMA, sanitize_identifier

MANIFEST_TO_IDL_TYPE = {
    "string": "string",
    "integer": "long",
    "double": "double",
    "boolean": "boolean",
}


@dataclass(frozen=True)
class ManifestParseResult:
    """Structured result of the manifest parsing pipeline step."""

    manifest: Dict[str, Any]
    metadata: Dict[str, str]
    actors: List[Dict[str, Any]]
    flows: List[Dict[str, Any]]


def _read_manifest(path: Path) -> Dict[str, Any]:
    try:
        content = path.read_text(encoding="utf-8")
    except OSError as exc:
        raise SystemExit(f"Failed to read manifest '{path}': {exc}") from exc

    try:
        data = json.loads(content)
    except json.JSONDecodeError as exc:
        raise SystemExit(f"Manifest '{path}' is not valid JSON: {exc}") from exc
    return data


def _read_schema(path: Path) -> Dict[str, Any]:
    try:
        content = path.read_text(encoding="utf-8")
    except OSError as exc:
        raise SystemExit(f"Failed to read schema '{path}': {exc}") from exc

    try:
        schema = json.loads(content)
    except json.JSONDecodeError as exc:
        raise SystemExit(f"Schema '{path}' is not valid JSON: {exc}") from exc
    return schema


def _validate_manifest_schema(manifest: Dict[str, Any], schema: Dict[str, Any]) -> None:
    try:
        import jsonschema
    except ImportError as exc:
        raise SystemExit(
            "Manifest schema validation requires the 'jsonschema' package. "
            "Install it via 'pip install jsonschema'."
        ) from exc

    validator = jsonschema.Draft202012Validator(schema)
    errors = sorted(validator.iter_errors(manifest), key=lambda err: err.path)
    if not errors:
        return

    messages: List[str] = []
    for error in errors[:10]:
        location = ".".join(str(segment) for segment in error.path) or "<root>"
        messages.append(f"- {location}: {error.message}")
    remaining = len(errors) - len(messages)
    if remaining > 0:
        messages.append(f"... ({remaining} additional error(s))")

    summary = "\n".join(messages)
    raise SystemExit(f"Manifest does not conform to schema:\n{summary}")


def _ensure_str_list(value: Any, field_name: str, context: str) -> List[str]:
    if value is None:
        raise SystemExit(f"Flow '{context}' missing '{field_name}' entry")
    if isinstance(value, str):
        items = [value]
    elif isinstance(value, list):
        items = value
    else:
        raise SystemExit(f"Flow '{context}' field '{field_name}' must be a string or list of strings")
    if not items:
        raise SystemExit(f"Flow '{context}' field '{field_name}' must not be empty")
    for item in items:
        if not isinstance(item, str) or not item:
            raise SystemExit(f"Flow '{context}' field '{field_name}' contains invalid value: {item!r}")
    return items


def _ensure_single_str(value: Any, field_name: str, context: str) -> str:
    if value is None:
        raise SystemExit(f"Flow '{context}' missing '{field_name}' entry")
    if isinstance(value, str):
        item = value
    elif isinstance(value, list):
        if len(value) != 1:
            raise SystemExit(
                f"Flow '{context}' field '{field_name}' must contain exactly one entry for ReqRes flows"
            )
        item = value[0]
    else:
        raise SystemExit(f"Flow '{context}' field '{field_name}' must be a string (ReqRes flows)")

    if not isinstance(item, str) or not item:
        raise SystemExit(f"Flow '{context}' field '{field_name}' contains invalid value: {item!r}")
    return item


def _normalize_manifest_type(type_spec: Any,
                             owner_name: str,
                             field_name: str,
                             owner_kind: str) -> str:
    if isinstance(type_spec, str):
        type_candidates: Sequence[str] = [type_spec]
    elif isinstance(type_spec, list):
        type_candidates = type_spec
    else:
        raise SystemExit(
            f"{owner_kind} '{owner_name}' field '{field_name}' must declare a string or list of strings type"
        )

    if not type_candidates:
        raise SystemExit(
            f"{owner_kind} '{owner_name}' field '{field_name}' must declare at least one type"
        )
    if len(type_candidates) != 1:
        raise SystemExit(
            f"{owner_kind} '{owner_name}' field '{field_name}' declares multiple types {type_candidates}; "
            "code generation supports exactly one type"
        )

    manifest_type = str(type_candidates[0]).lower()
    if manifest_type not in MANIFEST_TO_IDL_TYPE:
        supported = ", ".join(sorted(MANIFEST_TO_IDL_TYPE))
        raise SystemExit(
            f"{owner_kind} '{owner_name}' field '{field_name}' has unsupported type '{type_candidates[0]}'. "
            f"Supported types: {supported}"
        )
    return manifest_type


def _normalize_message_type(type_spec: Any, flow_name: str, field_name: str) -> str:
    return _normalize_manifest_type(type_spec, flow_name, field_name, "Flow")


def _normalize_actor_variable_type(type_spec: Any, actor_name: str, field_name: str) -> str:
    return _normalize_manifest_type(type_spec, actor_name, field_name, "Actor")


def _extract_flow_message(entry: Dict[str, Any], flow_name: str) -> List[Dict[str, str]]:
    message_raw = entry.get("message")
    if message_raw is None:
        return []
    if not isinstance(message_raw, dict):
        raise SystemExit(f"Flow '{flow_name}' field 'message' must be an object mapping field names to types")

    fields: List[Dict[str, str]] = []
    seen_identifiers = set()
    for idx, (field_name, type_spec) in enumerate(message_raw.items()):
        if not isinstance(field_name, str) or not field_name:
            raise SystemExit(
                f"Flow '{flow_name}' message field at index {idx} must have a non-empty string name"
            )

        manifest_type = _normalize_message_type(type_spec, flow_name, field_name)
        idl_type = MANIFEST_TO_IDL_TYPE.get(manifest_type)
        identifier = sanitize_identifier(field_name).lower()
        if not identifier or identifier == "_":
            identifier = f"field_{idx}"
        if identifier in seen_identifiers:
            raise SystemExit(
                f"Flow '{flow_name}' message field '{field_name}' resolves to duplicate identifier '{identifier}'"
            )
        seen_identifiers.add(identifier)

        fields.append({
            "name": identifier,
            "original_name": field_name,
            "idl_type": idl_type,
            "manifest_type": manifest_type,
        })
    return fields


def _extract_actor_variables(entry: Dict[str, Any], actor_name: str) -> List[Dict[str, str]]:
    variables_raw = entry.get("variables")
    if variables_raw is None:
        raise SystemExit(f"Actor '{actor_name}' must provide a 'variables' object")
    if not isinstance(variables_raw, dict):
        raise SystemExit(f"Actor '{actor_name}' field 'variables' must be an object")

    variables: List[Dict[str, str]] = []
    seen_identifiers = set()
    for idx, (var_name, type_spec) in enumerate(variables_raw.items()):
        if not isinstance(var_name, str) or not var_name:
            raise SystemExit(
                f"Actor '{actor_name}' variable at index {idx} must have a non-empty string name"
            )

        manifest_type = _normalize_actor_variable_type(type_spec, actor_name, var_name)
        identifier = sanitize_identifier(var_name).lower()
        if not identifier or identifier == "_":
            identifier = f"var_{idx}"
        if identifier in seen_identifiers:
            raise SystemExit(
                f"Actor '{actor_name}' variable '{var_name}' resolves to duplicate identifier '{identifier}'"
            )
        seen_identifiers.add(identifier)

        variables.append({
            "name": identifier,
            "original_name": var_name,
            "manifest_type": manifest_type,
        })
    return variables


def _extract_actors(manifest: Dict[str, Any]) -> List[Dict[str, Any]]:
    actors_raw = manifest.get("actors")
    if actors_raw is None:
        raise SystemExit("Manifest must define an 'actors' section")
    if isinstance(actors_raw, dict):
        actors_iter = [actors_raw]
    elif isinstance(actors_raw, list):
        actors_iter = actors_raw
    else:
        raise SystemExit("Manifest 'actors' must be an object or an array of objects")

    actors: List[Dict[str, Any]] = []
    for idx, entry in enumerate(actors_iter):
        if not isinstance(entry, dict):
            raise SystemExit(f"Actor entry at index {idx} must be an object")
        name = entry.get("name")
        if not isinstance(name, str) or not name:
            raise SystemExit(f"Actor entry at index {idx} has invalid or missing 'name'")
        safety_level = entry.get("safety_level", "Unknown")
        replicas_val = entry.get("replicas", 1)
        try:
            replicas = int(replicas_val)
        except (TypeError, ValueError) as exc:
            raise SystemExit(f"Actor '{name}' has invalid 'replicas' value: {replicas_val!r}") from exc
        if replicas < 1:
            raise SystemExit(f"Actor '{name}' must have replicas >= 1")
        heartbeat_val = entry.get("hearbeat_periodicity", 1)
        try:
            heartbeat = int(heartbeat_val)
        except (TypeError, ValueError) as exc:
            raise SystemExit(
                f"Actor '{name}' has invalid 'hearbeat_periodicity' value: {heartbeat_val!r}"
            ) from exc
        if heartbeat < 1:
            raise SystemExit(f"Actor '{name}' must have hearbeat_periodicity >= 1")

        variables = _extract_actor_variables(entry, name)
        identifier = sanitize_identifier(name)
        if not identifier or identifier == "_":
            identifier = f"actor_{idx}"

        actors.append({
            "name": name,
            "identifier": identifier,
            "integrity": str(safety_level),
            "replicas": replicas,
            "heartbeat": heartbeat,
            "variables": variables,
        })

    if not actors:
        raise SystemExit("Manifest must contain at least one actor")
    return actors


def _extract_flows(manifest: Dict[str, Any]) -> List[Dict[str, Any]]:
    flows_raw = manifest.get("flows")
    if flows_raw is None:
        raise SystemExit("Manifest must define a 'flows' section")
    if isinstance(flows_raw, dict):
        flows_iter = [flows_raw]
    elif isinstance(flows_raw, list):
        flows_iter = flows_raw
    else:
        raise SystemExit("Manifest 'flows' must be an object or an array of objects")

    flows: List[Dict[str, Any]] = []
    for idx, entry in enumerate(flows_iter):
        if not isinstance(entry, dict):
            raise SystemExit(f"Flow entry at index {idx} must be an object")

        name = entry.get("name")
        if not isinstance(name, str) or not name:
            raise SystemExit(f"Flow entry at index {idx} has invalid or missing 'name'")

        flow_type = entry.get("type", "PubSub")
        if not isinstance(flow_type, str) or flow_type not in {"PubSub", "ReqRes"}:
            raise SystemExit(f"Flow '{name}' has unsupported type '{flow_type}'")

        message_delivery = entry.get("message_delivery", "AtMostOnce")
        if not isinstance(message_delivery, str):
            raise SystemExit(f"Flow '{name}' field 'message_delivery' must be a string")

        voting = bool(entry.get("voting", False))

        max_delivery_val = entry.get("maximum_message_delivery_time_ms", 0)
        try:
            maximum_delivery_ms = int(max_delivery_val)
        except (TypeError, ValueError) as exc:
            raise SystemExit(
                f"Flow '{name}' has invalid 'maximum_message_delivery_time_ms' value: {max_delivery_val!r}"
            ) from exc
        if maximum_delivery_ms < 0:
            raise SystemExit(
                f"Flow '{name}' field 'maximum_message_delivery_time_ms' must be >= 0"
            )

        inform_requester = bool(entry.get("inform_requestor_about_exceeded_delivery_time", False))

        moon_obj = entry.get("moon", {"m": 1, "n": 1})
        if not isinstance(moon_obj, dict):
            raise SystemExit(f"Flow '{name}' field 'moon' must be an object")
        try:
            m_val = int(moon_obj.get("m", 1))
            n_val = int(moon_obj.get("n", 1))
        except (TypeError, ValueError) as exc:
            raise SystemExit(f"Flow '{name}' has invalid MOON parameters {moon_obj!r}") from exc
        if (m_val < 1 or n_val < 1) and voting == True:
            raise SystemExit(f"Flow '{name}' MOON values must be >= 1")

        if flow_type == "PubSub":
            publishers = _ensure_str_list(entry.get("publishers"), "publishers", name)
            subscribers = _ensure_str_list(entry.get("subscribers"), "subscribers", name)
            requester = None
            responder = None
        else:  # ReqRes
            requester = _ensure_single_str(entry.get("requester"), "requester", name)
            responder = _ensure_single_str(entry.get("responder"), "responder", name)
            publishers = []
            subscribers = []

        safe_name = sanitize_identifier(name)
        identifier = safe_name.lower()
        if not identifier or identifier == "_":
            identifier = f"flow_{idx}"

        message_fields = _extract_flow_message(entry, name)

        flows.append({
            "name": name,
            "identifier": identifier,
            "safe_name": safe_name,
            "publishers": publishers,
            "subscribers": subscribers,
            "requester": requester,
            "responder": responder,
            "message_delivery": message_delivery,
            "voting": voting,
            "moon": {"m": m_val, "n": n_val},
            "type": flow_type,
            "message_fields": message_fields,
            "maximum_delivery_ms": maximum_delivery_ms,
            "inform_requester": inform_requester,
        })

    if not flows:
        raise SystemExit("Manifest must contain at least one flow")

    return flows


def _collect_manifest(manifest: Dict[str, Any]) -> Tuple[Dict[str, str], List[Dict[str, Any]], List[Dict[str, Any]]]:
    application = manifest.get("application")
    if not isinstance(application, str) or not application:
        raise SystemExit("Manifest must provide a non-empty 'application' name")

    version = manifest.get("version", "0.0")
    if not isinstance(version, str):
        version = str(version)

    docker_account = manifest.get("docker_account")
    if not isinstance(docker_account, str) or not docker_account:
        raise SystemExit("Manifest must provide a non-empty 'docker_account' name")

    actors = _extract_actors(manifest)
    flows = _extract_flows(manifest)

    metadata = {
        "application": application,
        "version": version,
        "docker_account": docker_account,
    }
    return metadata, actors, flows


def parse_manifest(manifest_path: Path, schema_path: Path | None = None) -> ManifestParseResult:
    """Read, validate, and normalize manifest content."""
    manifest_path = manifest_path.resolve()
    if schema_path is None:
        schema_path = DEFAULT_SCHEMA
    schema_path = schema_path.resolve()

    manifest_data = _read_manifest(manifest_path)
    schema = _read_schema(schema_path)
    _validate_manifest_schema(manifest_data, schema)

    metadata, actors, flows = _collect_manifest(manifest_data)
    return ManifestParseResult(
        manifest=manifest_data,
        metadata=metadata,
        actors=actors,
        flows=flows,
    )


def list_flow_identifiers(result: ManifestParseResult) -> List[str]:
    """Return sanitized identifiers for the flows defined in the manifest."""
    return [flow["identifier"] for flow in result.flows]
