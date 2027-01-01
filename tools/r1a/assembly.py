"""Bake T10's hierarchical assembly tracks, not lit frames. No preview code runs."""
import argparse
import json
from pathlib import Path
import numpy as np

from bank import Writer, Bank, require
from sites import T, glb, site_editions
from lock_r0 import file_under, review_items, review_page, decode
from audit_masters import checksums, doc, digest


def channels(model, get, name):
    clip, = (c for c in model['animations'] if c['name'] == name)
    result = {}
    for channel in clip['channels']:
        target = channel['target']
        key = target['node'], target['path']
        s = clip['samplers'][channel['sampler']]
        require(key not in result and s['interpolation'] == 'LINEAR' and
                key[1] in ('translation', 'rotation', 'scale'), 'unsupported channel')
        times = get(s['input']).ravel()
        values = get(s['output'])
        require(len(times) == len(values) == 241 and
                np.allclose(times*60, np.arange(241), rtol=0, atol=.0001) and
                np.isfinite(values).all(), 'wrong assembly clock')
        result[key] = values
    return result


def transforms(nodes, clip, index):
    node = nodes[index]
    if 'matrix' in node:
        require(not any(i == index for i, _ in clip), 'animated matrix')
        return np.array(node['matrix']).reshape(4, 4).T
    def prop(name, default):
        return clip.get((index, name), np.asarray(node.get(name, default)))
    x, y, z, w = prop('rotation', [0, 0, 0, 1]).T
    require(np.allclose(x*x+y*y+z*z+w*w, 1, atol=.0001), 'invalid joint')
    m = np.zeros((241, 4, 4))
    m[:, 0, :3] = np.stack([1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)], axis=-1)
    m[:, 1, :3] = np.stack([2*(x*y+z*w), 1-2*(z*z+x*x), 2*(y*z-x*w)], axis=-1)
    m[:, 2, :3] = np.stack([2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)], axis=-1)
    m[:, :3, :3] *= prop('scale', [1, 1, 1]).reshape(-1, 1, 3)
    m[:, :3, 3] = prop('translation', [0, 0, 0])
    m[:, 3, 3] = 1
    return m


def palette(folder, i, model, spec):
    # Use linear swatches. Unlit emitter glass has no light circuit in transit.
    source = {x['name']: x for x in spec['states']['Normal'].get('material', [])}
    if i == 3:
        ix = doc(file_under(folder, 'Master/Relight/Index.json'))
        normal, _ = glb(file_under(folder, ix['roles']['exchange.Normal']))
        for view in ix['views']:
            shell = decode(file_under(folder, view['layers']['Normal']['shell']), ix['source'])
            for k, m in enumerate(normal['materials']):
                if m['name'] in source:
                    continue
                mask = (shell['MaterialID'] == k) & (shell['Coverage'] > .5)
                if mask.any():
                    def value(key):
                        return float(np.median(shell[key][mask].astype('f')))
                    source[m['name']] = dict(rgb=[value('BaseColor.'+c) for c in 'RGB'],
                        roughness=value('ORM.G'), metallic=value('ORM.B'), paint=value('Team'))
    colors = []
    for m in model['materials']:
        name = m['name']
        if name in source:
            a = source[name]
            colors.append([*a['rgb'], a['roughness'], a['metallic'], a['paint']])
        else:
            require(i >= 2, 'unknown structural finish')
            props = m['pbrMetallicRoughness']
            rgb = props.get('baseColorFactor', [1, 1, 1])[:3]
            if i == 3 and min(rgb) > .98:
                rgb = [.19, .20, .21]
            colors.append([*rgb, .55, .35, float(name in ('blue', 'CrownBand_blue'))])
    return np.clip(np.array(colors, '<f4'), 0, 1)


def simplify(points, normals, triangles, unit):
    # Quantize within a single primitive. Never join separate moving parts or
    # colours. Keep crease normals and reject triangles collapsed by the weld.
    cell = np.rint(points/unit).astype(np.int64)
    key = cell[:, 0]*65536**2 + cell[:, 1]*65536 + cell[:, 2]
    hard = np.rint(normals*1.4).astype(np.int64)
    key = key*64 + hard[:, 0]*16 + hard[:, 1]*4 + hard[:, 2]
    _, keep, remap = np.unique(key, return_index=True, return_inverse=True)
    faces = remap.ravel()[triangles]
    a, b, c = faces.T
    return points[keep], normals[keep], faces[(a != b) & (a != c) & (b != c)]


