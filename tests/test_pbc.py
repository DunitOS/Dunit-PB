import contextlib
import io
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import pbc


def entry(name, *, keywords=(), desc="", commands=()):
    return {"name": name, "version": "1", "description": desc,
            "commands": list(commands), "keywords": list(keywords),
            "build": {"targets": ["x86_64"]}}


class SearchTests(unittest.TestCase):
    def test_rank_and_sources(self):
        rows = [("b", entry("math")), ("a", entry("z", desc="math tool")),
                ("a", entry("calc", keywords=["math"])), ("a", entry("expr", commands=["math"]))]
        hits = pbc.search(rows, " MaTH ")
        self.assertEqual([(h["source"], h["name"]) for h in hits],
                         [("a", "expr"), ("b", "math"), ("a", "calc"), ("a", "z")])
        self.assertEqual(hits, pbc.search(reversed(rows), "math"))
        self.assertTrue(all(h["availability"] == "recipe-only" for h in hits))

    def test_partial_words_and_no_hits(self):
        rows = [("one", entry("example", desc="Science tool", keywords=["desktop"]))]
        self.assertEqual(pbc.search(rows, " SCIen  desk ")[0]["name"], "example")
        self.assertEqual(pbc.search(rows, "sci missing"), [])
        with self.assertRaisesRegex(ValueError, "empty"):
            pbc.search(rows, " ")

    def test_duplicate_source_fails_before_io(self):
        with self.assertRaisesRegex(ValueError, "duplicate source"):
            pbc.index([("a", Path("/unused")), ("a", Path("/unused"))])

    def test_real_cli_and_no_duplicates_lost(self):
        root = str(TOOLS.parent)
        stream = io.StringIO()
        with contextlib.redirect_stdout(stream):
            code = pbc.main(["--source", "z=" + root, "--source", "a=" + root, "-s", "FFprobe"])
        self.assertEqual(code, 0)
        hits = json.loads(stream.getvalue())
        self.assertEqual([(r["source"], r["name"]) for r in hits[:2]],
                         [("a", "ffmpeg"), ("z", "ffmpeg")])

    def test_no_partial_output(self):
        with patch.object(pbc, "index", side_effect=ValueError("broken recipe")):
            out, err = io.StringIO(), io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                self.assertEqual(pbc.main(["-s", "git"]), 1)
            self.assertEqual(out.getvalue(), "")
            self.assertIn("broken recipe", err.getvalue())
