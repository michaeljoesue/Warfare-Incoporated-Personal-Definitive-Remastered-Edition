"""Synthetic controls. No private files, EXR reader, engine build or game launch."""
import json
from pathlib import Path
import tempfile
import unittest
import zipfile

import numpy as np

from bank import Bank, Writer
from layers import area, representative, unassociate
from rig import relative


class Filters(unittest.TestCase):
    def test_fractional_footprints(self):
        rng = np.random.default_rng(7367)
        src = rng.random((19, 19), dtype="f")
        for n in (3, 11, 19, 26):
            # Independent integer grid integration for a common subpixel grid.
            exact = src.repeat(n, 0).repeat(n, 1).reshape(n, 19, n, 19).mean((1,3))
            np.testing.assert_allclose(area(src, n), exact, rtol=1e-5)
            self.assertLess(abs(area(src,n).mean(dtype="d")-src.mean(dtype="d")), 1e-6)

    def test_not_nearest(self):
        src = np.zeros((45,45), dtype="f")
        src[5, 5] = 8
        for size in (8,16,32):
            averaged = area(src, size)
            self.assertAlmostEqual(float(averaged.sum())*(45/size)**2, 8, places=5)
        self.assertEqual(float(src[2::5,2::5].max()), 0)

    def test_no_dark_halo_and_real_id(self):
        alpha = np.zeros((11,11), dtype="f")
        alpha[2:6,2:6] = 1
        alpha[-1,-1] = 1
        for size in (3, 8, 16):
            w = area(alpha,size)
            value = unassociate(area(alpha*.8, size), w)
            np.testing.assert_allclose(value[w>0], .8, atol=1e-6)
            self.assertTrue(np.all(alpha.take(representative(alpha,size))[w>0]>0))

    def test_site_is_already_projected(self):
        view = dict(unitsPerSourcePixel=.25, siteOrigin=[.5,.5], source=512, siteSpan=64,
                    anchor=[222,260])
        self.assertEqual(relative(view,[3,5,7]), [14.5,9.,14.])


class Archive(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name)
        self.pixels = np.zeros((12,15),'<f2')
        self.pixels[3:5,6:8] = 1.5
        self.pack(self.path, "a")

    def pack(self, path, key):
        with Writer(path) as bank:
            for name in ("one","two"):
                bank.put(name, self.pixels, sparse=True)
            bank.put("black", self.pixels*0, sparse=True)
            bank.put("ref", self.pixels, sparse=True, reference=True)
            bank.finish(dict(asset="test", identity=key))

    def test_roundtrip_dedup_and_zero(self):
        with Bank(self.path/"yard.r1a") as bank:
            self.assertEqual(len(bank.file.namelist()),2)
            self.assertFalse(bank.get("black").any())
            np.testing.assert_array_equal(bank.get("two"),self.pixels)
            self.assertEqual(bank.arrays["two"]["box"],[6,3,8,5])

    def test_cross_version(self):
        other = self.path/"other"
        other.mkdir()
        self.pack(other,"b")
        with Bank(self.path/"yard.r1a") as bank, self.assertRaisesRegex(ValueError, "mixed"):
            Bank(other/"reference.r1a", yard=bank)

    def test_bad_bytes_with_good_crc(self):
        dst = self.path/"wrong.r1a"
        with zipfile.ZipFile(self.path/"yard.r1a") as src, zipfile.ZipFile(dst, "w") as out:
            for key in src.namelist():
                chunk = src.read(key)
                out.writestr(key,chunk if key == "index.json" else bytes(len(chunk)))
        with Bank(dst) as bank, self.assertRaises(ValueError):
            bank.get("one")

    def test_bad_crop(self):
        dst = self.path/"outside.r1a"
        with zipfile.ZipFile(self.path/"yard.r1a") as src, zipfile.ZipFile(dst, "w") as out:
            for key in src.namelist():
                chunk = src.read(key)
                if key == "index.json":
                    idx = json.loads(chunk)
                    idx["arrays"]["two"]["box"] = [-1,1,1,3]
                    chunk = json.dumps(idx).encode()
                out.writestr(key,chunk)
        with self.assertRaises(ValueError):
            Bank(dst)


if __name__ == "__main__":
    unittest.main()
