import contextlib
import hashlib
import io
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import sys

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import verify_stage as stage
from resolve_graph import load_catalog, resolve


def item(name, artifacts, dependencies=()):
    return {
        "recipe": {"name": name, "version": "1", "commands": [],
                   "source": {"kind": "git", "url": "https://example.org/review", "commit": "1"*40},
                   "artifacts": artifacts, "build": {"mode": "musl-static", "targets": ["x86_64"],
                   "target_dependencies": list(dependencies), "host_dependencies": []}},
        "manifest_sha256": "2"*64, "script_sha256": "3"*64, "recipe_files": [],
    }


def file(path, data=b"fixture", executable=False):
    return {"path": path, "size": len(data), "sha256": hashlib.sha256(data).hexdigest(),
            "executable": executable}


class Fixture:
    def setUp(self):
        self.catalog = {"app": item("app", ["app/run"], ["lib"]),
                        "lib": item("lib", ["system/include"])}
        self.plan = resolve(self.catalog, ["app"], "x86_64")
        self.sdk, self.abi = "b"*64, "c"*64
        self.manifest = {"format": 1, "kind": "offline-stage-review",
                         "plan_sha256": self.plan["plan_sha256"], "target": "x86_64",
                         "sdk_sha256": self.sdk, "abi_sha256": self.abi,
                         "packages": [{"name": "app", "files": [file("app/run", executable=True)]},
                                      {"name": "lib", "files": [file("system/include/sha256")]},
                                      ]}

    def trees(self):
        return stage.manifest_trees(self.catalog, self.plan, self.manifest, self.sdk, self.abi)


class ManifestTests(Fixture, unittest.TestCase):
    def test_complete_metadata(self):
        trees = self.trees()
        self.assertEqual(set(trees), {"app", "lib"})
        self.assertEqual(trees["lib"]["system"]["include"]["sha256"][0]["path"], "system/include/sha256")

    def test_context_and_graph_lock(self):
        self.manifest["sdk_sha256"] = "d"*64
        with self.assertRaisesRegex(ValueError, "context mismatch"):
            self.trees()
        self.manifest["sdk_sha256"] = self.sdk
        self.catalog["lib"]["script_sha256"] = "d"*64
        with self.assertRaisesRegex(ValueError, "differs"):
            self.trees()

    def test_missing_dependency(self):
        self.manifest["packages"].pop()
        with self.assertRaisesRegex(ValueError, "complete dependency graph"):
            self.trees()

    def test_ownership_conflicts(self):
        self.catalog["app"]["recipe"]["artifacts"] = ["system/include/sha256"]
        self.manifest["packages"][0]["files"] = [file("system/include/sha256")]
        with self.assertRaisesRegex(ValueError, "exact file ownership collision"):
            self.trees()
        self.catalog["app"]["recipe"]["artifacts"] = ["system/include"]
        self.manifest["packages"][0]["files"] = [file("system/include")]
        with self.assertRaisesRegex(ValueError, "file/directory ownership collision"):
            self.trees()

    def test_path_and_metadata_rejection(self):
        original = self.manifest["packages"][1]["files"][0]
        for path in ("/outside", "../outside", "system/include/../file",
                     "system//include/file", "system/include/.", "system/include/x\\y",
                     "system/include/x\0", "system/other"):
            with self.subTest(path=path), self.assertRaises(ValueError):
                self.manifest["packages"][1]["files"] = [dict(original, path=path)]
                self.trees()
        self.manifest["packages"][1]["files"] = [dict(original, size=True)]
        with self.assertRaisesRegex(ValueError, "invalid staged file metadata"):
            self.trees()

    def test_declared_paths_and_limits(self):
        self.catalog["lib"]["recipe"]["artifacts"].append("system/lib/next.a")
        with self.assertRaisesRegex(ValueError, "missing declared artifacts"):
            self.trees()
        self.catalog["lib"]["recipe"]["artifacts"].pop()
        with patch.object(stage, "MAX_FILES", 1), self.assertRaisesRegex(ValueError, "stage size limit"):
            self.trees()

    def test_strict_json_keys(self):
        with self.assertRaisesRegex(ValueError, "duplicate JSON key"):
            json.loads('{"target":"x86_64","target":"aarch64"}', object_pairs_hook=stage.pairs)


