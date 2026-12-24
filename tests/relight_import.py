"""Synthetic importer checks. No rendered artwork or game library needed."""
from pathlib import Path
import hashlib
import json
import runpy
import tempfile
import unittest

import numpy as np

build = runpy.run_path(str(Path(__file__).resolve().parents[1]/"tools"/"Pack-Relight.py"))["build"]


class ImportTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.folder = Path(directory.name)
        self.out = self.folder/"out"
        self.file = self.folder/"manifest.json"
        layer = {}
        for key, value in {
            "BaseColor": [.25, .36, .49, 1], "NormalWS": [0, .6, .8],
            "PositionWS": [0, 0, 2.5], "ORM": [1, .4, .12], "TeamColor": [1],
            "Emission": [1, .36, 0], "LightGroup": [4],
        }.items():
            layer[key] = key+".npy"
            np.save(self.folder/layer[key], np.tile(np.float32(value), (32, 64, 1)))
        self.frame = dict(state="normal", pose="idle", layers=[layer], sockets=[
            dict(group="grid", xyz=[1, 2, 3], radius=24, color=[1, .8, .5], gain=.75, ground=True)])
        self.config = dict(slot="generator", grid=[2, 2], angle=0, fps=60, frames=[self.frame],
                           camera=dict(elevation=52, roll=0, worldSpan=80, anchor=[31.25, 16],
                                       floorZ=2, unitsPerTile=1, maxZ=32))

    def convert(self):
        self.file.write_text(json.dumps(self.config), encoding="utf-8")
        build(self.file, self.out)

    def test_pixels(self):
        self.convert()
        for line in (self.out/"SHA256SUMS").read_text().splitlines():
            digest, name = line.split("  ")
            data = (self.out/name).read_bytes()
            self.assertEqual(digest, hashlib.sha256(data).hexdigest())
            head, lamp, raw = data.split(b"\n", 2)
            n = int(head.split()[1])
            self.assertEqual(float(head.split()[5]), 31.25*n/64)
            self.assertEqual(float(head.split()[6]), n/2)
            self.assertEqual(int(lamp.split()[0]), 9)
            a = np.frombuffer(raw, np.uint8).reshape(2*n, 2*n, 4)
            self.assertEqual(a[0, 0, 3], 0)
            self.assertEqual(a[n//2, 5].tolist(), [128, 153, 178, 255])
            self.assertEqual(a[n//2, n+5].tolist(), [128, 51, 230, 128])
            self.assertEqual(a[n+n//2, 5, 3], 0)
            self.assertEqual(a[n+n//2, n+5, 3], 4)

    def test_slots(self):
        for name, grid, pose, angle in [("yard", 4, "work-719", 0), ("barracks", 3, "queued-125", 90),
                                        ("warfactory", 4, "dispatch-203", 270)]:
            self.config.update(slot=name, grid=[grid, grid], angle=angle)
            self.frame.update(pose=pose)
            self.out = self.folder/name
            self.convert()
            self.assertEqual(len(list(self.out.rglob("*.wi7"))), 3)
            if angle:
                self.assertFalse((self.out/"relight"/name/"normal").exists())

    def test_reject(self):
        for change in (dict(fps=30), dict(grid=[4, 4]), dict(angle=90)):
            old = self.config.copy()
            self.config.update(change)
            with self.assertRaises(ValueError):
                self.convert()
            self.assertFalse(self.out.exists())
            self.config = old
        self.frame["pose"] = "rotor-120"
        with self.assertRaises(ValueError):
            self.convert()
        self.frame["pose"] = "rotor-119"
        np.save(self.folder/"LightGroup.npy", np.full((32, 64), 8))
        with self.assertRaises(ValueError):
            self.convert()
        self.assertFalse(self.out.exists())


if __name__ == "__main__":
    unittest.main()
