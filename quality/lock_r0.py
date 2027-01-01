"""Read the selected R0 sources. Emit a reproducible JSON snapshot, never an art approval.
Requires audit_masters dependencies and OpenEXR 3.3. Run against a private copy or live root.
"""
import argparse
import json
import re
from pathlib import Path

import numpy as np
from PIL import Image

import audit_masters as audit


def require(ok, where):
    if not ok:
        raise ValueError(str(where))


def select(page, versions):
    active = json.JSONDecoder().raw_decode(page.split("const data=", 1)[1])[0]
    require(len(active) == len(versions) == len(audit.SLOTS), 'incomplete review')
    for slot, version, item in zip(audit.SLOTS, versions, active):
        require(re.fullmatch(r'T[0-9]+', version) and item['ver'] == version
                and item['path'] == f'{slot[1]}/{slot[0]}-{version}', 'edition mismatch ' + slot[0])
    return active


def file_under(base, relative):
    p = base / relative
    require(not Path(relative).is_absolute() and '..' not in p.parts and
            not any(t.lower().endswith('-final') for t in p.parts) and
            p.resolve() == p and p.is_file(), relative)
    return p


def decode(path, size):
    try:
        import OpenEXR
    except ModuleNotFoundError as exc:
        raise RuntimeError("Install OpenEXR 3.3 for EXR decoding. See docs/relight-tools.md") from exc
    with OpenEXR.File(str(path), separate_channels=True) as image:
        planes = {k: v.pixels for k, v in image.channels().items()}
    for key, channel in planes.items():
        require(channel.shape == (size, size) and np.isfinite(channel).all(), (path, key))
    return planes


def placement(item, spec, idx):
    plan = item['plan']
    require(idx['asset'] == spec['version'] and idx['phaseOrigin'] == 0 and
            idx['kind'] == 'orthographic' and idx['pitch'] == 52 and idx['tickHz'] == 60, 'identity or clock')
    require(idx['lod'] == spec['zoomSizes'] and idx['body'] == spec['body'] and
            [idx['source']] * 2 == spec['source'], 'grid or LOD')
    require(all(plan[k] == spec[k] for k in ('source', 'body', 'grid')), 'review body')
    for a, ref, view, page in zip(audit.DIRECTIONS, spec['angles'], idx['views'], plan['angles'], strict=True):
        require(all(ref.get(k) == val for k, val in page.items()), ('review placement', a))
        require(view['degrees'] == ref['degrees'] == a and view['anchor'] == ref['bodyAnchor']
                and abs(view['unitsPerSourcePixel'] * idx['source'] - ref['worldSpan']) < 1e-5, ('pivot', a))
        for key, name in [('reserved', 'external'), ('lanes', 'landing'), ('clearance', 'clearance')]:
            require(view[key] == ref.get(name, []), ('exit', a, name))
        require(set(view['layers']) == set(audit.STATES), ('damage', a))


def layers(folder, idx):
    coverage = {}
    for view in idx['views']:
        for state, row in view['layers'].items():
            shell = decode(file_under(folder, row['shell']), idx['source'])
            mask = shell['Coverage']
            if 'position' in row:
                pos = decode(file_under(folder, row['position']), idx['source'])
                require(np.array_equal(pos['Coverage'], mask), row['position'])
                shell.update(pos)
            require(set(shell) == set(idx['samples'][state]), row['shell'])
            require(mask.min() >= 0 and mask.max() <= 1, row['shell'])
            count = int(np.count_nonzero(mask))
            require(count == row['covered'] and count > 0, ('coverage', row['shell']))
            with Image.open(file_under(folder, row['blocker'])) as image:
                require(np.array_equal(np.asarray(image) > 0, mask > 0), row['blocker'])
            coverage[f"{view['degrees']}/{state}"] = count
            del shell
    return coverage