def export(folder, record, i, out):
    integration = doc(file_under(folder, 'Master/Relight/Integration.json'))['assembly']
    spec = doc(file_under(folder, integration['table']))
    rule = doc(file_under(folder, integration['ruleFile']))
    require(rule['durationTicks'] == 50 and rule['durationSeconds'] == spec['durationSeconds'] == 4 and
            rule['during']['damageable'] and not rule['during']['power'] and
            len(spec['poses']) == integration['poses'] == 241 and
            integration['order'] == {'build.Normal':'forward', 'sell.Normal':'reverse'}, 'transition contract')
    model, get = glb(file_under(folder, integration['geometry']))
    build, sale = [channels(model, get, name) for name in ('Build', 'Sell')]
    require(build.keys() == sale.keys(), 'different channels')
    for key, up in build.items():
        down = sale[key][::-1]
        same = np.max(abs(up-down), axis=1)
        if key[1] == 'rotation':
            same = np.minimum(same, np.max(abs(up+down), axis=1))
        require(same.max() < .0002, ('asymmetric clips', key, same.max()))
    nodes = model['nodes']
    colors = palette(folder, i, model, spec)
    groups, tracks, verts, norms, owners, indices, materials = set(), {}, [], [], [], [], []
    offset = 0
    camera = doc(folder/'Master/Relight/Index.json')['views'][0]['blenderToSourcePixel']
    scale = np.linalg.norm(camera[0][:3])
    seen = set()
    for parent, node in enumerate(nodes):
        if 'children' not in node:
            continue
        groups.add(node.get('extras', {}).get('track', node['name']))
        motion = transforms(nodes, build, parent)
        for child in node['children']:
            require(child not in seen, 'duplicate binding')
            seen.add(child)
            pose = motion @ transforms(nodes, build, child)
            # Convert glTF Y-up to the game's Blender basis once. Parent and
            # child tracks include retracting supports and articulated cables.
            time = (T @ pose[:, :3, :]).astype('<f4')
            require(np.isfinite(time).all(), 'invalid motion')
            track = tracks.setdefault(time.tobytes(), len(tracks))
            for part in model['meshes'][nodes[child]['mesh']]['primitives']:
                require(part.get('mode', 4) == 4, 'triangle mesh')
                p, n = [get(part['attributes'][k]) for k in ('POSITION', 'NORMAL')]
                f = (get(part['indices']) if 'indices' in part else np.arange(len(p))).reshape(-1, 3)
                require(p.shape == n.shape and f.max() < len(p) and np.isfinite(p).all()
                        and np.isfinite(n).all(), 'invalid primitive')
                size = np.linalg.norm(time[:, :, :3], axis=1).max()
                p, n, f = simplify(p, n, f, 2.1/(scale*max(size, .001)))
                if not len(f):
                    continue
                verts.append(p); norms.append(n)
                indices.append(f+offset)
                owners.append(np.full(len(p), track, '<u2'))
                materials.append(np.full(len(f), part['material'], '<u2'))
                offset += len(p)
    require(len(seen) == sum('mesh' in n for n in nodes) and
            groups == {s for k, s in enumerate(spec['groups']) if k not in spec.get('reservedSlots', [])},
            'unbound assembly parts')
    dst = out/f'assembly-{i}'
    dst.mkdir()
    with Writer(dst) as bank:
        for k, arrays, dtype in [('xyz', verts, '<f4'), ('normal', norms, '<f4'), ('track', owners, '<u2'),
                                  ('tri', indices, '<u4'), ('finish', materials, '<u2')]:
            bank.put(k, np.concatenate(arrays).astype(dtype))
        bank.put('palette', colors)
        bank.put('poses', np.stack([np.frombuffer(k, '<f4').reshape(241, 3, 4) for k in tracks], 1))
        bank.finish(dict(asset=folder.name, identity=record['inventory'], groups=len(groups), tracks=len(tracks)))
    path = dst/'yard.r1a'
    with Bank(path) as check:
        for name in check.arrays:
            check.get(name)
    print(folder.name, len(groups), len(tracks), offset, sum(map(len, indices)), path.stat().st_size, digest(path), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('root', 'lock', 'output'):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    root = args.root.resolve()
    lock = doc(args.lock)
    versions = site_editions(lock['buildings'])
    page = review_page(root, versions)
    require(versions == ('T10',)*4 and digest(page) == lock['reviewSha256'], 'wrong assembly edition')
    dest = args.output.resolve()
    require(not dest.is_relative_to(root) and not dest.exists(), 'new output outside masters required')
    dest.mkdir()
    for i, (item, record) in enumerate(zip(review_items(root, page, versions), lock['buildings'], strict=True)):
        base = root/item['path']
        manifest = file_under(base, 'SHA256SUMS.txt' if i == 3 else 'Master/SHA256SUMS.txt')
        require(not record['issues'] and base.name == record['building'] and
                digest(manifest) == record['inventory'] and checksums(base) == record['verifiedFiles'],
                'changed source')
        export(base, record, i, dest)


if __name__ == '__main__':
    main()
