"""Small negative controls for the offline R0 tools. No private data required."""
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
from check_r0 import check_order
from lock_r0 import select, placement, audit


class RefreshTests(unittest.TestCase):
    def test_rounding_only_in_mixed_log(self):
        row = dict(median_ms="4.17", p95_ms="5.61", p99_ms="6.043", max_ms="6.04")
        check_order(row, 'CAST/3')
        with self.assertRaises(ValueError):
            check_order(row, 'STAGGERED/150')
        for value in ("6.046", "6.05", "NaN", "0"):
            with self.assertRaises(ValueError):
                check_order(dict(row, p99_ms=value), 'CAST/3')

    def test_standalone_field_review(self):
        import tempfile
        from lock_r0 import review_page, review_items
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp).resolve()
            versions = ('T06',)*4
            page = root/'ACME-T06-Review.html'
            page.write_text('review')
            manifest = root/'structure-docs/data/preview-T06.json'
            manifest.parent.mkdir(parents=True)
            info = dict(edition='T06', reviewSha256=audit.digest(page), northUp=True,
                        directions={'Noon':[1,2,3]}, paths=[], master=[])
            for i,(label,slot,*_) in enumerate(audit.SLOTS):
                name = label+'-T06'
                path = slot+'/'+name
                base = root/path/'Master'
                base.mkdir(parents=True)
                inv = (base.parent if i == 3 else base)/'SHA256SUMS.txt'
                inv.write_text('inventory')
                info['paths'].append(path)
                info['master'].append(dict(name=name, sha=audit.digest(inv), items=1))
                (base/'Placement.json').write_text(json.dumps(dict(version=name)))
                field = dict(northUp=True, eastRight=True, directions=info['directions'],
                             plateFolders=['Site','Cycles','Site','Cycles'])
                (base/'Lighting.json').write_text(json.dumps(dict(terrainPreview=field)))
            manifest.write_text(json.dumps(info))
            self.assertEqual(review_page(root,versions),page)
            self.assertEqual(len(review_items(root,page,versions)),4)
            with self.assertRaisesRegex(ValueError,'wrong review edition'):
                review_page(root,versions,'ACME-4-Review.html')
            inv.write_text('changed')
            with self.assertRaisesRegex(ValueError,'inventory'):
                review_items(root,page,versions)
            page.write_text('switched')
            with self.assertRaisesRegex(ValueError,'review changed'):
                review_items(root,page,versions)

    def test_entry_must_match_all_versions(self):
        data = [dict(ver="T1", path=f"{slot[1]}/{slot[0]}-T1") for slot in audit.SLOTS]
        def validate():
            return select("const data=" + json.dumps(data), ["T1"]*4)
        self.assertEqual(validate(), data)
        data[2]["path"] += "-final"
        with self.assertRaises(ValueError):
            validate()
        data.pop()
        with self.assertRaises(ValueError):
            validate()

    def test_rotated_lane_and_pivot(self):
        plan = dict(source=[64]*2, body=[4]*2, grid=32,
                    angles=[dict(degrees=d) for d in audit.DIRECTIONS])
        spec = dict(plan, version="mock", zoomSizes=[256,512,1024],
                    angles=[dict(a, worldSpan=128, bodyAnchor=[32,32], external=[[4,4]],
                                 landing=[dict(cell=[4,4])]) for a in plan['angles']])
        views = [dict(degrees=d, unitsPerSourcePixel=2, anchor=[32,32], reserved=[[4,4]],
                      lanes=[dict(cell=[4,4])], clearance=[], layers=dict.fromkeys(audit.STATES))
                 for d in audit.DIRECTIONS]
        idx = dict(asset="mock", body=[4]*2, phaseOrigin=0, kind="orthographic", pitch=52,
                   source=64, tickHz=60, lod=spec['zoomSizes'], views=views)
        placement(dict(plan=plan), spec, idx)
        for bad in (dict(lanes=[]), dict(anchor=[32.5,32]), dict(clearance=[[3,4]])):
            with self.assertRaises(ValueError):
                placement(dict(plan=plan), spec, dict(idx, views=views[:3]+[dict(views[3], **bad)]))


if __name__ == '__main__':
    unittest.main()
