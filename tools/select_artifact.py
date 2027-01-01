#!/usr/bin/env python3
"""Choose an explicitly pinned local binary stage or plan an isolated source build."""
import argparse
from dataclasses import dataclass
import json
from pathlib import Path
import sys

from check_recipes import NAME
from resolve_graph import load_catalog, verify_plan
from verify_stage import digest, read_json, require, verify


@dataclass(frozen=True)
class Prebuilt:
    origin: str
    manifest: Path
    manifest_sha256: str
    stage: Path


def choose(catalog, plan, *, origin, expected_plan_sha256, sdk_sha256, abi_sha256,
           prebuilt=None):
    """None means no candidate in the caller's trusted selection, not a bad cache."""
    require(isinstance(origin, str) and NAME.fullmatch(origin), "invalid expected recipe origin")
    require(all(digest(v) for v in (expected_plan_sha256, sdk_sha256, abi_sha256)),
            "invalid trusted plan/SDK/ABI pin")
    verify_plan(catalog, plan)
    require(plan["plan_sha256"] == expected_plan_sha256, "trusted metadata plan pin mismatch")
    result = {
        "format": 1, "kind": "offline-artifact-selection", "origin": origin,
        "target": plan["target"], "sdk_sha256": sdk_sha256, "abi_sha256": abi_sha256,
        "plan": plan, "packages": [origin + "/" + row["name"] for row in plan["build_order"]],
        "activation": "not-performed", "build": "not-executed",
        "publisher_authenticated": False, "native_abi_qualified": False,
    }
    if prebuilt is None:
        return dict(result, selection="source-build-required", manifest_sha256=None,
                    source_build_requires_isolation=True)
    require(isinstance(prebuilt, Prebuilt) and prebuilt.origin == origin,
            "prebuilt candidate origin mismatch")
    require(digest(prebuilt.manifest_sha256), "invalid trusted prebuilt manifest pin")
    manifest = read_json(prebuilt.manifest, prebuilt.manifest_sha256)
    verify(catalog, plan, manifest, sdk_sha256, abi_sha256, prebuilt.stage)
    return dict(result, selection="verified-prebuilt-stage", manifest_sha256=prebuilt.manifest_sha256,
                source_build_requires_isolation=False)


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    cli.add_argument("--origin", required=True, help="trusted single-source recipe ID")
    cli.add_argument("--plan", type=Path, required=True)
    cli.add_argument("--plan-sha256", required=True, help="trusted canonical metadata plan digest")
    cli.add_argument("--sdk-sha256", required=True)
    cli.add_argument("--abi-sha256", required=True)
    cli.add_argument("--binary-origin")
    cli.add_argument("--binary-manifest", type=Path)
    cli.add_argument("--binary-manifest-sha256")
    cli.add_argument("--binary-stage", type=Path)
    args = cli.parse_args(argv)
    candidate = (args.binary_origin, args.binary_manifest,
                 args.binary_manifest_sha256, args.binary_stage)
    if all(value is None for value in candidate):
        prebuilt = None
    elif any(value is None for value in candidate):
        cli.error("advertised binary requires origin, manifest, trusted manifest pin and local stage")
    else:
        prebuilt = Prebuilt(*candidate)
    try:
        selected = choose(load_catalog(args.root), read_json(args.plan), origin=args.origin,
                          expected_plan_sha256=args.plan_sha256, sdk_sha256=args.sdk_sha256,
                          abi_sha256=args.abi_sha256, prebuilt=prebuilt)
    except (ValueError, OSError, RecursionError) as exc:
        print(f"artifact selection failed: {exc}", file=sys.stderr)
        return 1
    print(json.dumps(selected, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
