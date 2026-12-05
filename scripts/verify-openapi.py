#!/usr/bin/env python3
"""Validate the NEXUS OpenAPI 3.1 document without external dependencies.

Checks version, info, paths/operations, local $ref resolution, response
definitions, security schemes, and the required admission responses.
"""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path


def resolve(document: dict, reference: str) -> object:
    if not reference.startswith("#/"):
        raise ValueError(f"external $ref is not allowed: {reference}")
    current: object = document
    for part in reference[2:].split("/"):
        part = part.replace("~1", "/").replace("~0", "~")
        if not isinstance(current, dict) or part not in current:
            raise ValueError(f"unresolved $ref: {reference}")
        current = current[part]
    return current


def walk_refs(value: object, document: dict, errors: list[str]) -> None:
    if isinstance(value, dict):
        for key, entry in value.items():
            if key == "$ref" and isinstance(entry, str):
                try:
                    resolve(document, entry)
                except ValueError as error:
                    errors.append(str(error))
            else:
                walk_refs(entry, document, errors)
    elif isinstance(value, list):
        for entry in value:
            walk_refs(entry, document, errors)


def main() -> int:
    path = Path(sys.argv[1]) if len(sys.argv) > 1 else \
        Path(__file__).resolve().parents[1] / "website" / "openapi.json"
    errors: list[str] = []
    try:
        document = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        print(f"FAIL: cannot load {path}: {error}", file=sys.stderr)
        return 1

    if document.get("openapi") != "3.1.0":
        errors.append("openapi must be 3.1.0")
    info = document.get("info", {})
    for field in ("title", "version"):
        if not isinstance(info.get(field), str) or not info[field]:
            errors.append(f"info.{field} is missing")
    if not isinstance(document.get("servers"), list) or not document["servers"]:
        errors.append("servers is missing")

    paths = document.get("paths")
    if not isinstance(paths, dict) or len(paths) < 10:
        errors.append("at least 10 paths are required")
        paths = {}
    operations = 0
    for route, methods in paths.items():
        if not route.startswith("/"):
            errors.append(f"path must start with /: {route}")
        if not isinstance(methods, dict):
            errors.append(f"path item is not an object: {route}")
            continue
        for method, operation in methods.items():
            if method.startswith("x-") or method == "parameters":
                continue
            if method not in ("get", "post", "put", "patch", "delete",
                              "options", "head", "trace"):
                errors.append(f"invalid method {method} on {route}")
                continue
            operations += 1
            if not isinstance(operation, dict):
                errors.append(f"operation is not an object: {method} {route}")
                continue
            responses = operation.get("responses")
            if not isinstance(responses, dict) or not responses:
                errors.append(f"missing responses: {method} {route}")
            elif not any(re.fullmatch(r"[1-5]\d\d", code)
                         for code in responses):
                errors.append(f"no status-code response: {method} {route}")

    if operations < 15:
        errors.append(f"only {operations} operations found")

    security_schemes = document.get("components", {}).get(
        "securitySchemes", {})
    if "BearerAuth" not in security_schemes:
        errors.append("BearerAuth security scheme is missing")
    elif security_schemes["BearerAuth"].get("scheme") != "bearer":
        errors.append("BearerAuth scheme is not bearer")

    schemas = document.get("components", {}).get("schemas", {})
    if "Error" not in schemas or "ChatRequest" not in schemas:
        errors.append("Error/ChatRequest schemas are missing")
    chat = paths.get("/v1/chat/completions", {}).get("post", {})
    response_codes = chat.get("responses", {})
    for code in ("200", "422", "503"):
        if code not in response_codes:
            errors.append(f"chat completions must document {code}")

    walk_refs(document, document, errors)

    if errors:
        for error in errors:
            print(f"FAIL: {error}", file=sys.stderr)
        return 1
    print(f"OpenAPI 3.1 validation PASSED ({len(paths)} paths, "
          f"{operations} operations, {len(schemas)} schemas)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
