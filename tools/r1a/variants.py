"""Build the 44 additional views for the locked four-site editions."""
import argparse
import json
from pathlib import Path

import numpy as np

from bank import Bank, Writer, require
from sites import mesh, surfaces, openings, site_editions
from rig import json_constant, pack_motion, pack_rig, relative
from layers import pack_shell
from proxy_table import resolve
from audit_masters import checksums, digest, doc, read
from lock_r0 import decode, file_under, placement, review_items, review_page

STATES = ('Normal', 'Damaged', 'Ruin')


def view_key(i, angle, state):
    require(0 <= i < 4 and 0 <= angle < 4 and state in STATES, 'view selection')
    return f'{i}-{angle}-{STATES.index(state)}'


def readback(path, record, i, angle, state):
    with Bank(path) as bank:
        m = bank.meta
        require(m['asset'] == record['building'] and m['identity'] == record['inventory']
                and m['selection'] == {'degrees': angle*90, 'state': state}, 'mixed view')
        for key in bank.arrays:
            bank.get(key)
        cells = (4, 2, 3, 4)[i]
        require(m['body'] == [cells, cells] and len(m['views']) == 3, 'footprint')
        for tier, view in enumerate(m['views']):
            n = cells * (64 << tier)
            require(n == view['size'] and all(0 < x < n for x in view['anchor']), 'tier')
            if i == 0 and state != 'Ruin':
                alpha = bank.get(f'{n}/shell/Coverage')
                require(len(m['rig']['arc']) == 96 and len(m['rig']['rig']) == 720, 'work clock')
            else:
                atlas = bank.get(f'{n}/atlas')
                require(atlas.shape == (2*n, 2*n, 4) and bank.get(f'{n}/depth').shape == (n,n), 'atlas')
                alpha = atlas[:n,:n,3]
                if state == 'Ruin':
                    require(not m['rig']['lamps'] and not m['rig']['thresholds'] and
                            not atlas[n:,n:].any() and 'mesh/position' not in bank.arrays, 'active ruin')
            require(np.count_nonzero(alpha) > n*n//100, 'empty tier')


def export(folder, record, ix, spec, i, angle, state, target, proxies):
    def source(key):
        return file_under(folder, key)

    def role(key):
        return source(ix['roles'][key.replace('.Normal', '.' + state)])

    def actual(key):
        return source(ix['roles'][key])
    view = dict(ix['views'][angle], source=ix['source'])
    a = spec['angles'][angle]
    require(a['degrees'] == view['degrees'] == angle*90, 'view order')
    face = str(angle*90)
    key = face + '/' + state
    row = view['layers'][state]

    def shell_at(layer):
        data = decode(source(layer['shell']), ix['source'])
        if 'position' in layer:
            data.update(decode(source(layer['position']), ix['source']))
        return data

    shell = shell_at(row)
    require(set(shell) == set(ix['samples'][state]) and
            int(np.count_nonzero(shell['Coverage'])) == record['coverage'][key], 'shell mismatch')
    metadata = dict(asset=folder.name, identity=record['inventory'], body=spec['body'],
                    selection=dict(degrees=angle*90, state=state), canvas=ix['source'],
                    views=a['levels'], span=a['worldSpan'], projection=view['blenderToSourcePixel'])
    target.mkdir()
    with Writer(target) as w:
        if i == 0 and state != 'Ruin':
            timeline = doc(role('timeline'))
            model = doc(role('objects.Normal'))
            clocks = {k:timeline[k] for k in ('fan', 'beacon', 'entrance', 'weld', 'fps', 'idle')}
            clocks['work'] = {k:timeline['work'][k] for k in ('start','weld','finish')}
            site = doc(role('site'))[face]
            basis = json_constant(read(source('Preview/Projection.js')), 'basis=')[angle]
            sockets = pack_rig(view, timeline, doc(role('lights'))[key], site,
                               doc(role('weld'))['states'][state], read(role('renderer')), basis, state)
            obj = pack_motion(role, source, w, timeline, model, proxies, state)
            pack_shell(w, shell, ix['samples'][state], model['objects'], len(model['materials']))
            metadata.update(mesh=obj, rig=sockets, clock=clocks)
        else:
            markers = openings(folder.name, record['inventory'], 4-i) if i >= 2 else None
            if state != 'Ruin':
                # A turned shell can hide all pixels of a moving material.
                # Resolve its finish from the locked full frontal swatch.
                reference = shell_at(ix['views'][0]['layers'][state]) if i == 3 else None
                metadata['mesh'] = mesh(i, role, w, shell, state, reference)
            sockets = surfaces(i, ix, actual, shell, w, a['worldSpan'], markers, state, angle)
            metadata['rig'] = sockets
        effects = []
        if i < 2:
            for fx in doc(role('site'))[face]['fx'][state.lower()]:
                if fx['type'] == 'vent':
                    continue
                kind = {'damage':2, 'electric':3, 'destruction':6}[fx['type']]
                effects.append(dict(kind=kind, point=relative(view, fx['xyz']), gain=fx['gain']))
        elif state == 'Damaged':
            particles = doc(role('timeline'))['particles']
            require(particles['space'] == 'Blender XYZ' and particles['smokePowerIndependent']
                    and particles['sparkRequiresPower'], 'damage event contract')
            proj = np.asarray(view['blenderToSourcePixel'])
            unit = a['worldSpan'] / ix['source']
            for kind, field in ((2, 'damageSmoke'), (3, 'damageSpark')):
                for row in particles[field]:
                    xy = (proj[:,:3] @ row[:3] + proj[:,3] - view['anchor']) * unit
                    z = row[2] * np.linalg.norm(proj[0,:3]) * unit
                    effects.append(dict(kind=kind, point=[*xy, z], gain=row[3] if kind==2 else .65))
        if ix['asset'].endswith(('-T04', '-T06', '-T10')):
            from integration import destruction, returns
            if i == 0:
                returns(w,ix,actual,state,angle)
            if i>=2 and state=='Ruin':
                effects.extend(destruction(doc(role('timeline'))['particles'],view,a['worldSpan']))
        metadata['effects'] = effects
        w.finish(metadata)
    readback(target/'yard.r1a', record, i, angle, state)


def build(root, lock, output, review=None):
    require(not output.resolve().is_relative_to(root.resolve()) and not output.exists(),
            'new output outside masters required')
    records = doc(lock)
    items = records['buildings']
    editions = site_editions(items)
    require(editions in (('T01',)*4,('T04',)*4,('T06',)*4,('T10',)*4), 'unsupported edition')
    page = review_page(root, editions, review)
    require(digest(page) == records['reviewSha256'], 'review changed')
    active = review_items(root, page, editions)
    output.mkdir()
    rows = []
    for i, (item, record) in enumerate(zip(active, items, strict=True)):
        folder = root/item['path']
        inv = file_under(folder, 'SHA256SUMS.txt' if i == 3 else 'Master/SHA256SUMS.txt')
        require(folder.name == record['building'] and item['plan'] == record['plan'] and
                not record['issues'] and digest(inv) == record['inventory'] and
                checksums(folder) == record['verifiedFiles'], 'unlocked master')
        ix = doc(file_under(folder, 'Master/Relight/Index.json'))
        spec = doc(file_under(folder, ix['roles']['placement']))
        placement(item, spec, ix)
        proxies = resolve(ix, lambda p: file_under(folder,p)) if not i else None
        if proxies:
            (output/'game-node-map.json').write_text(json.dumps(proxies, sort_keys=True), encoding='utf8')
        for state in STATES:
            for angle in range(4):
                if not angle and state == 'Normal':
                    continue
                key = view_key(i, angle, state)
                tmp = output/key
                export(folder, record, ix, spec, i, angle, state, tmp, proxies)
                bank = output/(key+'.r1a')
                (tmp/'yard.r1a').rename(bank)
                (tmp/'reference.r1a').unlink()
                tmp.rmdir()
                rows.append(f'{key} {bank.stat().st_size} {digest(bank)}')
                print(len(rows), key, bank.stat().st_size, flush=True)
        require(digest(inv) == record['inventory'] and checksums(folder) == record['verifiedFiles'],
                'source changed')
    require(len(rows) == 44 and digest(page) == records['reviewSha256'], 'incomplete release')
    manifest = output/'catalog.txt'
    manifest.write_bytes(('\n'.join(sorted(rows))+'\n').encode('ascii'))
    print('catalog', digest(manifest))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for field in ('root', 'lock', 'output'):
        p.add_argument(field, type=Path)
    p.add_argument('--review', choices=('ACME-4-Review.html','ACME-4-Review-T01.html','ACME-T06-Review.html','ACME-T10-Review.html'))
    a = p.parse_args()
    build(a.root.resolve(), a.lock.resolve(), a.output.resolve(), a.review)
