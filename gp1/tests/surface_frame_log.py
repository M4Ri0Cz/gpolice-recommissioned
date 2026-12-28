#!/usr/bin/env python3
"""Regression tests for delayed GPU measurements in surface benchmark logs."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from surface_timing import analyse


BASE = "section,phase,work_ms,surface_state"
OLDER = BASE + ",world_gpu_ms,world_gpu_state"
TAGGED = OLDER + ",surface_frame,world_gpu_frame"


class SurfaceFrameLog(unittest.TestCase):
    def report(self, header, *rows):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "frames.csv"
            path.write_text("\n".join([header, *rows]) + "\n")
            return analyse(path)

    def test_crossing_section_and_menu(self):
        result = self.report(TAGGED,
                             "city,game,1,1,,,1,",
                             "ground,game,2,0,2.51,1,2,1",
                             "menu,frontend,3,0,1.75,0,2,2")
        self.assertEqual(set(result), {"city", "ground"})
        self.assertEqual(result["city"]["world_gpu_ms"]["on"]["median"], 2.51)
        ground = result["ground"]
        self.assertEqual(ground["work_ms"]["off"]["median"], 2)
        self.assertEqual(ground["world_gpu_ms"]["off"]["median"], 1.75)
        self.assertIsNone(ground["world_gpu_ms"]["on_minus_off"])

    def test_unknown_duplicate_or_wrong_state(self):
        for rows in [("ground,game,2,0,2.5,1,2,4",),
                     ("ground,game,2,0,2.5,1,2,1", "ground,game,3,0,2.6,1,3,1"),
                     ("ground,game,2,0,2.5,0,2,1",)]:
            with self.subTest(rows=rows), self.assertRaisesRegex(SystemExit, "unmatched GPU"):
                self.report(TAGGED, "city,game,1,1,,,1,", *rows)

    def test_older_state_only_log(self):
        city = self.report(OLDER, "city,game,1,1,2.5,0", "city,game,2,0,3.5,1")["city"]
        self.assertEqual(city["world_gpu_ms"]["on_minus_off"], dict(median=1, p95=1))
        self.assertEqual(city["work_ms"]["on_minus_off"], dict(median=-1, p95=-1))

    def test_cpu_only_and_missing_gpu_columns(self):
        result = self.report(BASE, "city,game,1,1")
        self.assertEqual(set(result["city"]), {"work_ms"})
        with self.assertRaisesRegex(SystemExit, "issuing GPU state"):
            self.report(BASE + ",world_gpu_ms")
        with self.assertRaisesRegex(SystemExit, "game presentation"):
            self.report(OLDER + ",world_gpu_frame")


if __name__ == "__main__":
    unittest.main()
