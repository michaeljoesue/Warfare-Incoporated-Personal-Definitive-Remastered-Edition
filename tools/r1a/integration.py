"""Version 4 handoff. Local measurements stay in the master. No preview code is executed."""
import base64
import hashlib
import json
import zlib
from pathlib import Path

import numpy as np

from bank import require
from layers import area


def contract(ix, role):
    p = json.loads(role('integration').read_text('utf-8-sig'))
    require(p['version'] == 4 and p['clockHz'] == 60 and p['asset'] == ix['asset'], 'wrong integration source')
    for state in ('Normal', 'Damaged', 'Ruin'):
        require(hashlib.sha256(role('blocker.'+state).read_bytes()).hexdigest() == p['occlusion'][state],
                'occluder changed')
    return p


def plate(path, shape):
    # The only permitted input is the inert compressed byte string.
    text = path.read_text('utf-8-sig')
    raw = base64.b64decode(text.split('"')[-2], validate=True)
    n = int(np.prod(shape))
    decoder = zlib.decompressobj()
    data = decoder.decompress(raw, n+1)
    require(len(data) == n and decoder.eof and not decoder.unused_data, 'invalid plate')
    return np.frombuffer(data, 'u1').reshape(shape)


def field_lighting(lighting, assembly=False):
    field = lighting['terrainPreview']
    require(field['northUp'] and field['eastRight'] and
            field['plateFolders'] == (['Cycles']*4 if assembly else ['Site', 'Cycles', 'Site', 'Cycles']) and
            set(field['directions']) == {'Dawn', 'Noon', 'Dusk', 'Night'},
            'unknown field lighting')
    return field


def fallen_access(shell, model):
    # The T06 EXR retains original panel IDs. Transfer only the finish change
    # on the detached object, preserving the measured texture variation.
    parts = [p for p in model['objects'] if p['name'] == 'Heavy | Dislodged enamel']
    require(len(parts) == 1, 'unknown fallen door')
    obj = parts[0]
    table = {m['name']: m for m in model['materials']}
    seal = table['Access / Seal']['id']
    panels = ('Enamel', 'Upper', 'Lower')
    target = {table['Fallen Access / '+name]['id'] for name in panels}
    require(len(target) == 3 and target | {seal} == set(obj['materials']), 'fallen door palette')
    selected = (shell['ObjectID'] == obj['id']) & (shell['Coverage'] > 0)
    ids = shell['MaterialID']
    valid = {seal}
    for name in panels:
        old = table['Access / '+name]
        new = table['Fallen Access / '+name]
        require(old['id'] not in target and old['rgb'] == new['rgb'] and old['paint'] == new['paint'],
                'unexpected door paint')
        valid.add(old['id'])
        mask = selected & (ids == old['id'])
        for plane, key in [('Metalness', 'metallic'), ('Roughness', 'roughness')]:
            layer = shell[plane]
            layer[mask] = np.clip(layer[mask].astype('f') + (new[key] - old[key]), 0, 1)
    # A facing may completely hide the panel. Never recolor neighbouring doors.
    require(set(np.unique(ids[selected])) <= valid, 'unexpected fallen door shell')


def returns(writer, ix, role, state='Normal', angle=0):
    if not ix['asset'].endswith(('-T04', '-T06', '-T10')):
        return
    config = contract(ix, role)
    root = role('integration').parents[2]
    spec = config['teamReturn']
    require(spec == ix['teamReflection'] and spec['plateCount'] == 48, 'reflection response')
    folders = None
    if ix['asset'] == 'ConstructionYard-T06':
        lighting = json.loads(role('lighting').read_text('utf-8-sig'))
        folders = field_lighting(lighting)['plateFolders']
    mask = []
    for hour in range(4):
        name = spec['path'].format(stateIndex=('Normal','Damaged','Ruin').index(state),
                                   angle=90*angle, hourIndex=hour)
        if folders:
            require(Path(name).parent == Path('Preview/Scene/Cycles'), 'unexpected team source')
            name = Path('Preview/Scene')/folders[hour]/Path(name).name
        path = root/name
        require(path.resolve().is_relative_to(root) and path.suffix == '.js', 'response path')
        image = plate(path, (2048,2048,4))
        # Linear first bounce only. The A channel describes camera paint, never opacity.
        band = np.mean(image[:,:,:3], axis=2, dtype='f') * (1-image[:,:,3].astype('f')/255)
        require(band.max() > 0, 'empty first bounce')
        mask.append(band)
    # Keep dawn, noon, dusk and night independent; no rendered RGB in the bank.
    for n in ix['lod']:
        weights = np.stack([np.rint(area(b,n)).astype('u1') for b in mask],2)
        writer.put(str(n)+'/return', weights)


