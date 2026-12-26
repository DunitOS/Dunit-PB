#!/usr/bin/env python3
"""Resolve a deterministic, target-specific recipe plan without building or installing."""
from __future__ import annotations

import argparse
import hashlib
import json
import stat
from pathlib import Path
import sys

from check_recipes import ARCHES, NAME, verify


def recipe_tree(folder: Path) -> list[dict]:
    """Record all ordinary recipe files, including patches and test inputs."""
    entries = []
    for path in sorted(folder.rglob("*")):
        mode = path.lstat().st_mode
        rel = path.relative_to(folder).as_posix()
        if stat.S_ISDIR(mode):
            continue
        if not stat.S_ISREG(mode):
            raise ValueError(f"{folder.name}: non-regular recipe input {rel}")
        with path.open("rb") as stream:
            digest = hashlib.file_digest(stream, "sha256").hexdigest()
        entries.append({"path": rel, "sha256": digest,
                        "executable": bool(mode & 0o111)})
    return entries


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
            "recipe_files": recipe_tree(folder),
        }
    return catalog


def resolve(catalog: dict, requested: list[str], arch: str) -> dict:
    if arch not in ARCHES:
        raise ValueError(f"unsupported target: {arch}")
    if not isinstance(requested, list) or not requested or any(not isinstance(name, str) or not NAME.fullmatch(name) for name in requested):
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
                      "manifest_sha256": entry["manifest_sha256"], "script_sha256": entry["script_sha256"], "recipe_files": entry["recipe_files"]})
        done.add(name)

    for root in roots:
        visit(root)
    plan = {"format": 2, "kind": "metadata-plan-only", "target": arch, "requested": roots, "build_order": order}
    # This digest identifies the plan, NOT a build key, artifact manifest,
    # publisher signature, dependency ABI proof or native qualification receipt.
    raw = json.dumps(plan, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode()
    plan["plan_sha256"] = hashlib.sha256(raw).hexdigest()
    return plan


def verify_plan(catalog: dict, plan: dict) -> None:
    if not isinstance(plan, dict) or plan.get("format") != 2 or plan.get("kind") != "metadata-plan-only":
        raise ValueError("unsupported metadata plan")
    target = plan.get("target")
    if not isinstance(target, str):
        raise ValueError("invalid plan target")
    expected = resolve(catalog, plan.get("requested"), target)
    if plan != expected:
        raise ValueError("metadata plan differs from current recipe graph or file digests")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--target", choices=sorted(ARCHES))
    parser.add_argument("--verify-plan", type=Path, help="check an existing metadata plan against current recipe files")
    parser.add_argument("packages", nargs="*")
    args = parser.parse_args()
    try:
        catalog = load_catalog(args.root)
        if args.verify_plan:
            if args.target or args.packages:
                parser.error("--verify-plan takes target and package names from the plan")
            verify_plan(catalog, json.loads(args.verify_plan.read_text(encoding="utf-8")))
            print("metadata plan matches current recipes; no artifact or signature verification implied")
        else:
            if args.target is None or not args.packages:
                parser.error("--target and at least one package are required")
            print(json.dumps(resolve(catalog, args.packages, args.target), indent=2, sort_keys=True))
    except (ValueError, OSError) as exc:
        print(f"resolution failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
