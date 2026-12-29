"""Optional regression test in the Python map environment. No raw rasters needed."""
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/map"))
import sources


class CachedOnly(unittest.TestCase):
    def test_missing_or_stale_inputs_do_not_start_a_request(self):
        with (tempfile.TemporaryDirectory() as cache,
              patch.object(sources, "RAW", Path(cache)),
              patch.dict(os.environ, CAPY_MAP_CACHE_ONLY="1"),
              patch.object(sources.requests, "Session", side_effect=AssertionError("Network attempted"))):
            path = Path(cache) / "sample"
            url = "https://example.invalid/sample"
            with self.assertRaises(FileNotFoundError):
                sources.read(url, path.name)
            path.write_bytes(b"abc")
            path.with_suffix(".source").write_text(json.dumps({
                "url": url, "sha256": sources.digest(path.read_bytes()), "prefix_bytes": 3
            }))
            self.assertEqual(sources.read(url, path.name, 3), path)
            with self.assertRaises(FileNotFoundError):
                sources.read(url, path.name, 2)
            path.write_bytes(b"bad")
            with self.assertRaises(FileNotFoundError):
                sources.read(url, path.name, 3)


if __name__ == "__main__":
    unittest.main()
