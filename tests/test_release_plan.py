import contextlib
import copy
import hashlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import pbc
from release_plan import plan_update

ABI = "a" * 64


def package(name="dunit/curl", revision=2, version="8.0", sha="d"):
    return {"id": name, "version": version, "revision": revision,
            "artifact_sha256": sha * 64}


def release(seq, packages=None, **changes):
    result = {"format": 1, "kind": "offline-system-release", "system": "dunit-os",
              "target": "x86_64", "abi_sha256": ABI, "sdk_sha256": "b" * 64,
              "sequence": seq, "source_commit": "1" * 40,
              "kernel_sha256": "c" * 64, "system_sha256": "e" * 64,
              "packages": [package()] if packages is None else packages}
    result.update(changes)
    return result


class ReleasePlanTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.installed = release(10)
        self.available = release(11, [package("dunit/zlib", 1, "1.3", "7"),
            package(revision=3, version="8.1", sha="8")], kernel_sha256="9" * 64,
            system_sha256="f" * 64, source_commit="2" * 40)

    def inputs(self, available=None, *, highest=10, installed=None, **overrides):
        before = self.installed if installed is None else installed
        after = self.available if available is None else available
        a, b = self.root / "installed.json", self.root / "available.json"
        a.write_bytes(json.dumps(before, sort_keys=True).encode())
        b.write_bytes(json.dumps(after, sort_keys=True).encode())
        args = {"installed_path": a, "installed_pin": hashlib.sha256(a.read_bytes()).hexdigest(),
                "available_path": b, "available_pin": hashlib.sha256(b.read_bytes()).hexdigest(),
                "system": "dunit-os", "target": "x86_64", "abi": ABI, "highest_sequence": highest}
        args.update(overrides)
        return args

    def cli_args(self, inputs):
        args = ["-u", "--plan"]
        for flag, key in [("--installed-manifest", "installed_path"),
            ("--installed-sha256", "installed_pin"), ("--available-manifest", "available_path"),
            ("--available-sha256", "available_pin"), ("--system", "system"), ("--target", "target"),
            ("--abi-sha256", "abi"), ("--highest-sequence", "highest_sequence")]:
            args += [flag, str(inputs[key])]
        return args

    def test_real_cli_deterministic_and_read_only(self):
        inputs = self.inputs()
        paths = inputs["installed_path"], inputs["available_path"]
        original = [path.read_bytes() for path in paths]
        outputs = []
        for _ in range(2):
            stream = io.StringIO()
            with contextlib.redirect_stdout(stream):
                self.assertEqual(pbc.main(self.cli_args(inputs)), 0)
            outputs.append(stream.getvalue())
        self.assertEqual(outputs[0], outputs[1])
        result = json.loads(outputs[0])
        self.assertEqual(result["status"], "update-planned")
        self.assertEqual(result["activation"], "not-performed")
        self.assertTrue(result["requires_inactive_generation"])
        self.assertTrue(result["reboot_required"])
        self.assertEqual(result["rollback_target"], result["from"])
        self.assertEqual([row["component"] for row in result["components"]], ["kernel", "system"])
        self.assertEqual([(row["id"], row["action"]) for row in result["package_changes"]],
                         [("dunit/curl", "upgrade"), ("dunit/zlib", "add")])
        self.assertEqual(original, [path.read_bytes() for path in paths])

    def test_equal_current_pin_is_no_update(self):
        result = plan_update(**self.inputs(self.installed))
        self.assertEqual(result["status"], "up-to-date")
        self.assertFalse(result["requires_inactive_generation"])
        self.assertFalse(result["reboot_required"])
        self.assertIsNone(result["rollback_target"])

    def test_userspace_update_does_not_assert_hot_activation(self):
        result = plan_update(**self.inputs(release(11, system_sha256="f" * 64)))
        self.assertFalse(result["reboot_required"])
        self.assertEqual(result["activation"], "not-performed")
        self.assertTrue(result["requires_inactive_generation"])

    def test_release_sequence_and_rollback_high_water(self):
        for candidate, highest in [(release(9), 10), (release(10, source_commit="2" * 40), 10),
                                   (self.installed, 12), (self.available, 12)]:
            with self.subTest(candidate=candidate["sequence"], highest=highest):
                with self.assertRaisesRegex(ValueError, "downgrade|replay|reused"):
                    plan_update(**self.inputs(candidate, highest=highest))
        with self.assertRaisesRegex(ValueError, "high-water"):
            plan_update(**self.inputs(highest=9))
        fresh = copy.deepcopy(self.available)
        fresh["sequence"] = 13
        result = plan_update(**self.inputs(fresh, highest=12))
        self.assertEqual(result["rollback_target"]["sequence"], 10)
        self.assertEqual(result["to"]["sequence"], 13)

    def test_package_revision_and_origin(self):
        for rows, reason in [([package(revision=1)], "revision downgrade"),
            ([package(version="8.1")], "revision reused"), ([package(sha="8")], "revision reused"),
            ([], "remove or switch origin"), ([package("other/curl", revision=9)], "remove or switch origin"),
            ([package(), package("other/curl")], "duplicate package"), ([package(), package()], "duplicate package"),
            ([package(revision=True)], "invalid package"), ([package(version="8" + chr(10) + "1")], "invalid package")]:
            with self.subTest(reason=reason):
                with self.assertRaisesRegex(ValueError, reason):
                    plan_update(**self.inputs(release(11, rows)))

    def test_pins_context_and_shape(self):
        for overrides in [{"system": "other-os"}, {"target": "aarch64"}, {"abi": "5" * 64},
                          {"installed_pin": None}, {"available_pin": "6" * 64}, {"highest": True}]:
            with self.subTest(overrides=overrides):
                with self.assertRaises(ValueError):
                    plan_update(**self.inputs(**overrides))
        for bad in [release(True), release(11, target="aarch64"), release(11, abi_sha256="2" * 64),
                    release(11, system="other"), release(11, kernel_sha256="0" * 64),
                    release(11, source_commit="main"), release(11, extra=True)]:
            with self.assertRaises(ValueError):
                plan_update(**self.inputs(bad))

    def test_duplicate_json_and_symlink(self):
        inputs = self.inputs()
        path = inputs["available_path"]
        raw = path.read_bytes().replace(b'"sequence": 11', b'"sequence": 11, "sequence": 11')
        path.write_bytes(raw)
        inputs["available_pin"] = hashlib.sha256(raw).hexdigest()
        with self.assertRaisesRegex(ValueError, "duplicate JSON"):
            plan_update(**inputs)
        inputs = self.inputs()
        link = self.root / "link.json"
        link.symlink_to(inputs["available_path"])
        inputs["available_path"] = link
        with self.assertRaises(ValueError):
            plan_update(**inputs)

    def test_bare_update_and_search_update_flags_fail(self):
        for args in (["-u"], ["-u", "--plan"], ["-s", "curl", "--plan"]):
            with contextlib.redirect_stderr(io.StringIO()):
                with self.assertRaises(SystemExit) as failure:
                    pbc.main(args)
                self.assertEqual(failure.exception.code, 2)