def light_tests(folder, size):
    base = folder / 'Master/Relight/R1'
    samples = audit.doc(base / 'Index.json')
    declared = {(r['hour'], r['tick'], r['light']): r for r in samples}
    require(len(samples) == len(declared) == 18, 'duplicate/missing R1 light sample')
    data = []
    keys = {kind + '.' + c for kind in ('Surface', 'Lens', 'Glow', 'Floor', 'Ground') for c in 'RGB'}
    for hour, label in [(1, 'Noon'), (3, 'Night')]:
        for tick in (367, 394, 447):
            path = base / label / str(tick)
            off = decode(path / 'Off.exr', size)
            require(set(off) == {'Coverage', 'Combined.R', 'Combined.G', 'Combined.B'}
                    and off['Coverage'].any(), ('Off', tick))
            for light in (['Entrance', 'Weld'] if hour == 1 else ['Beacon', 'Entrance', 'Task', 'Weld']):
                part = decode(path / (light + '.exr'), size)
                require(set(part) == keys, ('planes', label, tick, light))
                peak = float(max(channel.max() for channel in part.values()))
                require(peak > 0 and declared[hour, tick, light]['maximum'] > 0, ('empty', label, tick, light))
                data.append([label, tick, light, peak])
                del part
    return data


def review_page(root, versions, override=None):
    name = 'ACME-T06-Review.html' if tuple(versions) == ('T06',)*4 else 'ACME-4-Review.html'
    if tuple(versions) == ('T10',)*4:
        name = 'ACME-T10-Review.html'
    if override is not None:
        require(override == name or (tuple(versions) == ('T01',)*4 and
                                     override == 'ACME-4-Review-T01.html'), 'wrong review edition')
        name = override
    return file_under(root, name)


def review_items(root, page, versions):
    if tuple(versions) == ('T10',)*4:
        info = audit.doc(file_under(root, 'structure-docs/data/review-T10.json'))
        require(info['edition'] == 'T10' and info['overview'] == page.name and
                info['overviewSha256'] == audit.digest(page), 'wrong T10 review')
        items = []
        for slot, b in zip(audit.SLOTS, info['assets'], strict=True):
            name = slot[0] + '-T10'
            path = slot[1] + '/' + name
            require(b['root'] == path and b['asset'] == name and b['review'] == path + '/Review.html',
                    'wrong T10 selection')
            inv = path + ('/' if slot[0] == 'WarFactory' else '/Master/') + 'SHA256SUMS.txt'
            require(b['manifest'] == inv and audit.digest(file_under(root, inv)) == b['manifestSha256'],
                    'wrong T10 inventory')
            plan = audit.doc(file_under(root/path, 'Master/Placement.json'))
            field = audit.doc(file_under(root/path, 'Master/Lighting.json'))['terrainPreview']
            require(plan['version'] == name and field['northUp'] and field['eastRight'] and
                    field['plateFolders'] == ['Cycles']*4, 'wrong T10 placement or lighting')
            items.append(dict(ver='T10', path=path, plan=plan))
        return items
    if tuple(versions) != ('T06',)*4:
        return select(audit.read(page), versions)
    # This review constructs its cards in the browser. Read its signed-off
    # companion data and per-site plans, without executing any page scripts.
    info = audit.doc(file_under(root, 'structure-docs/data/preview-T06.json'))
    require(info['edition'] == 'T06' and info['reviewSha256'] == audit.digest(page),
            'T06 review changed')
    items = []
    for slot, path, entry in zip(audit.SLOTS, info['paths'], info['master'], strict=True):
        name = slot[0] + '-T06'
        require(path == slot[1]+'/'+name and entry['name'] == name, 'wrong T06 selection')
        folder = root/path
        inv = file_under(folder, 'SHA256SUMS.txt' if slot[0] == 'WarFactory' else 'Master/SHA256SUMS.txt')
        require(audit.digest(inv) == entry['sha'] and len(audit.read(inv).splitlines()) == entry['items'],
                'wrong T06 inventory')
        plan = audit.doc(file_under(folder, 'Master/Placement.json'))
        require(plan['version'] == name, 'wrong T06 placement')
        field = audit.doc(file_under(folder, 'Master/Lighting.json'))['terrainPreview']
        require(info['northUp'] and field['northUp'] and field['eastRight'] and
                field['directions'] == info['directions'] and
                field['plateFolders'] == ['Site', 'Cycles', 'Site', 'Cycles'], 'wrong field lighting')
        items.append(dict(ver='T06', path=path, plan=plan))
    return items