def static_height(path, project, scale, unit, anchor, top, read_model, skip):
    """Sample the upper surface in sun-grid cells, excluding all independently rasterized parts."""
    g, get = read_model(path)
    side = len(top)
    # Project horizontal ground only. World height is added separately by the shader.
    basis = np.array([[1,0,0],[0,0,-1],[0,1,0]], dtype='f')
    for node in g['nodes']:
        if node['name'] in skip or node.get('extras',{}).get('ACME_track','base') != 'base':
            continue
        require('matrix' not in node, 'unexpected transform')
        x,y,z,w = node.get('rotation',(0,0,0,1))
        matrix = np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],
                           [2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],
                           [2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
        for prim in g['meshes'][node['mesh']]['primitives']:
            raw = get(prim['attributes']['POSITION'])
            points = (raw*node.get('scale',[1,1,1]) @ matrix.T + node.get('translation',[0,0,0])) @ basis.T
            xy = side/2+(points[:,:2]@project[:,:2].T + project[:,3]-anchor)*unit
            verts = np.column_stack((xy,points[:,2]*scale*unit))
            tris = verts[get(prim['indices']).reshape(-1,3)]
            # Conservatively sample vertices on thin rails and the interiors of large faces.
            spans = np.ceil(np.max(np.ptp(tris[:,:,:2],axis=1),axis=1)).astype(int)
            def add(p):
                a,b = np.floor(p[:,:2]).astype(int).T
                valid = (a>=0)&(b>=0)&(a<side)&(b<side)
                np.maximum.at(top,(b[valid],a[valid]),p[valid,2])
            add(verts)
            for lower, upper in [(1,4),(4,8),(8,16),(16,32),(32,64),(64,128),(128,256)]:
                subset = tris[(spans>lower)&(spans<=upper)]
                if not len(subset):
                    continue
                i,j = np.tril_indices(upper+1)
                bary = np.column_stack((upper-i,i-j,j))/upper
                for group in range(0,len(subset),256):
                    add((bary@subset[group:group+256]).reshape(-1,3))
            require(np.max(spans,initial=0)<=256,'caster out of bounds')


def glass(material):
    m = material['pbrMetallicRoughness']
    # Palette-only objects have glTF defaults (1,1), not a calibrated metallic finish.
    if any('.'+token+'.' in material['name'] for token in ['DoorPane','DoorBand','DoorGlint']):
        return m['roughnessFactor'], m['metallicFactor']
    return .52, .38


def destruction(particles, view, span):
    points = particles['destruction']
    require(particles['space']=='Blender XYZ' and particles['destructionTrigger']=='destroyed once'
            and len(points)==4 and np.isfinite(points).all() and len({tuple(k[:3])for k in points})==4,
            'destruction inputs')
    p = np.array(view['blenderToSourcePixel'])
    unit = span / view['source']
    items = []
    for x,y,z,gain in points:
        xy = (p@np.array([x,y,z,1])-view['anchor'])*unit
        require(0<gain<=1 and max(abs(xy))<span and z>=0,'debris position')
        items.append(dict(kind=6,point=[*xy,z*np.linalg.norm(p[0,:3])*unit],gain=gain))
    return items


def factory(optics, state, angle, pos, oid, interior, lights, lamp, rel, group, emission, role):
    cold = [.265,.799,1.]
    service = lights['serviceLighting']
    warm = lights['sourceColor']['header']
    require(optics['service'] == service and optics['circuits']['3']=='floor' and
            optics['circuits']['13']=='feet', 'factory wiring changed')
    for code,gate,rgb in [(2,10,cold),(3,12,cold),(4,8,service['alternating']),(5,9,service['alternating']),
                          (6,11,warm),(7,11,warm),(8,1,service['Walk']),(9,0,service['Boiler']),
                          (11,0,service['Landing']),(13,0,service['Gate feet'])]:
        pixels = oid==code
        emission[pixels]=rgb
        group[pixels]=gate
    # Static transfer from the aligned production-minus-rest pass, never a beauty frame.
    # The optical camera is centered and 1440 x 1296 with the authored 14.45 span.
    a = np.radians(45-angle*90)
    x,y,z = pos.transpose(2,0,1)
    root = role('optics').parents[2]/'Preview/Scene/Optical'
    prefix = f'{int(state=="Damaged")}-{angle*90}-3-'
    def field(name):
        v = plate(root/(prefix+name+'.js'),(1296,1440,3))
        return (v.astype('f')/255)**2
    rest = field('Rest')
    production = field('A')
    if angle<2:
        production = .5*(production+field('B'))
    response = np.maximum(production-rest,0)
    scale = 1440/14.45
    u = np.clip((720+(np.sin(a)*x+np.cos(a)*y)*scale).astype(int),0,1439)
    v = np.clip((648+(.61566148*(1.6-z)+.78801075*(np.cos(a)*x-np.sin(a)*y))*scale).astype(int),0,1295)
    # Only exposed high grilles and authored damage interiors receive this component.
    zone = ((z>2.25)|(interior>.01)) & (oid==0)
    value = response[v,u]
    lit = zone & (value[:,:,2]>.0005)
    group[lit]=15
    emission[lit]=np.minimum(.42,value[lit]*.36)
    fixtures = lights['fixtures'][state]
    # Merge several small bounce samples into one measured source per recess.
    pockets = {}
    for item in fixtures:
        label = item['node']
        q = rel(item['world'])
        if 'pool' in label:
            k=int(label[-1])
            lamp(11,q,7,warm,.39)
            lamp(13+(k-1)%2,q,7,cold,.61)
        elif '41 /' in label:
            lamp(8 if 'Left' in label else 9,q,7,service['alternating'],.84)
        elif 'Sill' in label:
            lamp(0,q,6,service['Gate feet'],.51,True)
        elif 'Landing' in label:
            lamp(0,q,10,service['Landing'],.72)
        elif 'Boiler' in label:
            lamp(0,q,10,service['Boiler'],.72)
        elif 'access light' in label or 'Tread' in label:
            lamp(0,q,9,service['rear access'],.58 if 'Tread' not in label else .23)
        elif 'Walk' in label or 'Pocket' in label:
            lamp(1,q,8,service['Walk'],.55)
        elif 'Inspection' in label:
            pockets.setdefault('inspection',[]).append(q)
        elif label.startswith(('39 /','40 /')):
            pockets.setdefault(label.split(' •')[0],[]).append(q)
        elif 'Roof' in label:
            lamp(15,q,10,cold,.62)
        elif 'Bay' in label or 'Ceiling' in label or 'concealed' in label:
            pockets.setdefault('interior',[]).append(q)
        elif 'threshold' in label:
            lamp(12,q,6,cold,.29,True)
        else:
            raise ValueError('unknown factory emitter '+label)
    for label, points in pockets.items():
        gate = 1 if label=='inspection' else 16 if label=='interior' else 15
        lamp(gate,np.mean(points,axis=0).tolist(),10,cold,.36 if gate==15 else .48)
    for code,gate in [(2,10),(3,12)]:
        if np.any(oid==code):
            lamp(gate,rel(pos[oid==code].mean(0)),9,cold,.66,code==3)
