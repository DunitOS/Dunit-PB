#!/usr/bin/env python3
"""Verify an externally pinned offline staged-artifact manifest; never install."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import stat
import sys
from check_recipes import HEX64
from resolve_graph import load_catalog, verify_plan

# Host review limits, not a package-format or native ABI contract.
MAX_JSON = 16 * 1024 * 1024
MAX_FILES = 4096
MAX_BYTES = 2 * 1024 * 1024 * 1024
DIR_FLAGS = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW
FILE_FLAGS = os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(value):
    return isinstance(value, str) and HEX64.fullmatch(value) and value != "0"*64


def path_parts(value):
    require(isinstance(value, str) and 0 < len(value) <= 1024 and
            not value.startswith("/") and "\\" not in value and
            all(ord(c) >= 32 and ord(c) != 127 for c in value) and
            all(p not in ("", ".", "..") for p in value.split("/")) and
            len(value.split("/")) <= 32, "invalid staged path")
    value.encode("utf-8")
    return PurePosixPath(value).parts


def file_info(st):
    # Exclude access time: the verification read itself may change it.
    return (st.st_dev, st.st_ino, st.st_mode, st.st_size, st.st_nlink,
            st.st_mtime_ns, st.st_ctime_ns)


def pairs(items):
    result = {}
    for key, value in items:
        require(key not in result, "duplicate JSON key")
        result[key] = value
    return result


def read_json(path, expected=None):
    before = os.stat(path, follow_symlinks=False)
    require(stat.S_ISREG(before.st_mode) and before.st_size <= MAX_JSON,
            "invalid or oversized JSON input")
    fd = os.open(path, FILE_FLAGS)
    with os.fdopen(fd, "rb") as stream:
        require(file_info(before) == file_info(os.fstat(stream.fileno())),
                "JSON input changed")
        raw = stream.read(MAX_JSON + 1)
        require(len(raw) <= MAX_JSON and len(raw) == before.st_size and
                file_info(before) == file_info(os.fstat(stream.fileno())),
                "JSON input changed")
    if expected is not None:
        require(digest(expected) and hashlib.sha256(raw).hexdigest() == expected,
                "manifest pin mismatch")
    return json.loads(raw.decode("utf-8"), object_pairs_hook=pairs)


def manifest_trees(catalog, plan, manifest, sdk, abi):
    # Metadata plan remains format 2, single-source. Match the entire graph
    # rather than trusting its self-reported digest.
    verify_plan(catalog, plan)
    require(digest(sdk) and digest(abi), "invalid expected SDK/ABI identity")
    require(isinstance(manifest, dict) and set(manifest) ==
            {"format", "kind", "plan_sha256", "target", "sdk_sha256", "abi_sha256", "packages"} and
            type(manifest["format"]) is int and manifest["format"] == 1 and
            manifest["kind"] == "offline-stage-review" and
            manifest["plan_sha256"] == plan["plan_sha256"] and manifest["target"] == plan["target"] and
            manifest["sdk_sha256"] == sdk and manifest["abi_sha256"] == abi,
            "manifest context mismatch")
    names = {entry["name"] for entry in plan["build_order"]}
    packages = manifest["packages"]
    require(isinstance(packages, list) and len(packages) == len(names),
            "manifest does not cover the complete dependency graph")
    trees, owners = {}, {}
    total_files = total_bytes = 0
    for package in packages:
        require(isinstance(package, dict) and set(package) == {"name", "files"} and
                isinstance(package["name"], str), "invalid staged package")
        name, files = package["name"], package["files"]
        require(name in names and name not in trees, "unknown or duplicate staged package")
        declared = catalog[name]["recipe"].get("artifacts", [])
        require(declared, f"{name}: no declared artifact paths")
        for path in declared:
            path_parts(path)
        require(isinstance(files, list) and 0 < len(files) <= MAX_FILES, "invalid file list")
        matched, tree = set(), {}
        for file in files:
            require(isinstance(file, dict) and set(file) == {"path", "size", "sha256", "executable"}
                    and type(file["size"]) is int and 0 <= file["size"] <= MAX_BYTES
                    and digest(file["sha256"]) and type(file["executable"]) is bool,
                    "invalid staged file metadata")
            parts = path_parts(file["path"])
            path = file["path"]
            coverage = {item for item in declared if path == item or path.startswith(item + "/")}
            require(coverage, f"{name}: undeclared artifact {path}")
            matched.update(coverage)
            require(path not in owners, f"exact file ownership collision: {path}")
            owners[path] = name
            node = tree
            for part in parts[:-1]:
                node = node.setdefault(part, {})
                require(isinstance(node, dict), f"file/directory conflict: {path}")
            require(parts[-1] not in node, f"file/directory conflict: {path}")
            node[parts[-1]] = (file,)
            total_files += 1
            total_bytes += file["size"]
            require(total_files <= MAX_FILES and total_bytes <= MAX_BYTES, "stage size limit")
        require(matched == set(declared), f"{name}: missing declared artifacts")
        trees[name] = tree
    for path in owners:
        for parent in PurePosixPath(path).parents:
            require(parent.as_posix() not in owners, f"file/directory ownership collision: {path}")
    return trees


def verify_file(parent, name, expected):
    st = os.stat(name, dir_fd=parent, follow_symlinks=False)
    mode = stat.S_IMODE(st.st_mode)
    require(stat.S_ISREG(st.st_mode) and st.st_nlink == 1 and
            st.st_size == expected["size"] and mode == (0o755 if expected["executable"] else 0o644),
            f"unexpected file type, mode, size or link count: {expected['path']}")
    fd = os.open(name, FILE_FLAGS, dir_fd=parent)
    with os.fdopen(fd, "rb") as stream:
        require(file_info(st) == file_info(os.fstat(stream.fileno())), "stage entry changed")
        remaining = st.st_size
        sha = hashlib.sha256()
        while remaining:
            chunk = stream.read(min(remaining, 65536))
            require(chunk, "staged file truncated")
            sha.update(chunk)
            remaining -= len(chunk)
        require(not stream.read(1) and file_info(st) == file_info(os.fstat(stream.fileno()))
                and sha.hexdigest() == expected["sha256"], f"staged file mismatch: {expected['path']}")
    require(file_info(st) == file_info(os.stat(name, dir_fd=parent, follow_symlinks=False)),
            "staged file replaced during verification")


def verify_tree(fd, tree):
    before = os.fstat(fd)
    seen = set()
    with os.scandir(fd) as entries:
        for entry in entries:
            require(entry.name in tree and entry.name not in seen, f"extra stage entry: {entry.name}")
            seen.add(entry.name)
            expected = tree[entry.name]
            if isinstance(expected, tuple):
                verify_file(fd, entry.name, expected[0])
            else:
                child = os.open(entry.name, DIR_FLAGS, dir_fd=fd)
                try:
                    verify_tree(child, expected)
                finally:
                    os.close(child)
    require(seen == set(tree), "missing staged entries")
    require(file_info(before) == file_info(os.fstat(fd)), "stage directory changed")


def verify(catalog, plan, manifest, sdk, abi, stage):
    tree = manifest_trees(catalog, plan, manifest, sdk, abi)
    fd = os.open(stage, DIR_FLAGS)
    try:
        verify_tree(fd, tree)
    finally:
        os.close(fd)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--plan", type=Path, required=True)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--manifest-sha256", required=True)
    parser.add_argument("--sdk-sha256", required=True)
    parser.add_argument("--abi-sha256", required=True)
    parser.add_argument("--stage", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        verify(load_catalog(args.root), read_json(args.plan),
               read_json(args.manifest, args.manifest_sha256),
               args.sdk_sha256, args.abi_sha256, args.stage)
    except (ValueError, OSError, RecursionError) as exc:
        print(f"stage verification failed: {exc}", file=sys.stderr)
        return 1
    print("offline stage matches pinned manifest; no install, publisher trust or executable ABI qualification")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
