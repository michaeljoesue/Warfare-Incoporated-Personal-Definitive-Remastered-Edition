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

    def test_source_mapping_keeps_artist_indices_and_rejects_crossed_states(self):
        from reissue import corrected
        states = ('Normal', 'Damaged', 'Ruin')
        prior = dict(states={s: dict(path=s, sha256='old', nodes=[dict(sourceMesh=8)]) for s in states})
        updated = dict(states={s: dict(path=s, sha256=s, nodes=[dict(proxyMesh=1)]) for s in states})
        out = corrected(prior, updated)
        self.assertEqual(out['states']['Normal']['nodes'], [dict(sourceMesh=8)])
        self.assertEqual(out['states']['Damaged']['sha256'], 'Damaged')
        self.assertEqual(prior['states']['Normal']['sha256'], 'old')
        updated['states']['Damaged']['path'] = 'Normal'
        with self.assertRaises(ValueError):
            corrected(prior, updated)

    def test_final_export_mapping_is_independent_of_source_mesh(self):
        import struct
        from proxy_table import reconcile
        node = dict(name="blade", mesh=0, extras={"T07_track": "fans"})
        target = dict(node=0, path="rotation")
        sample = dict(input=0, output=1)
        clip = dict(name="turn", channels=[dict(target=target, sampler=0)], samplers=[sample])
        times = dict(count=61, min=[0], max=[1])
        glb = dict(nodes=[node], meshes=[{}], scene=0, scenes=[dict(nodes=[0])],
                   animations=[clip], accessors=[times, dict(count=61)])
        data = json.dumps(glb).encode()
        raw = struct.pack("<4sIII4s", b"glTF", 2, 20+len(data), len(data), b"JSON")+data
        spec = dict(self.mapping["nodes"][0], name="blade", track="fans", pivotLocal=[0]*3)
        timing = dict(clip="turn", clock="age", fps=60, sourceTicks=list(range(61)), targets=[0])
        rec = dict(self.mapping, nodes=[spec], clips=[timing])
        built = reconcile(rec, raw, sha(raw))
        self.assertEqual(built["nodes"][0]["proxyMesh"], 0)
        self.assertEqual(built["nodes"][0]["sourceMesh"], 5)
        self.assertEqual(built["sha256"], sha(raw))
        self.assertNotIn("proxyMesh", spec)
        with self.assertRaises(ValueError):
            reconcile(rec, raw, self.stamp)
        for part, key, value in ((spec, "parent", 0), (spec, "track", "work"),
                                 (spec, "name", "other"), (spec, "pivotLocal", [1, 0, 0]),
                                 (spec, "index", 1), (timing, "targets", []),
                                 (timing, "clock", "work"), (timing, "sourceTicks", [0, 1])):
            with self.subTest(key=key), patch.dict(part, {key: value}), self.assertRaises(ValueError):
                reconcile(rec, raw, sha(raw))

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

    def test_detached_finish(self):
        import numpy as np
        from integration import fallen_access
        names = ['Access / '+key for key in ('Seal', 'Enamel', 'Upper', 'Lower')]
        names += ['Fallen '+name for name in names[1:]]
        palette = [dict(name=name, id=i, rgb=[1,0,0], paint=0,
                        roughness=.6 if i>=4 else .2, metallic=.3 if i>=4 else .5)
                   for i,name in enumerate(names)]
        model = dict(objects=[dict(id=9,name='Heavy | Dislodged enamel',materials=[0,4,5,6])],
                     materials=palette)
        shell = dict(ObjectID=np.array([9,9,9,9,7,9]), MaterialID=np.array([1,2,3,0,2,3]),
                     Coverage=np.array([1,1,1,1,1,0]), Metalness=np.full(6,.5),
                     Roughness=np.array([.2,.21,.19,.2,.2,.2]))
        fallen_access(shell,model)
        np.testing.assert_allclose(shell['Metalness'],[.3,.3,.3,.5,.5,.5],atol=1e-6)
        np.testing.assert_allclose(shell['Roughness'],[.6,.61,.59,.2,.2,.2],atol=1e-6)
        shell['MaterialID'][0] = 8
        with self.assertRaisesRegex(ValueError,'unexpected fallen door shell'):
            fallen_access(shell,model)

    def test_complete_studies_only(self):
        labels = ["ConstructionYard", "Generator", "Barracks", "WarFactory"]
        def group(versions):
            return [dict(building=n+"-"+v) for n,v in zip(labels,versions)]
        legacy = ("T71", "T69", "T65", "T34")
        current = ("T01",)*4
        for editions in (current,legacy,("T04",)*4,("T06",)*4,("T10",)*4):
            self.assertEqual(site_editions(group(editions)), editions)
        for versions in (current[:2], ("T04",)+current[1:], ("T01",)+legacy[1:], ("T06",)*3+("T04",), ("T10",)*3+("T06",), ("T02",)*4):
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


class TransferChecks(unittest.TestCase):
    def test_first_bounce_and_glass_are_not_paint(self):
        from integration import glass
        props = dict(roughnessFactor=.25,metallicFactor=.02)
        self.assertEqual(glass(dict(name="a.DoorPane.b",pbrMetallicRoughness=props)), (.25,.02))
        self.assertEqual(glass(dict(name="a.Handle.b",pbrMetallicRoughness={})), (.52,.38))

    def test_debris_is_not_a_single_fallback_at_the_origin(self):
        from integration import destruction
        view=dict(source=64,anchor=[32,32],blenderToSourcePixel=[[2,0,0,32],[0,2,0,32]])
        sample=dict(space="Blender XYZ", destructionTrigger="destroyed once",
                    destruction=[[x,0,1,.5] for x in range(4)])
        items=destruction(sample,view,32)
        self.assertEqual([i["point"][0] for i in items],[0,1,2,3])
        self.assertTrue(all(i["kind"]==6 for i in items))
        sample["destruction"][0]=sample["destruction"][1]
        with self.assertRaises(ValueError):
            destruction(sample,view,32)


if __name__ == "__main__":
    unittest.main()
