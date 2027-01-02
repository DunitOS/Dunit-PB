#!/usr/bin/env python3
"""Check recipe and planned-discovery metadata; never run scripts or fetch sources."""
import argparse
import re
import sys
import tomllib
from pathlib import Path, PurePosixPath
from urllib.parse import urlparse

NAME = re.compile(r"[a-z0-9][a-z0-9+._-]{0,63}\Z")
HEX40 = re.compile(r"[0-9a-f]{40}\Z")
HEX64 = re.compile(r"[0-9a-f]{64}\Z")
ARCHES = {"x86_64", "aarch64"}
MODES = {"sdk-static", "musl-static", "musl-dynamic", "sdk-gui"}

def valid_keywords(keywords):
    return (isinstance(keywords, list) and len(keywords) <= 32
            and all(isinstance(word, str) and len(word) <= 64
                    and re.fullmatch(r"[a-z]+(?:-[a-z]+)*", word) for word in keywords)
            and len(keywords) == len(set(keywords)))


def manifest_present(file: Path) -> bool:
    return file.exists() or file.is_symlink()


def verify_planned(folder: Path) -> dict:
    """Strict discovery schema, deliberately ineligible for dependency plans."""
    file = folder / "planned.toml"
    if manifest_present(folder / "package.toml"):
        raise ValueError("planned.toml and package.toml must not coexist")
    if file.is_symlink() or not file.is_file():
        raise ValueError("planned.toml must be a regular discovery file")
    data = tomllib.loads(file.read_text(encoding="utf-8"))
    def require(ok, msg):
        if not ok:
            raise ValueError(msg)
    def text(value, limit):
        return isinstance(value, str) and bool(value.strip()) and len(value) <= limit
    require(set(data) == {"format", "kind", "name", "version", "description", "keywords",
                          "targets", "reason", "license_status", "source"},
            "unknown or missing planned metadata field")
    require(type(data["format"]) is int and data["format"] == 1 and data["kind"] == "planned",
            "unknown planned metadata format")
    require(data["name"] == folder.name and NAME.fullmatch(folder.name), "planned name must match directory")
    for key, limit in (("version", 64), ("description", 512), ("reason", 1024)):
        require(text(data[key], limit), f"invalid planned {key}")
    require(valid_keywords(data["keywords"]), "invalid search keywords")
    targets = data["targets"]
    require(isinstance(targets, list) and bool(targets)
            and all(isinstance(target, str) and target in ARCHES for target in targets)
            and len(targets) == len(set(targets)), "invalid target architectures")
    require(data["license_status"] == "unconfirmed", "unknown planned license status")
    src = data["source"]
    require(isinstance(src, dict) and set(src) == {"kind", "url", "commit"}
            and src["kind"] == "git", "planned source needs an exact Git pin")
    require(text(src["url"], 1024), "invalid planned source URL")
    url = urlparse(src["url"])
    require(url.scheme == "https" and bool(url.hostname) and bool(url.path)
            and url.username is None and url.password is None and not url.query and not url.fragment,
            "planned source URL must be HTTPS without credentials/query/fragment")
    commit = src["commit"]
    require(isinstance(commit, str) and HEX40.fullmatch(commit) and int(commit, 16) != 0,
            "planned source needs an exact nonzero commit")
    return data


def verify(folder: Path) -> dict:
    file = folder / "package.toml"
    if file.is_symlink() or not file.is_file():
        raise ValueError("package.toml must be a regular recipe file")
    if manifest_present(folder / "planned.toml"):
        raise ValueError("planned.toml and package.toml must not coexist")
    data = tomllib.loads(file.read_text(encoding="utf-8"))
    def require(ok, msg):
        if not ok:
            raise ValueError(msg)
    def string(value):
        return isinstance(value, str) and bool(value.strip())
    def names(value, allow_empty):
        return (isinstance(value, list) and (allow_empty or bool(value))
                and all(isinstance(s, str) and NAME.fullmatch(s) for s in value)
                and len(value) == len(set(value)))
    require(type(data.get("format")) is int and data["format"] == 1, "unknown recipe format")
    require(data.get("name") == folder.name and NAME.fullmatch(folder.name), "recipe name must match directory")
    for field in ("version", "description", "license"):
        require(string(data.get(field)), f"missing {field}")
    package_type = data.get("package_type", "application")
    require(package_type in ("application", "library"), "unknown package type")
    require(names(data.get("commands"), package_type == "library"), "invalid command list")
    keywords = data.get("keywords", [])
    require(valid_keywords(keywords), "invalid search keywords")
    artifacts = data.get("artifacts", [])
    def relative_artifact(value):
        if not isinstance(value, str) or not value or "\\" in value or "\0" in value:
            return False
        path = PurePosixPath(value)
        return not path.is_absolute() and str(path)==value and not any(part in (".","..") for part in path.parts)
    require(isinstance(artifacts, list) and (package_type != "library" or bool(artifacts))
            and all(relative_artifact(a) for a in artifacts)
            and len(artifacts)==len(set(artifacts)), "invalid declared artifacts")
    src = data.get("source")
    require(isinstance(src, dict), "missing source")
    url = src.get("url")
    require(string(url) and urlparse(url).scheme == "https" and bool(urlparse(url).hostname),
            "source URL must be HTTPS")
    kind = src.get("kind")
    if kind == "git":
        commit = src.get("commit")
        require(isinstance(commit, str) and HEX40.fullmatch(commit) and int(commit, 16) != 0,
                "git source needs an exact nonzero commit")
    elif kind == "archive":
        sha = src.get("sha256")
        require(isinstance(sha, str) and HEX64.fullmatch(sha) and int(sha, 16) != 0,
                "archive source needs an exact nonzero SHA-256")
    else:
        raise ValueError("unknown source kind")
    build = data.get("build")
    require(isinstance(build, dict), "missing build")
    require(build.get("mode") in MODES, "unknown build mode")
    require(build.get("script") == "build.sh", "build.script must name build.sh")
    script = folder / "build.sh"
    require(script.is_file() and not script.is_symlink(), "build.sh must be a regular recipe file")
    for field in ("host_dependencies", "target_dependencies"):
        require(names(build.get(field), True), f"invalid {field}")
    targets = build.get("targets")
    require(isinstance(targets, list) and bool(targets)
            and all(isinstance(s, str) and s in ARCHES for s in targets)
            and len(targets) == len(set(targets)), "invalid target architectures")
    return data

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", nargs="?", type=Path, default=Path(__file__).resolve().parents[1])
    root = parser.parse_args().root
    recipes, planned, errors = [], [], []
    for path in sorted(root.iterdir()):
        if not path.is_dir() or path.is_symlink():
            continue
        try:
            if manifest_present(path / "package.toml"):
                recipes.append(verify(path))
            elif manifest_present(path / "planned.toml"):
                planned.append(verify_planned(path))
        except (ValueError, tomllib.TOMLDecodeError, OSError) as exc:
            errors.append(f"{path.name}: {exc}")
    for error in errors:
        print(error, file=sys.stderr)
    print(f"Dunit-PB: {len(recipes)} recipe(s), {len(planned)} planned-only entry(s), "
          f"{len(errors)} error(s); native qualification not implied")
    return int(bool(errors))

if __name__ == "__main__":
    raise SystemExit(main())
