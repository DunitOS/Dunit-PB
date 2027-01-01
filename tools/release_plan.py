#!/usr/bin/env python3
"""Compare explicitly pinned local Dunit release manifests; never activate."""
from check_recipes import ARCHES, HEX40, NAME
from verify_stage import digest, read_json, require

SYSTEM = "dunit-os"
MAX_SEQUENCE = (1 << 63) - 1
MAX_PACKAGES = 4096
FIELDS = {
    "format", "kind", "system", "target", "abi_sha256", "sdk_sha256",
    "sequence", "source_commit", "kernel_sha256", "system_sha256", "packages",
}
PACKAGE_FIELDS = {"id", "version", "revision", "artifact_sha256"}


def sequence(value):
    return type(value) is int and 0 < value <= MAX_SEQUENCE


def manifest_packages(manifest, system, target, abi):
    require(isinstance(manifest, dict) and set(manifest) == FIELDS and
            type(manifest["format"]) is int and manifest["format"] == 1 and
            manifest["kind"] == "offline-system-release" and
            manifest["system"] == system and manifest["target"] == target and
            manifest["abi_sha256"] == abi, "release manifest context mismatch")
    commit = manifest["source_commit"]
    require(isinstance(commit, str) and HEX40.fullmatch(commit) and
            commit != "0" * 40 and sequence(manifest["sequence"]),
            "invalid release identity")
    require(all(digest(manifest[key]) for key in
                ("sdk_sha256", "kernel_sha256", "system_sha256")),
            "invalid release component digest")
    rows = manifest["packages"]
    require(isinstance(rows, list) and len(rows) <= MAX_PACKAGES,
            "invalid or oversized package set")
    packages, names = {}, set()
    for row in rows:
        require(isinstance(row, dict) and set(row) == PACKAGE_FIELDS,
                "invalid release package row")
        package_id = row["id"]
        require(isinstance(package_id, str) and package_id.count("/") == 1,
                "package must have a qualified source/name identity")
        origin, name = package_id.split("/")
        require(NAME.fullmatch(origin) and NAME.fullmatch(name),
                "invalid package identity")
        require(package_id not in packages and name not in names,
                "duplicate package identity or ambiguous origin")
        version = row["version"]
        require(isinstance(version, str) and 0 < len(version) <= 128 and
                version == version.strip() and
                all(32 <= ord(ch) <= 126 for ch in version) and
                sequence(row["revision"]) and digest(row["artifact_sha256"]),
                "invalid package version, revision or artifact digest")
        packages[package_id] = row
        names.add(name)
    return packages


def reference(manifest, pin):
    return {"sequence": manifest["sequence"], "manifest_sha256": pin,
            "source_commit": manifest["source_commit"],
            "kernel_sha256": manifest["kernel_sha256"],
            "system_sha256": manifest["system_sha256"],
            "sdk_sha256": manifest["sdk_sha256"]}


def plan_update(installed_path, installed_pin, available_path, available_pin,
                system, target, abi, highest_sequence):
    require(system == SYSTEM and target in ARCHES and digest(abi) and
            sequence(highest_sequence) and digest(installed_pin) and digest(available_pin),
            "invalid expected system/target/ABI/high-water or manifest pin")
    # Both files are explicitly chosen and pinned by the caller. No implicit
    # discovery, network, key creation, build, writes or activation.
    installed = read_json(installed_path, installed_pin)
    available = read_json(available_path, available_pin)
    old = manifest_packages(installed, system, target, abi)
    new = manifest_packages(available, system, target, abi)
    require(installed["sequence"] <= highest_sequence,
            "installed release exceeds trusted high-water")
    identical = (installed_pin == available_pin and
                 installed["sequence"] == highest_sequence)
    if not identical:
        require(available["sequence"] > highest_sequence,
                "release downgrade, replay or reused sequence")
    changes = []
    for package_id in sorted(old):
        require(package_id in new, "update would remove or switch origin: " + package_id)
        before, after = old[package_id], new[package_id]
        require(after["revision"] >= before["revision"],
                "package revision downgrade: " + package_id)
        if after["revision"] == before["revision"]:
            require(after == before, "package revision reused: " + package_id)
        else:
            changes.append({"id": package_id, "action": "upgrade",
                            "from": before, "to": after})
    for package_id in sorted(set(new) - set(old)):
        changes.append({"id": package_id, "action": "add",
                        "from": None, "to": new[package_id]})
    current = reference(installed, installed_pin)
    candidate = reference(available, available_pin)
    components = [
        {"component": key.removesuffix("_sha256"),
         "from_sha256": installed[key], "to_sha256": available[key]}
        for key in ("kernel_sha256", "system_sha256", "sdk_sha256")
        if installed[key] != available[key]
    ]
    return {
        "format": 1, "kind": "offline-system-update-plan",
        "system": system, "target": target, "abi_sha256": abi,
        "highest_sequence": highest_sequence,
        "status": "up-to-date" if identical else "update-planned",
        "mode": "plan-only", "activation": "not-performed",
        "from": current, "to": candidate,
        "rollback_target": None if identical else current,
        "components": components,
        "package_changes": sorted(changes, key=lambda row: row["id"]),
        "reboot_required": installed["kernel_sha256"] != available["kernel_sha256"],
        "requires_inactive_generation": not identical,
    }
