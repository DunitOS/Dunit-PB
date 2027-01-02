#!/usr/bin/env python3
"""PBC host-side search of explicitly selected, trusted local recipe trees."""
import argparse
import json
from pathlib import Path
import sys
from check_recipes import NAME, manifest_present, verify, verify_planned


def source_arg(value):
    name, sep, path = value.partition("=")
    if not sep or not NAME.fullmatch(name) or not path:
        raise argparse.ArgumentTypeError("expected SOURCE_ID=LOCAL_DIRECTORY")
    return name, Path(path)


def index(sources):
    rows = []
    if len(sources) != len({name for name, _ in sources}):
        raise ValueError("duplicate source ID")
    for origin, root in sorted(sources):
        for folder in sorted(root.iterdir()):
            if folder.is_symlink() or not folder.is_dir():
                continue
            try:
                if manifest_present(folder / "package.toml"):
                    meta = verify(folder)
                elif manifest_present(folder / "planned.toml"):
                    meta = verify_planned(folder)
                else:
                    continue
            except ValueError as exc:
                raise ValueError(f"{origin}/{folder.name}: {exc}") from exc
            rows.append((origin, meta))
    return rows


def search(rows, query):
    needle = " ".join(query.casefold().split())
    if not needle:
        raise ValueError("empty search query")
    words = needle.split()
    hits = []
    for origin, recipe in rows:
        # Only a strictly verified planned manifest lacks the recipe build table.
        planned = "build" not in recipe
        names = [recipe["name"], *recipe.get("commands", [])]
        keywords = recipe.get("keywords", [])
        description = " ".join(recipe["description"].casefold().split())
        if needle in names:
            rank = 0
        elif needle in keywords:
            rank = 1
        elif all(any(word in field for field in [*names, *keywords, description])
                 for word in words):
            rank = 2
        else:
            continue
        row = {
            "source": origin, "name": recipe["name"], "version": recipe["version"],
            "description": recipe["description"],
            "targets": sorted(recipe["targets"] if planned else recipe["build"]["targets"]),
            "availability": "planned-not-installable" if planned else "recipe-only",
        }
        if planned:
            row["reason"] = recipe["reason"]
            row["license_status"] = recipe["license_status"]
            row["upstream"] = recipe["source"]
        hits.append((rank, origin, recipe["name"], row))
    return [row for _, _, _, row in sorted(hits, key=lambda hit: hit[:3])]


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("-s", "--search", metavar="QUERY")
    mode.add_argument("-u", "--update", action="store_true")
    cli.add_argument("--source", type=source_arg, action="append", metavar="ID=DIR",
                     help="local tree to scan (repeatable); default: this Dunit-PB checkout")
    cli.add_argument("--plan", action="store_true", help="read-only local release update plan")
    cli.add_argument("--installed-manifest", type=Path)
    cli.add_argument("--installed-sha256")
    cli.add_argument("--available-manifest", type=Path)
    cli.add_argument("--available-sha256")
    cli.add_argument("--system")
    cli.add_argument("--target")
    cli.add_argument("--abi-sha256")
    cli.add_argument("--highest-sequence", type=int,
                     help="trusted highest accepted release sequence, not candidate metadata")
    args = cli.parse_args(argv)
    params = (args.installed_manifest, args.installed_sha256,
              args.available_manifest, args.available_sha256,
              args.system, args.target, args.abi_sha256, args.highest_sequence)
    if args.update:
        if not args.plan or args.source or any(value is None for value in params):
            cli.error("-u currently requires --plan and all explicit local manifest/context pins; activation unsupported")
        from release_plan import plan_update
        try:
            results = plan_update(*params)
        except (ValueError, OSError, RecursionError) as exc:
            print(f"pbc: {exc}", file=sys.stderr)
            return 1
    else:
        if args.plan or any(value is not None for value in params):
            cli.error("release update arguments require -u --plan")
        sources = args.source or [("dunit", Path(__file__).resolve().parents[1])]
        try:
            results = search(index(sources), args.search)
        except (ValueError, OSError) as exc:
            print(f"pbc: {exc}", file=sys.stderr)
            return 1
    print(json.dumps(results, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
