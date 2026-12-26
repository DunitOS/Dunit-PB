import sys
import tempfile
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from resolve_graph import resolve, load_catalog, verify_plan, recipe_tree


def item(name, deps=(), targets=("x86_64",), commands=()):
    return {"recipe":{"name":name,"version":"1","source":{"kind":"git","url":"https://example.org/a","commit":"1"*40},"commands":list(commands),"build":{"mode":"musl-static","targets":list(targets),"target_dependencies":list(deps),"host_dependencies":["gcc"]}},"manifest_sha256":"2"*64,"script_sha256":"3"*64,"recipe_files":[]}

class GraphTests(unittest.TestCase):
    def test_diamond_and_stable_root_order(self):
        c={n:item(n,d) for n,d in [("a",("b","c")),("b",("d",)),("c",("d",)),("d",())]}
        p=resolve(c,["c","a","a"],"x86_64")
        self.assertEqual([x["name"] for x in p["build_order"]],["d","b","c","a"])
        self.assertEqual(p,resolve(c,["a","c"],"x86_64"))
    def test_missing_dependency(self):
        with self.assertRaisesRegex(ValueError,"missing recipe: b"):
            resolve({"a":item("a",("b",))},["a"],"x86_64")
    def test_cycle(self):
        with self.assertRaisesRegex(ValueError,"a -> b -> a"):
            resolve({"a":item("a",("b",)),"b":item("b",("a",))},["a"],"x86_64")
    def test_dependency_target_mismatch(self):
        with self.assertRaisesRegex(ValueError,"b does not declare aarch64"):
            resolve({"a":item("a",("b",),("aarch64",)),"b":item("b")},["a"],"aarch64")
    def test_command_collision(self):
        with self.assertRaisesRegex(ValueError,"declared command collision"):
            resolve({"a":item("a",commands=("same",)),"b":item("b",commands=("same",))},["a","b"],"x86_64")
    def test_recipe_change_alters_plan_hash(self):
        c={"a":item("a")};p=resolve(c,["a"],"x86_64");c["a"]["script_sha256"]="4"*64
        self.assertNotEqual(p["plan_sha256"],resolve(c,["a"],"x86_64")["plan_sha256"])
    def test_plan_verification_detects_tampering(self):
        c={"a":item("a")};p=resolve(c,["a"],"x86_64")
        verify_plan(c,p)
        p["build_order"][0]["version"]="2"
        with self.assertRaisesRegex(ValueError,"differs"):
            verify_plan(c,p)
    def test_recipe_patch_changes_plan_identity(self):
        c={"a":item("a")}
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp);(folder/"patches").mkdir()
            patch=folder/"patches"/"x.patch";patch.write_text("before")
            c["a"]["recipe_files"]=recipe_tree(folder)
            p=resolve(c,["a"],"x86_64")
            patch.write_text("after")
            c["a"]["recipe_files"]=recipe_tree(folder)
            with self.assertRaisesRegex(ValueError,"differs"):
                verify_plan(c,p)
    def test_non_regular_recipe_input_refused(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp);(folder/"link").symlink_to("/nonexistent")
            with self.assertRaisesRegex(ValueError,"non-regular"):
                recipe_tree(folder)
    def test_current_catalog_priority_graph(self):
        c=load_catalog(Path(__file__).resolve().parents[1]);
        p=resolve(c,["git","curl","libpng"],"x86_64");order=[x["name"] for x in p["build_order"]]
        self.assertLess(order.index("zlib"),order.index("git"));self.assertLess(order.index("mbedtls"),order.index("curl"));self.assertLess(order.index("zlib"),order.index("libpng"));self.assertEqual(order.count("zlib"),1)

if __name__=="__main__":unittest.main()
