import sys
import tempfile
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_recipes import verify

RECIPE = '''
format = 1
name = "fixture"
version = "1"
description = "Synthetic recipe format fixture; not a real application"
license = "MIT"
commands = ["fixture"]
[source]
kind = "git"
url = "https://example.org/fixture.git"
commit = "1111111111111111111111111111111111111111"
[build]
mode = "musl-static"
script = "build.sh"
host_dependencies = []
target_dependencies = []
targets = ["x86_64"]
'''

class RecipeTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.folder = Path(self.temp.name) / "fixture"
        self.folder.mkdir()
        (self.folder / "build.sh").write_text("#!/bin/sh\nexit 0\n")
    def check(self, recipe):
        (self.folder / "package.toml").write_text(recipe)
        return verify(self.folder)
    def test_valid(self):
        self.assertEqual(self.check(RECIPE)["commands"], ["fixture"])
    def test_keywords(self):
        import json
        for good in ([], ["science", "command-line"]):
            self.assertEqual(self.check("keywords = " + json.dumps(good) + "\n" + RECIPE)["keywords"], good)
        for bad in (["Math"], ["кино"], ["two words"], ["a--b"], ["tag", "tag"], [1], ["x"*65], "text"):
            with self.subTest(bad=bad), self.assertRaisesRegex(ValueError, "invalid search keywords"):
                self.check("keywords = " + json.dumps(bad, ensure_ascii=False) + "\n" + RECIPE)
    def test_format_and_name(self):
        for recipe in (RECIPE.replace("format = 1", "format = true"),
                       RECIPE.replace('name = "fixture"', 'name = "another"')):
            with self.assertRaises(ValueError):
                self.check(recipe)
    def test_not_immutable(self):
        for ref in ("main", "0" * 40):
            with self.assertRaises(ValueError):
                self.check(RECIPE.replace("1" * 40, ref))
    def test_archive(self):
        recipe = RECIPE.replace('kind = "git"', 'kind = "archive"').replace(
            'commit = "' + "1" * 40 + '"', 'sha256 = "' + "a" * 64 + '"')
        self.assertEqual(self.check(recipe)["source"]["kind"], "archive")
    def test_targets_and_duplicate_commands(self):
        for recipe in (RECIPE.replace('["x86_64"]', '["mips"]'),
                       RECIPE.replace('["fixture"]', '["fixture","fixture"]')):
            with self.assertRaises(ValueError):
                self.check(recipe)
    def test_library_outputs(self):
        recipe = RECIPE.replace('commands = ["fixture"]', 'package_type = "library"\ncommands = []\nartifacts = ["lib/libfixture.a","include/fixture.h"]')
        self.assertEqual(self.check(recipe)["package_type"], "library")
        for value in ("/lib/libfixture.a", "../outside", "lib/../libfixture.a", "lib//libfixture.a"):
            with self.assertRaises(ValueError):
                self.check(recipe.replace("lib/libfixture.a", value))
        with self.assertRaises(ValueError):
            self.check(recipe.replace('["lib/libfixture.a","include/fixture.h"]', "[]"))
    def test_script_required(self):
        (self.folder / "build.sh").unlink()
        with self.assertRaises(ValueError):
            self.check(RECIPE)

if __name__ == "__main__":
    unittest.main()