class StageTests(Fixture, unittest.TestCase):
    def setUp(self):
        super().setUp()
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name) / "stage"
        for package in self.manifest["packages"]:
            for data in package["files"]:
                p = self.root / package["name"] / data["path"]
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(b"fixture")
                p.chmod(0o755 if data["executable"] else 0o644)

    def verify_stage(self):
        stage.verify(self.catalog, self.plan, self.manifest, self.sdk, self.abi, self.root)

    def test_clean_stage(self):
        self.verify_stage()

    def test_changed_bytes(self):
        (self.root / "app/app/run").write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "staged file mismatch"):
            self.verify_stage()

    def test_extra_or_missing_file(self):
        p = self.root / "foo"
        p.touch()
        with self.assertRaisesRegex(ValueError, "extra stage entry"):
            self.verify_stage()
        p.unlink()
        (self.root / "app/app/run").unlink()
        with self.assertRaisesRegex(ValueError, "missing staged entries"):
            self.verify_stage()

    def test_mode_link_and_symlink(self):
        file = self.root / "app/app/run"
        file.chmod(0o4755)
        with self.assertRaisesRegex(ValueError, "unexpected file"):
            self.verify_stage()
        file.chmod(0o755)
        link = self.root.parent / "outside"
        os.link(file, link)
        with self.assertRaisesRegex(ValueError, "unexpected file"):
            self.verify_stage()
        file.unlink()
        file.symlink_to(link)
        with self.assertRaisesRegex(ValueError, "unexpected file"):
            self.verify_stage()

    def test_manifest_digest(self):
        p = self.root.parent / "manifest.json"
        raw = json.dumps(self.manifest).encode()
        p.write_bytes(raw)
        self.assertEqual(stage.read_json(p, hashlib.sha256(raw).hexdigest()), self.manifest)
        with self.assertRaisesRegex(ValueError, "manifest pin mismatch"):
            stage.read_json(p, "1"*64)

    def test_cli_with_real_catalog(self):
        catalog_root = self.root.parent / "catalog"
        for name, entry in self.catalog.items():
            package = catalog_root / name
            package.mkdir(parents=True)
            recipe = entry["recipe"]
            (package / "package.toml").write_text(
                f'format = 1\nname = "{name}"\nversion = "1"\n'
                'description = "Host fixture only"\nlicense = "MIT"\n'
                'package_type = "library"\ncommands = []\n'
                'artifacts = ' + json.dumps(recipe["artifacts"]) + '\n'
                '[source]\nkind = "git"\nurl = "https://example.org/review"\n'
                'commit = "' + "1"*40 + '"\n'
                '[build]\nmode = "musl-static"\nscript = "build.sh"\n'
                'host_dependencies = []\ntargets = ["x86_64"]\n'
                'target_dependencies = ' + json.dumps(recipe["build"]["target_dependencies"]) + '\n')
            (package / "build.sh").write_text("#!/bin/sh\nexit 42\n")
        plan = resolve(load_catalog(catalog_root), ["app"], "x86_64")
        self.manifest["plan_sha256"] = plan["plan_sha256"]
        plan_path = self.root.parent / "plan.json"
        plan_path.write_text(json.dumps(plan))
        manifest_path = self.root.parent / "manifest.json"
        raw = json.dumps(self.manifest).encode()
        manifest_path.write_bytes(raw)
        command = ["--root", str(catalog_root), "--plan", str(plan_path),
                   "--manifest", str(manifest_path), "--manifest-sha256",
                   hashlib.sha256(raw).hexdigest(), "--sdk-sha256", self.sdk,
                   "--abi-sha256", self.abi, "--stage", str(self.root)]
        stdout, stderr = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr):
            self.assertEqual(stage.main(command), 0)
            self.assertIn("no install", stdout.getvalue())
            (self.root / "app/app/run").write_bytes(b"changed")
            self.assertEqual(stage.main(command), 1)
            self.assertIn("staged file mismatch", stderr.getvalue())
