"""Planned discovery must remain metadata-only and never resolve to a build."""
import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import check_recipes
import pbc
import resolve_graph

PLANNED = '''format = 1
kind = "planned"
name = "fixture"
version = "0.1.0"
description = "Experimental native test application"
keywords = ["browser", "web"]
targets = ["x86_64"]
reason = "Native build not qualified"
license_status = "unconfirmed"
[source]
kind = "git"
url = "https://example.org/project.git"
commit = "1234567890123456789012345678901234567890"
'''
RECIPE = '''format = 1
name = "fixture"
version = "0.1.0"
description = "Fixture"
license = "MIT"
commands = ["fixture"]
[source]
kind = "git"
url = "https://example.org/project.git"
commit = "1234567890123456789012345678901234567890"
[build]
mode = "sdk-static"
script = "build.sh"
host_dependencies = []
target_dependencies = []
targets = ["x86_64"]
'''


class PlannedTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.folder = self.root / "fixture"
        self.folder.mkdir()
        self.path = self.folder / "planned.toml"
        self.path.write_text(PLANNED)

    def cli(self, query="fixture"):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = pbc.main(["--source", "fixture=" + str(self.root), "-s", query])
        return code, out.getvalue(), err.getvalue()

    def test_metadata_only_search_and_missing_dependency_plan(self):
        code, out, err = self.cli("browser")
        self.assertEqual((code, err), (0, ""))
        row, = json.loads(out)
        self.assertEqual(row["availability"], "planned-not-installable")
        self.assertEqual(row["targets"], ["x86_64"])
        self.assertEqual(row["upstream"]["commit"], "1234567890123456789012345678901234567890")
        self.assertEqual(row["license_status"], "unconfirmed")
        self.assertIn("not qualified", row["reason"])
        self.assertEqual(resolve_graph.load_catalog(self.root), {})
        with self.assertRaisesRegex(ValueError, "missing recipe: fixture"):
            resolve_graph.resolve(resolve_graph.load_catalog(self.root), ["fixture"], "x86_64")
        with self.assertRaisesRegex(ValueError, "regular recipe file"):
            check_recipes.verify(self.folder)
        dep = self.root / "dep"
        dep.mkdir()
        (dep / "package.toml").write_text(RECIPE.replace('name = "fixture"', 'name = "dep"')
                                          .replace('commands = ["fixture"]', 'commands = ["dep"]')
                                          .replace('target_dependencies = []', 'target_dependencies = ["fixture"]'))
        (dep / "build.sh").write_text("exit 1\n")
        with self.assertRaisesRegex(ValueError, "missing recipe: fixture"):
            resolve_graph.resolve(resolve_graph.load_catalog(self.root), ["dep"], "x86_64")

    def test_fail_closed_on_invalid_or_executable_manifest_fields(self):
        invalid = [
            PLANNED.replace('kind = "planned"', 'kind = "recipe"'),
            PLANNED.replace('format = 1', 'format = true'),
            PLANNED.replace('name = "fixture"', 'name = "other"'),
            PLANNED.replace('reason = "Native build not qualified"', 'reason = ""'),
            PLANNED.replace('license_status = "unconfirmed"', 'license_status = "MIT"'),
            PLANNED.replace('keywords = ["browser", "web"]', 'keywords = ["browser", "browser"]'),
            PLANNED.replace('targets = ["x86_64"]', 'targets = ["mips"]'),
            PLANNED.replace('targets = ["x86_64"]', 'targets = ["x86_64", "x86_64"]'),
            PLANNED.replace('https://example.org/project.git', 'http://example.org/project.git'),
            PLANNED.replace('https://example.org/project.git', 'https://user:pass@example.org/project.git'),
            PLANNED.replace('https://example.org/project.git', 'https://example.org/project.git?bad=1'),
            PLANNED.replace('https://example.org/project.git', 'https://example.org/project.git#main'),
            PLANNED.replace('1234567890123456789012345678901234567890', '0'*40),
            PLANNED.replace('1234567890123456789012345678901234567890', 'main'),
            PLANNED.replace('[source]', 'commands = ["fixture"]\n[source]'),
            PLANNED.replace('[source]', 'artifacts = ["app/fixture"]\n[source]'),
            PLANNED + '\n[build]\nscript = "build.sh"\n',
            PLANNED + '\nbranch = "main"\n',
        ]
        for raw in invalid:
            with self.subTest(raw=raw):
                self.path.write_text(raw)
                with self.assertRaises(ValueError):
                    check_recipes.verify_planned(self.folder)
                code, out, err = self.cli()
                self.assertEqual((code, out), (1, ""))
                self.assertIn("fixture/fixture:", err)

    def test_symlink_and_coexistence_fail(self):
        self.path.unlink()
        self.path.symlink_to(self.root / "missing")
        with self.assertRaisesRegex(ValueError, "regular discovery file"):
            check_recipes.verify_planned(self.folder)
        self.assertEqual(self.cli()[0], 1)
        self.path.unlink()
        self.path.write_text(PLANNED)
        (self.folder / "package.toml").write_text(RECIPE)
        (self.folder / "build.sh").write_text("exit 1\n")
        for verify in (check_recipes.verify, check_recipes.verify_planned):
            with self.assertRaisesRegex(ValueError, "must not coexist"):
                verify(self.folder)
        self.assertEqual(self.cli()[0], 1)
        with self.assertRaisesRegex(ValueError, "must not coexist"):
            resolve_graph.load_catalog(self.root)
        self.path.unlink()
        self.assertEqual(self.cli()[0], 0)
        self.assertEqual(json.loads(self.cli()[1])[0]["availability"], "recipe-only")
        self.assertIn("fixture", resolve_graph.load_catalog(self.root))

    def test_readme_only_remains_invisible_and_no_script_runs(self):
        self.path.unlink()
        (self.folder / "README.md").write_text("planned only")
        self.assertEqual(json.loads(self.cli()[1]), [])
        self.path.write_text(PLANNED)
        script = self.folder / "build.sh"
        script.write_text("#!/bin/sh\nexit 1\n")
        script.chmod(0o755)
        with patch("subprocess.Popen", side_effect=AssertionError("no recipe execution")):
            self.assertEqual(self.cli()[0], 0)

    def test_real_wing_and_existing_recipes(self):
        root = TOOLS.parent
        rows = pbc.index([("dunit", root)])
        hits = pbc.search(rows, "wing")
        wing, = hits
        self.assertEqual(wing["name"], "wing")
        self.assertEqual(wing["availability"], "planned-not-installable")
        self.assertEqual(wing["upstream"]["commit"], "9cd9e71242f8e938cfe2121e379b48c07b1cdd77")
        self.assertTrue(any(row["name"] == "wing" for row in pbc.search(rows, "browser")))
        self.assertTrue(all(row["availability"] == "recipe-only" for row in pbc.search(rows, "ffprobe")))
        catalog = resolve_graph.load_catalog(root)
        self.assertNotIn("wing", catalog)
        self.assertTrue(resolve_graph.resolve(catalog, ["bzip2"], "x86_64")["build_order"])


if __name__ == "__main__":
    unittest.main()
