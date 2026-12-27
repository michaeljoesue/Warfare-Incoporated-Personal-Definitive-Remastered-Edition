"""Synthetic calibration and import checks. Never read a developer's actual profile."""
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from bank import sha
from calibration import openings, yard_release
from rig import validated_proxy
from sites import T, site_editions
from lock_r0 import file_under
from audit_masters import checked_files


class ProfileTests(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.path = Path(work.name) / "test.json"
        env = patch.dict(os.environ, WI_RELIGHT_PROFILE=str(self.path))
        env.start()
        self.addCleanup(env.stop)
        self.tag = "ConstructionYard-T71"
        self.stamp = sha(b"synthetic")
        self.table = b"synthetic table"
        glb = json.dumps({"meshes": [{}], "nodes": [
            {"mesh": 0, "name": "test", "extras": {"T07_track": "base"}}
        ]}).encode()
        self.raw = bytes(12) + len(glb).to_bytes(4, "little") + bytes(4) + glb
        self.mapping = {"sha256": self.stamp, "nodes": [
            dict(index=0, track="base", name="test", sourceMesh=5, parent=None,
                 rest=dict(translation=[0]*3, rotation=[0,0,0,1], scale=[1]*3))]}

    def save(self, **parts):
        self.path.write_text(json.dumps(dict(format=1, **parts)), encoding="utf8")

    def test_native_works_without_profile_but_wrong_proxy_does_not(self):
        self.assertIs(validated_proxy(b"synthetic", self.mapping, b"", self.tag), self.mapping)
        with self.assertRaisesRegex(ValueError, "Missing local calibration"):
            validated_proxy(self.raw, self.mapping, self.table, self.tag)

    def test_remap_is_specific_to_all_three_inputs_and_edition(self):
        self.save(yardProxy=dict(version=self.tag, previous=self.stamp, mesh=sha(self.raw),
                                 table=sha(self.table), count=1))
        good = (self.raw, self.mapping, self.table, self.tag)
        changed = validated_proxy(*good)
        self.assertEqual(changed["nodes"][0]["sourceMesh"], 0)
        self.assertEqual(self.mapping["nodes"][0]["sourceMesh"], 5)
        for i, value in enumerate((b"other", dict(self.mapping, sha256=sha(b"old")),
                                   b"other table", "ConstructionYard-T69")):
            with self.subTest(field=i), self.assertRaises(ValueError):
                validated_proxy(*good[:i], value, *good[i+1:])
        self.mapping["nodes"][0]["track"] = "fan"
        with self.assertRaisesRegex(ValueError, "correspondence"):
            validated_proxy(*good)

    def test_wrong_bank_and_ambiguous_pins_fail(self):
        self.save(yardBundles={self.tag: self.stamp})
        self.assertEqual(yard_release(self.stamp), self.tag)
        with self.assertRaises(ValueError):
            yard_release(sha(b"unknown"))
        self.save(yardBundles={self.tag: self.stamp, "ConstructionYard-T69": self.stamp})
        with self.assertRaises(ValueError):
            yard_release(self.stamp)

    def test_lanes_are_distinct_finite_and_bound_to_inventory(self):
        points = [[0,0,0], [1,2,3]]
        item = dict(inventory=self.stamp, thresholds=points, dorm=points)
        self.save(openings={"test": item})
        self.assertEqual(openings("test", self.stamp, 2), item)
        with self.assertRaises(ValueError):
            openings("test", sha(b"changed"), 2)
        for bad in ([points[0]], points[:1]*2, [[1,2],points[1]], [[0,None,1],points[1]]):
            self.save(openings={"test": dict(item, thresholds=bad)})
            with self.assertRaises(ValueError):
                openings("test", self.stamp, 2)

    def test_complete_studies_only(self):
        labels = ["ConstructionYard", "Generator", "Barracks", "WarFactory"]
        def group(versions):
            return [dict(building=n+"-"+v) for n,v in zip(labels,versions)]
        legacy = ("T71", "T69", "T65", "T34")
        current = ("T01",)*4
        for editions in (current,legacy):
            self.assertEqual(site_editions(group(editions)), editions)
        for versions in (current[:2], ("T01",)+legacy[1:], ("T02",)*4):
            with self.assertRaisesRegex(ValueError,"mixed"):
                site_editions(group(versions))
        with self.assertRaises(ValueError):
            site_editions(group(current)[::-1])

    def test_t01_explicit_pin_required_even_for_identical_inputs(self):
        version = "ConstructionYard-T01"
        item = dict(version=self.tag, previous=self.stamp, mesh=sha(self.raw),
                    table=sha(self.table), count=1)
        self.save(yardProxy=item)
        with self.assertRaises(ValueError):
            validated_proxy(self.raw, self.mapping, self.table, version)
        self.save(yardProxyT01=dict(item,version=version), yardBundles={version:self.stamp})
        self.assertEqual(yard_release(self.stamp),version)
        self.assertEqual(validated_proxy(self.raw,self.mapping,self.table,version)["nodes"][0]["sourceMesh"],0)
        with self.assertRaises(ValueError):
            validated_proxy(self.raw,self.mapping,self.table+b"x",version)
        with self.assertRaises(ValueError):
            validated_proxy(self.raw,self.mapping,self.table,self.tag)

    def test_source_boundaries(self):
        self.assertEqual(T.shape, (3,3))
        self.save()
        self.assertEqual(file_under(self.path.parent, self.path.name), self.path.resolve())
        with self.assertRaises(ValueError):
            file_under(self.path.parent, "../test.json")
        # No real backup directories are created or opened.
        with self.assertRaises(ValueError):
            list(checked_files(self.path.parent / "mock-FINAL"))
        self.assertEqual(list(checked_files(self.path.parent)), [self.path])


if __name__ == "__main__":
    unittest.main()
