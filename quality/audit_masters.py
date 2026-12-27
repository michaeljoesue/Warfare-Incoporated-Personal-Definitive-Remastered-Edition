"""Read selected ACME masters without changing assets. Run with Python 3.10+, numpy and Pillow.
No cloud, Blender, game launch or asset import. A green data check never signs off artwork.
"""
import argparse
import collections
import hashlib
import itertools
import json
import math
import os
import re
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

SLOTS = [
    ('ConstructionYard', '01. Construction Yard', 4, []),
    ('Generator', '02. Generator', 2, []),
    ('Barracks', '03. Barracks', 3, [(2,3),(3,2)]),
    ('WarFactory', '04. War Factory', 4, [(4,4),(3,4),(4,3)]),
]
DIRECTIONS = (0,90,180,270)
STATES = ('Normal','Damaged','Ruin')
HOURS = ('Dawn','Noon','Dusk','Night')
PRESETS = ('Cutout','Field','Snow','Sand')


def read(path):
    return active_only(path).read_text(encoding='utf-8-sig')


def doc(path):
    return json.loads(read(path))


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda:f.read(2**20),b''):
            h.update(block)
    return h.hexdigest()


def exr_header(path):
    # Inspect only channel names/types. Do not treat a valid header as a decoded pass.
    with path.open('rb') as f:
        raw = f.read(65536)
    if raw[:4] != b'\x76\x2f\x31\x01':
        raise ValueError('EXR magic ' + path.name)
    offset = 8
    while raw[offset]:
        end = raw.index(b'\0',offset)
        key = raw[offset:end]
        offset = raw.index(b'\0',end+1)+1
        size = struct.unpack_from('<I',raw,offset)[0]
        offset += 4
        if key == b'channels':
            channels = {}
            while raw[offset]:
                end = raw.index(b'\0',offset)
                channels[raw[offset:end].decode()] = ('UINT','HALF','FLOAT')[raw[end+1]]
                offset = end + 17
            return channels
        offset += size
    raise ValueError('EXR missing channels ' + path.name)


