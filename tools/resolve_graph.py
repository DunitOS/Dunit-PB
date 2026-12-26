#!/usr/bin/env python3
"""Resolve a deterministic, target-specific recipe plan without building or installing."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import sys

from check_recipes import ARCHES, NAME, verify


def load_catalog(root: Path) -> dict:
    catalog = {}
    for folder in sorted(root.iterdir()):
        if folder.is_symlink() or not folder.is_dir() or not (folder / "package.toml").exists():
            continue
        recipe = verify(folder)
        catalog[folder.name] = {
            "recipe": recipe,
            "manifest_sha256": hashlib.sha256((folder / "package.toml").read_bytes()).hexdigest(),
            "script_sha256": hashlib.sha256((folder / "build.sh").read_bytes()).hexdigest(),
        }
    return catalog


def resolve(catalog: dict, requested: list[str], arch: str) -> dict:
    if arch not in ARCHES:
        raise ValueError(f"unsupported target: {arch}")
    if not requested or any(not NAME.fullmatch(name) for name in requested):
        raise ValueError("request needs valid package names")
    roots = sorted(set(requested))
    visiting, done, order = [], set(), []
    commands = {}

    def visit(name: str) -> None:
        if name in done:
            return
        if name in visiting:
            raise ValueError("dependency cycle: " + " -> ".join(visiting[visiting.index(name):] + [name]))
        if name not in catalog:
            raise ValueError(f"missing recipe: {name}")
        entry = catalog[name]
        recipe, build = entry["recipe"], entry["recipe"]["build"]
        if arch not in build["targets"]:
            raise ValueError(f"{name} does not declare {arch}")
        visiting.append(name)
        for dep in sorted(build["target_dependencies"]):
            visit(dep)
        visiting.pop()
        for command in recipe["commands"]:
            old = commands.setdefault(command, name)
            if old != name:
                raise ValueError(f"declared command collision: {command}: {old}, {name}")
        order.append({"name": name, "version": recipe["version"], "source": recipe["source"],
                      "mode": build["mode"], "target_dependencies": sorted(build["target_dependencies"]),
                      "host_dependencies": sorted(build["host_dependencies"]),
                      "manifest_sha256": entry["manifest_sha256"], "script_sha256": entry["script_sha256"]})
        done.add(name)

    for root in roots:
        visit(root)
    plan = {"format": 1, "kind": "metadata-plan-only", "target": arch, "requested": roots, "build_order": order}
    # This digest identifies the plan, NOT a build key, artifact manifest,
    # publisher signature, dependency ABI proof or native qualification receipt.
    raw = json.dumps(plan, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode()
    plan["plan_sha256"] = hashlib.sha256(raw).hexdigest()
    return plan


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--target", required=True, choices=sorted(ARCHES))
    parser.add_argument("packages", nargs="+")
    args = parser.parse_args()
    try:
        print(json.dumps(resolve(load_catalog(args.root), args.packages, args.target), indent=2, sort_keys=True))
    except (ValueError, OSError) as exc:
        print(f"resolution failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
