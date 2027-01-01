#!/usr/bin/env python3
"""Check recipe metadata only; never execute build scripts or fetch sources."""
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

def verify(folder: Path) -> dict:
    file = folder / "package.toml"
    if file.is_symlink() or not file.is_file():
        raise ValueError("package.toml must be a regular recipe file")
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
    require(isinstance(keywords, list) and len(keywords) <= 32
            and all(isinstance(word, str) and len(word) <= 64
                    and re.fullmatch(r"[a-z]+(?:-[a-z]+)*", word) for word in keywords)
            and len(keywords) == len(set(keywords)), "invalid search keywords")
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
    recipes, errors = [], []
    for path in sorted(root.iterdir()):
        if path.is_dir() and not path.is_symlink() and (path / "package.toml").exists():
            try:
                recipes.append(verify(path))
            except (ValueError, tomllib.TOMLDecodeError, OSError) as exc:
                errors.append(f"{path.name}: {exc}")
    for error in errors:
        print(error, file=sys.stderr)
    print(f"Dunit-PB: {len(recipes)} recipe(s), {len(errors)} error(s); native qualification not implied")
    return int(bool(errors))

if __name__ == "__main__":
    raise SystemExit(main())
