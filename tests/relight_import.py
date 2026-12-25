"""Synthetic importer checks. No rendered artwork or game library needed."""
from pathlib import Path
import hashlib
import io
import json
from PIL import Image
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

    def test_rigid_motion(self):
        import sys
        sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"tools"))
        self.addCleanup(sys.path.pop, 0)
        from RigidMotion import sample, Clip
        t = np.array([0., 1.])
        q = np.array([[0., 0., 0., 1.], [0., 0., 1., 0.]])
        np.testing.assert_allclose(sample(t, q, np.array([-.2, .5, 1.2]), True),
                                   [q[0], [0, 0, 2**-.5, 2**-.5], q[1]], atol=1e-6)
        np.testing.assert_allclose(sample(t, np.array([q[0], -q[0]]), np.array([.5]), True), [q[0]])
        for bad in ([0., 0.], [1., 0.], [1., np.nan]):
            with self.assertRaises(ValueError):
                sample(np.array(bad), q, t, True)
        doc = {"nodes": [{"children": [1], "translation": [1, 0, 0]}, {"mesh": 0, "translation": [1, 0, 0]}],
               "scenes": [{"nodes": [0]}], "meshes": [{"primitives": [{"attributes": {"POSITION": 2}}]}]}
        arc = {"channels": [{"target": {"node": 0, "path": "rotation"}, "sampler": 0}],
               "samplers": [{"input": 0, "output": 1}]}
        clip = Clip(doc, lambda i, *args: [t, q, np.eye(3)][i], arc, {"idle": 0, "mid": 30, "end": 60}, 60)
        self.assertEqual(clip.moving, {1})
        np.testing.assert_allclose(clip.matrices[:, 0, :3, 3], [[2, 0, 0], [1, 1, 0], [0, 0, 0]], atol=1e-6)

    def test_space(self):
        import struct
        space = runpy.run_path(str(Path(__file__).resolve().parents[1]/"tools"/"StructureSpace.py"))
        # A nested, translated apron and a low body. The suspended piece at
        # Z=24 projects into a lane but is above the 18 px body probe.
        def square(r, h):
            return np.float32([[-r,h,-r],[r,h,-r],[r,h,r],[-r,h,-r],[r,h,r],[-r,h,r]])
        mesh = np.concatenate((square(31, 0), square(28, 1), square(35, 24))).tobytes()
        nodes = [dict(children=[1,2], translation=[1,0,0]),
                 dict(mesh=0, extras=dict(T07_layer="apron")), dict(mesh=1)]
        model = dict(scenes=[dict(nodes=[0])], nodes=nodes,
                     meshes=[dict(primitives=[dict(attributes=dict(POSITION=i))]) for i in (0,1)],
                     bufferViews=[dict(buffer=0, byteLength=len(mesh))],
                     accessors=[dict(bufferView=0, byteOffset=k*72, componentType=5126,
                                     type="VEC3", count=n) for k,n in [(0,6),(1,12)]])
        desc = json.dumps(model).encode()
        desc += b" "*(-len(desc)%4)
        glb = struct.pack("<4s4I", b"glTF", 2, len(desc)+len(mesh)+28, len(desc), 0x4e4f534a)
        path = self.folder/"Model3D"/"Occlusion"
        path.mkdir(parents=True)
        (path/"Normal.glb").write_bytes(glb+desc+struct.pack("<I4s",len(mesh),b"BIN\0")+mesh)
        angles = []
        for angle in (0,90,180,270):
            cam = dict(self.config["camera"], floorZ=0, unitsPerTile=32)
            manifest = self.folder/"T07"/str(angle)/"manifest.json"
            manifest.parent.mkdir(parents=True)
            manifest.write_text(json.dumps(dict(self.config, angle=angle, camera=cam)))
            angles.append(dict(degrees=angle, camera=dict(matrix=np.eye(4).tolist()),
                               bodyAnchor=cam["anchor"], worldSpan=80))
        (self.folder/"Placement.json").write_text(json.dumps(dict(angles=angles)))
        profiles = space["measure"](self.folder)
        cases = list(space["compare"](profiles, profiles))
        self.assertEqual(len(cases), 192)
        self.assertEqual(cases[0]["crossSection"], dict(pad=2, base=8, body=8, roof=-6))
        self.assertEqual(cases[1]["t03Width"], 32)
        self.assertEqual(cases[1]["tooNarrowForRadii"], [])
        self.assertEqual(cases[0]["tooNarrowForRadii"], [6,8,9,10])
        self.assertEqual(len(space["foundation"](manifest, dict(self.config, angle=270, camera=cam))), 4)

    def test_environment(self):
        self.config.update(foundation=[[-10,-12],[10,-12],[0,10]],
                           emitters=[dict(type="vent", xyz=[1,2,3], direction=[0,0,.8])])
        self.convert()
        raw = (self.out/"relight/generator/normal/idle-0.wi7").read_bytes()
        self.assertIn(b"SITE 3 1\n", raw)
        self.assertIn(b"1 1.0 2.0 3.0 0.0 0.0 1.0 1.0\n", raw)

    def test_bad_environment(self):
        for data in (dict(foundation=[[0,0],[1,1],[2,2]]),
                     dict(emitters=[dict(type="vent", xyz=[1,2,3], direction=[0,0,0])]),
                     dict(emitters=[dict(type="vent", xyz=[1,2,float("nan")])]),
                     dict(emitters=[dict(type="fog", xyz=[1,2,3])]),
                     dict(format="WI7A", foundation=[[0,0],[10,10],[10,0]])):
            with self.subTest(data=data), self.assertRaises(ValueError):
                self.config = {**self.config, "emitters":[], "foundation":[], **data}
                self.convert()
            self.assertFalse(self.out.exists())

    def test_pixels(self):
        self.config.update(format="WI7A")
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
        for name, grid, pose, angle in [("generator", 2, "rotor-119", 90), ("yard", 4, "work-719", 180), ("barracks", 3, "queued-125", 90),
                                        ("warfactory", 4, "dispatch-203", 270)]:
            self.config.update(slot=name, grid=[grid, grid], angle=angle)
            self.frame.update(pose=pose)
            self.out = self.folder/name
            self.convert()
            self.assertEqual(len(list(self.out.rglob("*.wi7"))), 3)
            if angle:
                self.assertFalse((self.out/"relight"/name/"normal").exists())

    def test_compressed_and_shared(self):
        self.config.update(slot="yard", grid=[4, 4], angle=270)
        self.config["frames"].append(dict(self.frame, pose="work-0"))
        self.convert()
        base = self.out/"relight/yard/angle-270/normal"
        compact = sum(p.stat().st_size for p in base.rglob("*.wi7"))
        self.assertLess(compact, 1024*1024)
        self.config.update(format="WI7A")
        self.out = self.folder/"classic"
        self.convert()
        for i in range(3):
            name = f"idle-{i}.wi7"
            self.assertEqual((base/f"work-0-{i}.wi7").read_text().strip(), f"WI7R idle-{i}")
            head, lamp, png = (base/name).read_bytes().split(b"\n", 2)
            self.assertEqual(head.split()[0], b"WI7B")
            self.assertEqual(int(lamp.split()[0]), 33)
            classic = (self.out/"relight/yard/angle-270/normal"/name).read_bytes()
            with Image.open(io.BytesIO(png)) as img:
                self.assertEqual(img.tobytes(), classic.split(b"\n", 2)[2])
        print("T07.1 synthetic static yard + repeated pose (bytes)", compact)

    def test_parts_and_lamps(self):
        np.save(self.folder/"LightGroup.npy", np.full((32, 64), 8))
        self.config.update(angle=180, circuits=[dict(name="rear", trigger="entrance",
                           angles=[90, 180, 270], states=["damaged"], curve=[1, .5])])
        self.frame["state"] = "damaged"
        self.frame["sockets"][0]["group"] = "rear"
        self.config["parts"] = [
            dict(name="fan", clock="age", fps=30, count=2,
                 frames=[dict(self.frame, pose=f"frame-{i}") for i in range(2)]),
            dict(name="grille", plane="front", frames=[self.frame])]
        self.convert()
        path = self.out/"relight/generator/angle-180/damaged"
        raw = (path/"idle-0.wi7").read_bytes().split(b"\n", 5)
        self.assertEqual(raw[0].split()[-2:], [b"1", b"2"])
        self.assertEqual(raw[1].split()[0], b"8")  # entrance never spills onto ground
        self.assertTrue(raw[2].startswith(b"3 0 2 "))
        self.assertEqual(raw[3], b"fan 0 1 30 2 0")
        self.assertEqual(raw[4], b"grille 1 0 60 1 0")
        self.assertTrue((path/"parts/fan/frame-1-0.wi7").is_file())
        self.assertTrue((path/"parts/grille/idle-2.wi7").is_file())

    def test_threshold_and_socket_override(self):
        self.config.update(slot="barracks", grid=[3, 3], thresholds={"near": [32, 20], "far": [21, 31]})
        self.config["fixtures"] = [dict(self.frame["sockets"][0], id="door")]
        self.frame["sockets"] = [dict(id="door", xyz=[4, 5, 6])]
        self.convert()
        file = self.out/"relight/barracks/normal/idle-1.wi7"
        header, socket, exit_points, _ = file.read_bytes().split(b"\n", 3)
        self.assertEqual(header.split()[8], b"1")
        self.assertEqual([float(v) for v in socket.split()[1:4]], [4, 5, 6])
        self.assertEqual(exit_points.split()[:2], [b"EXIT", b"2"])
        self.assertEqual([float(v) for v in exit_points.split()[2:]], [32, 20, 21, 31])

    def test_invalid_extensions(self):
        for change in (dict(thresholds={"near": [0, 0]}), dict(circuits=[dict(name="grid")]),
                       dict(circuits=[dict(name="test", period=0)]),
                       dict(parts=[dict(name="../x", frames=[self.frame])]),
                       dict(parts=[dict(name="fan", clock="age", count=2,
                                        frames=[dict(self.frame, pose="frame-0")])])):
            old = self.config.copy()
            self.config.update(change)
            with self.assertRaises(ValueError):
                self.convert()
            self.assertFalse(self.out.exists())
            self.config = old

    def test_reject(self):
        for change in (dict(fps=30), dict(grid=[4, 4]), dict(angle=45)):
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
