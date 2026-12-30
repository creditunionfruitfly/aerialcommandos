"""Optional regression test in the Python map environment. No raw rasters needed."""
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/map"))
import numpy as np
import sources
import tiles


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


class InlandWater(unittest.TestCase):
    def test_bounded_adjustment_only_inside_unmeasured_water(self):
        margin = next(row["margin"] for row in tiles.STREAM["regions"]["extensions"] if "margin" in row)
        scale = tiles.ENC["height_scale"]
        original = np.full((9, 7), -round(tiles.ENC["min_depth_m"]*scale), dtype=np.int16)
        cover = np.full_like(original, 11, dtype=np.uint8)
        measured = np.zeros_like(original, dtype=bool)
        # Dry bank, measured depth, offshore class, full-depth fallback.
        original[0, 0] = round(tiles.ENC["min_height_m"]*scale)
        measured[1, 0] = True
        cover[2, 0] = 250
        original[3, 0] = -round(tiles.ENC["inland_depth_m"]*scale)
        cut = dict(height=original.copy(), cover=cover, measured=measured)
        padding = tiles.STREAM["regions"]["guard"]
        guarded = np.pad(cover, padding, constant_values=11)
        bed = tiles.inland_bed(cut, guarded, margin)
        np.testing.assert_array_equal(bed[:4, 0], original[:4, 0])
        np.testing.assert_array_equal(bed < 0, original < 0)
        np.testing.assert_array_equal(cut["height"], original)
        self.assertEqual((original-bed).min(), 0)
        self.assertEqual((original-bed).max(), round(margin["bound_m"]*scale))
        self.assertEqual(bed.min(), original.min())
        with self.assertRaisesRegex(ValueError, "adjacent cells"):
            tiles.inland_bed(cut, cover, margin)
        with self.assertRaisesRegex(ValueError, "adjacent cells"):
            tiles.inland_bed(cut, guarded[:, :-1], margin)


class CoastalSand(unittest.TestCase):
    def test_only_two_verified_negative_grades_submerge_sand(self):
        # Sand, an exposed beach, a missing survey, an exact threshold,
        # a missing USGS elevation, a marsh, and the existing bridge case.
        limit = -tiles.ENC["min_depth_m"]
        deep = -max(tiles.ENC["bridge_depth_m"], -limit) * 2
        missing = tiles.MISSING
        for enabled in (False, True):
            with self.subTest(verify_sand=enabled):
                land = np.array([[31, 31, 31, 31, 31, 95, 23]], dtype=np.uint8)
                dem = np.array([[deep, 1, deep, deep, missing, deep, 1]])
                bathy = np.array([[deep, deep, missing, limit, deep, deep, deep]])
                wet = np.zeros(land.shape, dtype=bool)
                with patch.object(tiles, "cudem", return_value=(bathy, [], [])):
                    tiles.coastal_floor({}, tiles.STREAM["regions"], land, dem, wet, None,
                                        verify_sand=enabled)
                self.assertEqual(wet.tolist(), [[enabled, False, False, False, False, False, True]])
                self.assertEqual(land.tolist(), [[11 if enabled else 31, 31, 31, 31, 31, 95, 11]])
                self.assertTrue(np.array_equal(dem < 0, wet))


if __name__ == "__main__":
    unittest.main()
