import hashlib
import json
from dataclasses import replace
from pathlib import Path
import tempfile
import unittest
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from test_verify_stage import Fixture
from select_artifact import Prebuilt, choose, main


class SelectionTests(Fixture, unittest.TestCase):
    def setUp(self):
        super().setUp()
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name) / "stage"
        self.manifest_path = self.root.parent / "review.json"
        for package in self.manifest["packages"]:
            for row in package["files"]:
                path = self.root / package["name"] / row["path"]
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b"fixture")
                path.chmod(0o755 if row["executable"] else 0o644)
        self.binary = self.write_review()
        self.params = dict(origin="dunit", expected_plan_sha256=self.plan["plan_sha256"],
                           sdk_sha256=self.sdk, abi_sha256=self.abi)

    def write_review(self):
        raw = json.dumps(self.manifest, sort_keys=True).encode()
        self.manifest_path.write_bytes(raw)
        return Prebuilt("dunit", self.manifest_path, hashlib.sha256(raw).hexdigest(), self.root)

    def choose(self, candidate=None, **params):
        return choose(self.catalog, self.plan, prebuilt=candidate, **dict(self.params, **params))

    def test_absence_only_plans_source(self):
        result = self.choose()
        self.assertEqual(result["selection"], "source-build-required")
        self.assertEqual(result["build"], "not-executed")
        self.assertTrue(result["source_build_requires_isolation"])
        self.assertIsNone(result["manifest_sha256"])
        self.assertEqual(result["packages"], ["dunit/lib", "dunit/app"])
        self.assertEqual(result["plan"], self.plan)

    def test_valid_prebuilt_preferred(self):
        result = self.choose(self.binary)
        self.assertEqual(result["selection"], "verified-prebuilt-stage")
        self.assertEqual(result["manifest_sha256"], self.binary.manifest_sha256)
        self.assertEqual(result["target"], "x86_64")
        self.assertEqual(result["sdk_sha256"], self.sdk)
        self.assertEqual(result["abi_sha256"], self.abi)
        self.assertFalse(result["native_abi_qualified"])
        self.assertFalse(result["publisher_authenticated"])
        self.assertEqual(result["activation"], "not-performed")

    def test_origin_and_context_mismatch_never_fallback(self):
        with self.assertRaisesRegex(ValueError, "origin mismatch"):
            self.choose(replace(self.binary, origin="other"))
        for field in ("sdk_sha256", "abi_sha256"):
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, "context mismatch"):
                self.choose(self.binary, **{field: "a" * 64})
        self.manifest["target"] = "aarch64"
        with self.assertRaisesRegex(ValueError, "context mismatch"):
            self.choose(self.write_review())

    def test_plan_pins_and_recipe_drift_for_both_methods(self):
        for candidate in (None, self.binary):
            with self.subTest(candidate=candidate), self.assertRaisesRegex(ValueError, "plan pin mismatch"):
                self.choose(candidate, expected_plan_sha256="d" * 64)
        self.catalog["lib"]["script_sha256"] = "d" * 64
        for candidate in (None, self.binary):
            with self.subTest(candidate=candidate), self.assertRaisesRegex(ValueError, "differs"):
                self.choose(candidate)

    def test_missing_or_corrupt_advertised_candidate_never_fallback(self):
        with self.assertRaisesRegex(ValueError, "manifest pin mismatch"):
            self.choose(replace(self.binary, manifest_sha256="1" * 64))
        path = self.root / "app/app/run"
        path.write_bytes(b"corrupt")
        with self.assertRaisesRegex(ValueError, "staged file mismatch"):
            self.choose(self.binary)
        path.write_bytes(b"fixture")
        with self.assertRaises(FileNotFoundError):
            self.choose(replace(self.binary, stage=self.root.parent / "absent"))
        self.manifest_path.unlink()
        with self.assertRaises(FileNotFoundError):
            self.choose(self.binary)

    def test_partial_graph_and_mode_refused(self):
        path = self.root / "app/app/run"
        path.chmod(0o4755)
        with self.assertRaisesRegex(ValueError, "unexpected file"):
            self.choose(self.binary)
        path.chmod(0o755)
        self.manifest["packages"].pop()
        with self.assertRaisesRegex(ValueError, "complete dependency graph"):
            self.choose(self.write_review())

    def test_cli_partial_candidate_refused(self):
        args = ["--origin", "dunit", "--plan", "ignored.json", "--plan-sha256", self.plan["plan_sha256"],
                "--sdk-sha256", self.sdk, "--abi-sha256", self.abi, "--binary-origin", "dunit"]
        with self.assertRaises(SystemExit) as ex:
            main(args)
        self.assertEqual(ex.exception.code, 2)
