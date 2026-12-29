"""Reissue a locked Construction Yard master after the last GLB export, in a fresh directory."""
import argparse
import json
from pathlib import Path
import shutil

from bank import require, sha
from proxy_table import resolve


def corrected(original, verified):
    require(set(original['states']) == set(verified['states']) == {'Normal', 'Damaged', 'Ruin'},
            'incomplete states')
    states = {}
    for state, prior in original['states'].items():
        current = verified['states'][state]
        require(prior['path'] == current['path'], 'swapped blocker')
        # Preserve the author's mesh indices. proxyMesh only belongs to the game.
        states[state] = dict(prior, sha256=current['sha256'])
    return dict(original, states=states)


def reissue(folder, expected, destination):
    folder = folder.resolve(strict=True)
    destination = destination.resolve()
    require(not destination.exists() and not destination.is_relative_to(folder), 'new destination required')
    need = 'Master/SHA256SUMS.txt'

    def source(name):
        rel = Path(name)
        require(not rel.is_absolute() and not rel.drive and not rel.root and '..' not in rel.parts and
                all(not p.casefold().endswith('-final') for p in rel.parts), 'invalid master member')
        path = folder/rel
        require(path.resolve(strict=True) == path and path.is_file(), 'redirected master member')
        return path

    inventory = source(need).read_bytes()
    require(sha(inventory) == expected, 'unexpected source inventory')
    rows = inventory.decode('utf-8-sig').splitlines()
    entries = {}
    for row in rows:
        digest, name = row.split(maxsplit=1)
        name = name.replace('\\', '/')
        require(name not in entries and name != need, 'duplicate entry')
        entries[name] = digest
    index = 'Master/Relight/Index.json'
    require(sha(source(index).read_bytes()) == entries[index], 'changed index')
    ix = json.loads(source(index).read_bytes())
    require(ix['asset'] == folder.name and folder.name.startswith('ConstructionYard-'), 'unknown source')
    channel = ix['roles']['channels']
    verified = resolve(ix, source)
    mapping = corrected(json.loads(source(channel).read_bytes()), verified)
    destination.mkdir(parents=True)
    newrows = []
    for name, digest in entries.items():
        path = destination/name
        path.parent.mkdir(exist_ok=True, parents=True)
        if name == channel:
            require(sha(source(name).read_bytes()) == digest, 'changed channel')
            path.write_text(json.dumps(mapping, ensure_ascii=False, separators=(',', ':')), encoding='utf8')
            digest = sha(path.read_bytes())
        else:
            shutil.copyfile(source(name), path)
            require(sha(path.read_bytes()) == digest, 'changed input: '+name)
        newrows.append(digest+'  '+name)
    require(source(need).read_bytes() == inventory, 'source changed during export')
    (destination/need).write_bytes(('\n'.join(newrows)+'\n').encode('utf8'))
    require(resolve(ix, lambda name: destination/name) == verified, 'reissued binding drift')
    for state, rec in mapping['states'].items():
        require(rec['sha256'] == sha((destination/rec['path']).read_bytes()), 'invalid '+state)
    return sha((destination/need).read_bytes())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('inventory_digest')
    parser.add_argument('destination', type=Path)
    args = parser.parse_args()
    print(reissue(args.source, args.inventory_digest, args.destination))