def reserve(cells, n, a):
    for _ in range(a//90):
        cells = [(n-1-y,x) for x,y in cells]
    return set(cells)


def active_only(path):
    if any(part.lower().endswith("-final") for part in path.parts):
        raise ValueError("Backup input is not an active release")
    if path.is_symlink() or getattr(path, "is_junction", lambda: False)():
        raise ValueError("Redirected input")
    return path


def checked_files(directory):
    """Never descend into a backup, junction or symlink during an inventory check."""
    def fail(error):
        raise error
    for base, dirs, files in os.walk(active_only(directory), onerror=fail):
        for subdir in dirs:
            active_only(Path(base) / subdir)
        for name in files:
            yield active_only(Path(base) / name)


def checksums(d):
    active_only(d)
    p = d/'Master/SHA256SUMS.txt'
    if not p.exists():
        p = d/'SHA256SUMS.txt'
    entries = {}
    for line in read(p).splitlines():
        sha, name = line.split('  ',1)
        if name in entries or not re.fullmatch(r'[a-fA-F0-9]{64}',sha):
            raise ValueError('Invalid checksum entry ' + name)
        entries[name] = sha.lower()
    files = {q.relative_to(d).as_posix():q for q in checked_files(d) if q != p}
    if set(files) != set(entries):
        raise ValueError('Manifest/file mismatch ' + str(sorted(files.keys() ^ entries.keys())[:5]))
    for name, q in files.items():
        if q.is_symlink() or digest(q) != entries[name]:
            raise ValueError('Digest mismatch ' + name)
    return len(files)


def verify(root, slot, edition, full):
    name, subdir, side, cells = slot
    if not re.fullmatch(r'T[0-9]+',edition):
        raise ValueError('Explicit numeric T release required. Excludes backups.')
    active_only(root)
    d = root/subdir/(name+'-'+edition)
    if d.resolve()!=root.resolve()/subdir/d.name:
        raise ValueError('Unexpected redirection '+d.name)
    m = d/'Master'
    def meta(s):
        return doc(m/(s+'.json'))
    p = meta('Placement')
    t = meta('Animation/Timeline')
    lighting = meta('Lighting')
    out = dict(building=d.name,issues=[],notes=[])
    def check(ok, msg):
        if not ok:
            out['issues'].append(msg)
    if full:
        out['verifiedFiles'] = checksums(d)
    check(p['version']==d.name and lighting.get('building')==d.name,'VERSION')
    check(lighting['pitch']==52 and p['grid']==32 and p['body']==[side,side],'CAMERA_OR_BODY')
    check(p.get('slabThickness')==.025,'SLAB')
    check(t.get('slabThickness',.025)==.025,'SLAB_TIMELINE')
    check(p['zoomSizes']==[side*i for i in (64,128,256)],'LOD')
    check(sorted(q['degrees'] for q in p['angles'])==list(DIRECTIONS),'FOUR_VIEWS')
    for q in p['angles']:
        a = q['degrees']
        ext = q.get('external',[])
        check(set(map(tuple,ext))==reserve(cells,side,a) and len(ext)==len(cells),'EXIT_'+str(a))
        levels = q['levels']
        check(sorted(z['size'] for z in levels)==p['zoomSizes'],'LOD_'+str(a))
        for z in levels:
            check(all(abs(u*z['size']/n-r)<.02 for u,n,r in zip(q['bodyAnchor'],p['source'],z['anchor'])),'PIVOT_'+str(a))
    out['anchors'] = [q['bodyAnchor'] for q in p['angles']]
    out['spans'] = [q['worldSpan'] for q in p['angles']]
    check((d/'Review.html').is_file(),'REVIEW')
    for state in STATES:
        for folder,ext in [('Blender','blend'),('GLB','glb'),('Occlusion','glb')]:
            check((d/'Model3D'/folder/(state+'.'+ext)).is_file(),state+'_'+folder)
    present = 0
    for a,state,hour,mode in itertools.product(DIRECTIONS,STATES,HOURS,PRESETS):
        pth = d/'Renders'/mode/str(a)/(state+'-'+hour+('.png' if mode in PRESETS[:2] else '.jpg'))
        if pth.is_file() and pth.stat().st_size:
            present += 1
    out['rendersFound'] = present
    drift = []
    for angle,state in itertools.product(DIRECTIONS,STATES):
        def alpha(hour):
            with Image.open(d/'Renders/Cutout'/str(angle)/(state+'-'+hour+'.png')) as src:
                return np.array(src.getchannel('A'))
        day,night = alpha('Noon'),alpha('Night')
        changed = int(np.count_nonzero(day!=night))
        if changed:
            drift.append([angle,state,changed,int(np.count_nonzero((day==0)&(night>4)))])
    out['noonNightAlphaChanges'] = drift
    if drift:
        out['notes'].append('Separate optical alpha from geometry. Never use the changing preview alpha as a blocker.')
    check(present==192,'RENDER_COVERAGE')
    types = collections.Counter(tuple(sorted(exr_header(x).items())) for x in checked_files(m/'Materials') if x.suffix.lower()=='.exr')
    out['exr'] = [{'files':cnt,'channels':dict(layout)} for layout,cnt in types.items()]
    out['notes'].append('Confirm light-group isolation, dynamic normals, direct light and engine importer in a live scene.')
    check(digest(m/lighting['lightShader'])==lighting['shaderSha256'],'SHADER_SHA')
    live = read(d/lighting['activeRenderer'])
    if name in ('ConstructionYard','Generator'):
        check('ray*=1.-mov*amount*max(' not in live,'FAN_CAST_WITHOUT_STATIC_VISIBILITY')
        check(not ('gl.RGBA8,n,n,0,gl.RGBA,gl.UNSIGNED_BYTE' in live and 'float z=nh.a*' in live),'HEIGHT_8BIT_SIGNATURE')
    if name=='ConstructionYard':
        count = meta('Animation/Normal')['matrices']
        clock = t['work']
        out['poseRows'] = count
        out['timelineUnique'] = len(set(clock['sample']))
        out['rigRows'] = len(meta('Animation/Lights')['0/Normal']['rig'])
        check(out['timelineUnique']==count==out['rigRows'],'WORK_POSE_MISMATCH')
        check(t['beacon']['period']==120 and t['entrance']['period']==76,'FLASH_CLOCK')
        live_ticks = [i for lo,hi in t['weld']['intervals'] for i in range(lo,hi+1)]
        check(live_ticks==list(range(362,410))+list(range(428,476)),'WELD_WINDOW')
        out['weld'] = {}
        for state,track in meta('Animation/ToolContact')['states'].items():
            sample = track['samples']
            ticks = [i for z in sample for i in range(z['start'],z['through']+1)]
            check(ticks==track['liveTicks']==live_ticks and all(set(z['site'])==set(map(str,DIRECTIONS)) for z in sample),'WELD_COVERAGE_'+state)
            with np.load(m/'Animation'/(state+'-Motion.npz')) as pose:
                obj = next(q for q in meta('Animation/'+state)['objects'] if q['name']==track['node'])
                idx = pose['objects'].tolist().index(obj['id'])
                tips = pose['matrices'][:,idx]@np.r_[track['localTip'],1.]
                diff = [np.linalg.norm(tips[i]-z['tip']) for z in sample for i in range(z['start'],z['through']+1)]
                out['weld'][state] = dict(samples=len(sample),ticks=len(ticks),maxTipDifference=round(float(max(diff)),8))
                check(max(diff)<.0001,'HELD_TIP_'+state)
    if name=='Generator':
        out['degreesPerSourceStep'] = {}
        for state in STATES[:2]:
            ids = [q['id'] for q in meta('Animation/'+state)['objects'] if 'Rotor' in q['name'] and q['route']==1]
            if not ids:
                ids = [q['id'] for q in meta('Animation/'+state)['objects'] if q['route']==1]
            with np.load(m/'Animation'/(state+'-Motion.npz')) as pose:
                axis = pose['matrices'][:,pose['objects'].tolist().index(ids[0]),:2,0]
                step = np.degrees(np.diff(np.unwrap(np.arctan2(axis[:,1],axis[:,0]))))
                out['degreesPerSourceStep'][state] = round(float(np.mean(step)),4)
        out['rpmDeclared'] = t['rotor']['rpm']
        out['notes'].append('Compare rotor-only speed against approved 2x baseline. Do not double all clocks.')
    if name=='Barracks':
        check(not drift,'SEPARATE_BODY_AND_LIGHT_ALPHA')
        check('ray*=.81+.19*visibility' not in live,'DOOR_WORLD_ZONE')
        check(t['reader']['supply']=='independent' and t['reader']['idle']==t['reader']['productionMin'],'READER')
        check(t['sections']['pickupHold']==[15,21],'DOOR_HOLD')
    if name=='WarFactory':
        check('lin*=(1.-cup*.34)*(1.-blockage*' not in live,'ROTOR_DARKENS_COMBINED')
        out['opticalScripts'] = len(list((d/'Preview/Scene/Optical').glob('*.js')))
        check(t['flash']['offsetAt60']*2==t['flash']['periodAt60']==76,'FLASH_OFFSET')
        check(t['exhaust']['chimney']['powerIndependent'] and t['fan']['powerIndependent'],'FAN_POWER')
        out['notes'].append('Check optical transfer after motion and cup shading against static-only occlusion.')
    out['issues'] = sorted(set(out['issues']))
    return out


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('structures',type=Path)
    ap.add_argument('versions',nargs=4,help='Yard, Generator, Barracks, WarFactory, e.g. T69 T67 T64 T33')
    ap.add_argument('--sha',action='store_true',help='Hash all listed assets; read only')
    args=ap.parse_args()
    result=[]
    for slot,edition in zip(SLOTS,args.versions):
        try:
            result.append(verify(args.structures,slot,edition,args.sha))
        except (ValueError,KeyError,IndexError,OSError,StopIteration,TypeError,struct.error) as e:
            result.append(dict(building=slot[0],issues=['INCOMPLETE: '+type(e).__name__+' '+str(e)]))
    print(json.dumps(result,ensure_ascii=False,indent=2))
    return int(any(x['issues'] for x in result))


if __name__=='__main__':
    sys.exit(main())
