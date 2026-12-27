"""Build the private refreshed R0 comparison from a historical R0 and a separate fresh run."""
import argparse
import hashlib
import json
import os
from pathlib import Path

from check_r0 import read, require, review


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b''):
            h.update(chunk)
    return h.hexdigest()


def check_payload(root, key, build):
    mf = root / (key+'-manifest.json')
    require(digest(mf) == build['sourceManifestSha'], mf)
    files = read(mf)
    base = root/build['version']
    require(len(files) == build['files'] and files['wi_front.exe'] == build['exe'] and
            files['assets/SHA256SUMS'] == build['inventory'], key)
    actual = {p.relative_to(base).as_posix(): p for p in base.rglob('*') if p.is_file()}
    require(files.keys() == actual.keys(), ('unexpected payload', key, sorted(files.keys() ^ actual.keys())[:3]))
    for name, path in actual.items():
        require(path.resolve() == path and digest(path) == files[name], name)


def compare(root, history):
    require(root != history, 'Use an independent output directory')
    builds = read(root/'builds.json')
    old_builds = read(history/'builds.json')
    for key in ('T06', 'T07', 'Branch'):
        check_payload(root, key, builds[key])
        if key != 'Branch':
            require(read(root/(key+'-manifest.json')) == read(history/(key+'-manifest.json')), key)
    archive = read(root/'archive/archives.json')
    masters = read(root/'masters.json')
    require(masters['reviewSha256'] == digest(root/'archive/ACME-4-Review.html'), 'review changed')
    require(len(masters['buildings']) == len(archive) == 4, 'missing snapshot')
    for building in masters['buildings']:
        lock = archive[building['building']]
        require(not building['issues'] and lock['inventory'] == building['inventory'] and
                lock['entries'] == building['verifiedFiles'] + 1, building['building'])

    for key, build in builds.items():
        boot = read(root/(key+'-default')/'run.json')
        require(boot['exe'] == build['exe'] and boot['args'] == [] and boot['window']
                and boot['responding'] and boot['closed'] and boot['exit'] == 0, ('launch', key))
    fans = [json.loads(s) for s in (root/'fans.jsonl').read_text('utf-8-sig').splitlines()]
    expected = {(b['building'], h) for b in masters['buildings'][:2] for h in range(4)}
    require(len(fans) == 8 and {(f["slot"]+"-"+f["version"], f["hour"]) for f in fans} == expected, 'fan cases')
    for f in fans:
        require(f['ticks'] == [18, 27, 18] and not f['errors'] and f['inside'] >= 50 and
                f['covered'] >= 500 and f['repeat'] == f['outside'] == 0, 'fan result')
    scenes, runs, signatures = {}, {}, {}
    historic_sha = read(history/'evidence-sha256.json')
    for kind, folder in [('Field','T07-evidence'), ('GPU','T07-timing'), ('LightsGPU','T07-timing')]:
        run, photos = review(history, old_builds, 'T07', folder, kind, 1)
        for name, (rel, width, height) in photos.items():
            require(digest(history/rel) == historic_sha[rel].lower(), rel)
            path = Path(os.path.relpath(history/rel, root)).as_posix()
            scenes[kind+'/'+name] = {'T07':[path,width,height]}
        runs['Historical/'+kind] = run

    def add(key, folder, kind, n=1):
        record, photos = review(root, builds, key, folder, kind, n)
        runs[f'{key}/{kind}-{n}'] = record
        if key != 'Branch' or kind in ('Smoke','Library'):
            return
        signature = {k: v[1:] for k,v in photos.items()}
        require(signature == signatures.setdefault(kind, signature), ('missing sample', kind, n))
        if n != 1:
            return
        for name, info in photos.items():
            group = scenes.setdefault(kind+'/'+name, {})
            require('T07' not in group or group['T07'][1:] == info[1:], name)
            group['Branch'] = info

    for key in builds:
        for case in ('Library','Smoke'):
            add(key, key+'-boot', case)
    add('Branch', 'Branch-boot', 'Field')
    add('Branch', 'Branch-load', 'GPU')
    for n in (1, 2):
        run, photos = review(root, builds, 'Branch', 'Branch-repeat', 'GPU', n)
        require({k: v[1:] for k, v in photos.items()} == signatures['GPU'], 'load sample drift')
        require(run['timings'].keys() == runs['Branch/GPU-1']['timings'].keys(), 'load series drift')
        runs[f'Branch/GPU-{n+1}'] = run
    for n in range(1,4):
        for case in ('LightsGPU','TerrainGPU'):
            add('Branch', 'Branch-perf', case, n)
    require(len(signatures['TerrainGPU']) == 63, 'terrain coverage')
    return dict(runs=runs, paired=sum(len(row)==2 for row in scenes.values()), scenes=scenes)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('history', type=Path)
    parser.add_argument('directory', type=Path)
    args = parser.parse_args()
    root = args.directory.resolve(strict=True)
    report = compare(root, args.history.resolve(strict=True))
    viewer = Path(__file__).with_name('r0-viewer.html').read_text(encoding='utf8')
    placeholder = '/*VERSIONS*/{"T06":"T06 · a697134","T07":"主线 · 4ed2b4f"}'
    require(viewer.count(placeholder) == viewer.count('/*SCENES*/{}') == 1, 'viewer placeholders')
    builds = read(root/'builds.json')
    labels = {k: title + ' · ' + builds[k]['version'] for k,title in [('T07','主线留存'),('Branch','分支复测')]}
    viewer = viewer.replace(placeholder, json.dumps(labels, ensure_ascii=False).replace('<',r'\u003c'))
    payload = json.dumps(report['scenes'], ensure_ascii=False).replace('<',r'\u003c')
    (root/'index.html').write_text(viewer.replace('/*SCENES*/{}', payload), encoding='utf8')
    (root/'review.json').write_text(json.dumps(report, indent=2), encoding='utf8')
    print('Paired scenes:', report['paired'], 'total:', len(report['scenes']))