def capture(root, versions):
    root = root.resolve()
    page = review_page(root, versions)
    live = review_items(root, page, versions)
    evidence = {'reviewSha256': audit.digest(page), 'buildings': []}
    for slot, version, item in zip(audit.SLOTS, versions, live):
        folder = root / item['path']
        result = audit.verify(root, slot, version, True)
        require(not result['issues'], (slot[0], result['issues']))
        inv = folder / 'Master/SHA256SUMS.txt'
        if not inv.exists():
            inv = folder / 'SHA256SUMS.txt'
        spec = audit.doc(folder / 'Master/Placement.json')
        idx = audit.doc(folder / 'Master/Relight/Index.json')
        placement(item, spec, idx)
        require(audit.doc(file_under(folder, idx['roles']['timeline']))['fps'] == idx['tickHz'], 'timeline fps')
        pages = ['T10.html'] if version == 'T10' else ['T07.html', 'Compare.html']
        for rel in [*idx['roles'].values(), 'Review.html', 'Material.html', *pages]:
            file_under(folder, rel)
        result.update(inventory=audit.digest(inv), plan=item['plan'], coverage=layers(folder, idx))
        if slot[0] in ('ConstructionYard', 'Generator'):
            expected = {'Coverage'} | {k + '.' + c for k in ('Sun', 'AmbientBounce') for c in 'RGB'}
            # These two Direct passes use a separate 1024 canvas (split74.py).
            result['directCoverageIoU'] = {}
            for state in audit.STATES[:2]:
                for a in audit.DIRECTIONS:
                    row = idx['views'][a // 90]['layers'][state]
                    with Image.open(file_under(folder, row['blocker'])) as im:
                        mask = np.asarray(im.resize((1024, 1024), Image.Resampling.BOX)) > 127
                    for h in range(4):
                        f = folder / 'Master/Relight/Direct' / f'{state}-{a}-{h}.exr'
                        planes = decode(f, 1024)
                        require(set(planes) == expected, f)
                        covered = planes['Coverage'] > .5
                        require(covered.any(), f)
                        score = np.count_nonzero(covered & mask) / np.count_nonzero(covered | mask)
                        result['directCoverageIoU'][f.stem] = round(score, 7)
                        del planes
        if slot[0] == 'ConstructionYard':
            require(idx['weld60Hz'] == [[362, 409], [428, 475]], 'weld schedule')
            for state in audit.STATES[:2]:
                require(result['weld'][state]['samples'] == result['weld'][state]['ticks'] == 96, state)
            result['singleLight'] = light_tests(folder, idx['source'])
        if slot[0] == 'Generator':
            require(result['rpmDeclared'] == 60 and
                    all(abs(x+6) < 0.001 for x in result['degreesPerSourceStep'].values()), 'rotor speed')
        # Decode the actual images too. Existence or a valid file header is insufficient.
        for v in spec['angles']:
            for state in audit.STATES:
                for hour in audit.HOURS:
                    for mode in audit.PRESETS:
                        ext = '.png' if mode in audit.PRESETS[:2] else '.jpg'
                        with Image.open(folder/'Renders'/mode/str(v['degrees'])/(state+'-'+hour+ext)) as image:
                            image.load()
        evidence['buildings'].append(result)
    require(evidence['reviewSha256'] == audit.digest(page), 'review changed during audit')
    return evidence


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('structures', type=Path)
    parser.add_argument('versions', nargs=4)
    parser.add_argument('--compare', type=Path, help='Previous local snapshot; fail if inputs changed')
    args = parser.parse_args()
    evidence = capture(args.structures, args.versions)
    if args.compare:
        require(evidence == audit.doc(args.compare), 'different from locked R0 snapshot')
    print(json.dumps(evidence, ensure_ascii=False, indent=2))
