"""Private R1-C converter. Read the active, locked editions, never the preview framebuffer."""
import argparse,json,sys,struct,math
from pathlib import Path
import numpy as np
from bank import Bank,Writer,require
from layers import area,representative
from rig import relative
from calibration import openings
import integration
sys.path.insert(0, str(Path(__file__).resolve().parents[2]/"quality"))
from lock_r0 import file_under,decode,placement, review_items, review_page
from audit_masters import doc,digest,read,checksums
T=np.array([[1,0,0],[0,0,-1],[0,1,0]],dtype='f')
def glb(q):
 raw=q.read_bytes()
 magic,rev,total,size,kind=struct.unpack_from('<4sIII4s',raw)
 require((magic,rev,total,kind)==(b'glTF',2,len(raw),b'JSON'),'GLB layout')
 model=json.loads(raw[20:20+size])
 def get(id):
  a=model['accessors'][id];v=model['bufferViews'][a['bufferView']]
  n={'VEC3':3,'VEC4':4,'SCALAR':1}[a['type']]
  dtype={5123:'<u2',5125:'<u4',5126:'<f4'}[a['componentType']]
  require(not v.get('buffer') and 'byteStride' not in v and 'sparse' not in a,'interleaved GLB')
  return np.frombuffer(raw,dtype,a['count']*n,28+size+v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,n)
 return model,get

def mesh(i,role,w,sh,state="Normal",reference=None):
 xyz=[];norm=[];tri=[];objects=[];mats=[];finishes=[];tracks={'work':[],'fan':[]}
 def mat(rgb,rough,metal,paint=0):
  finishes.append(dict(rgb=list(map(float,rgb)),roughness=float(rough),metallic=float(metal),paint=float(paint),em=[0,0,0],group=0))
  return len(finishes)-1
 def obj(source,track):
  id=len(tracks['work'])+len(tracks['fan'])
  require(source.shape[1:]==(3,4) and np.all(np.abs(np.linalg.det(source[:,:,:3]))>1e-9),'singular track')
  tracks[track].append((id,source))
  return id
 def add(id,p,n,m,t):
  t=t.reshape(-1,3)
  require(p.shape==n.shape and len(p)==len(m) and t.max()<len(p) and m.max()<len(finishes),'bad face')
  tri.append(t.astype('<u4')+sum(map(len,xyz)))
  xyz.append(p);norm.append(n);mats.append(m);objects.append(np.full(len(p),id,'<u2'))
 if i==1:
  a=doc(role('objects.Normal'))
  with np.load(role('moving.Normal')) as f,np.load(role('poses.Normal')) as g:
   require(len(g['objects'])==(1 if state=='Normal' else 4) and set(f['object'])==set(g['objects']) and len(g['matrices'])==60,'fan binding')
   require(len(set(g['objects']))==len(g['objects']),'duplicate rotor object')
   for m in a['materials']:
    require(m['id']==mat(m['rgb'],m['roughness'],m['metallic'],m['paint']),'material index')
   owners=f['object']
   faces=f['indices']
   require(np.all(owners[faces]==owners[faces[:,0],None]),'split rotor triangle')
   for part,identity in enumerate(g['objects']):
    idx=obj(g['matrices'][:,part],'fan')
    vertices=np.flatnonzero(owners==identity)
    subset=faces[owners[faces[:,0]]==identity]
    add(idx,f['position'][vertices],f['normal'][vertices],f['material'][vertices],np.searchsorted(vertices,subset))
 elif i==2:
  model,get=glb(role('exchange.Normal'))
  desc=doc(role('doors'));seq=desc['sequences']['1']
  require(len(seq)==126 and all(s['lead']==seq[15]['lead'] and s['follow']==0 for s in seq[15:22]),'door pause')
  for leaf in desc['byState'][state]['slide']:
   node=model['nodes'][leaf['node']]
   require(node['name']==leaf['name'] and leaf['rest']==node['translation'] and not ('rotation' in node or 'scale' in node),'leaf binding')
   # dispatch samples 0-125 near, 126-251 far. Keep the opposite wing closed.
   steps=np.array([s[leaf['track']] for s in seq])*leaf['sign']
   poses=np.zeros((252,3,4),'f');poses[:,:,:3]=T;poses[:,:,3]=T@leaf['rest']
   start=0 if leaf['lane']=='Near' else 126
   poses[start:start+126,1,3]-=steps
   idx=obj(poses,'work')
   for part in model['meshes'][node['mesh']]['primitives']:
    require(part.get('mode',4)==4,'triangle GLB')
    p,n=[get(part['attributes'][k]) for k in ('POSITION','NORMAL')]
    faces=get(part['indices']) if 'indices'in part else np.arange(len(p))
    props=model['materials'][part['material']]['pbrMetallicRoughness']
    finish=integration.glass(model['materials'][part['material']]) if role('exchange.Normal').parents[2].name.endswith(('-T04', '-T06', '-T10')) else (.52,.38)
    mid=mat(props['baseColorFactor'][:3],*finish)
    add(idx,p,n,np.full(len(p),mid),faces)
 else:
  if reference is not None:sh=reference
  with np.load(role('moving.Normal')) as a:
   for k in range(84):
    pick=(sh['MaterialID']==k)&(sh['Coverage']>0)
    if not pick.any():
     require(not any((a[f'g{j}_material']==k).any() for j in range(1,6)),'unmapped finish')
     mat([0,0,0],1,0);continue
    def value(key):return float(np.median(sh[key][pick].astype('f')))
    mat([value('BaseColor.'+c) for c in 'RGB'],value('ORM.G'),value('ORM.B'),value('Team'))
   for group in doc(role('groups'))[state]:
    k=group['prefix']+'_';poses=a[k+'pose']
    require(len(poses)==group['count'] and not a[k+'optic'].any(),'factory clip')
    idx=obj(T@poses[:,:3,:],'fan' if len(poses)==60 else 'work')
    add(idx,a[k+'position'],a[k+'normal'],a[k+'material'],a[k+'indices'])
 for name,items,dt in [('position',xyz,'<f4'),('normal',norm,'<f4'),('material',mats,'<u2'),('object',objects,'<u2'),('indices',tri,'<u4')]:
  w.put('mesh/'+name,np.concatenate(items).astype(dt))
 for tag,streams in tracks.items():
  if streams:
   w.put(tag+'/objects',np.array([id for id,_ in streams],'<u2'))
   w.put(tag+'/matrices',np.stack([seq for _,seq in streams],axis=1).astype('<f4'))
 return dict(objects=list(range(len(tracks['work'])+len(tracks['fan']))),materials=finishes,work=[0,0,252,204][i],fan=i!=2)

def surfaces(i,ix,role,sh,w,span,markers,state='Normal',angle=0):
 size=ix['source'];view=dict(ix['views'][angle],source=size);p=np.array(view['blenderToSourcePixel'])
 scale=np.linalg.norm(p[0,:3]);ax,ay=view['anchor'];unit=span/size
 right=p[0,:3]/scale;away=-p[1,:3]/scale;away[2]=0;away/=np.linalg.norm(away)
 basis=np.array([right,-away,[0.,0.,1.]])
 mask=sh['Coverage'].astype('f')
 def xyz(prefix):return np.stack([sh[prefix+'.'+c] for c in 'XYZ'],axis=-1).astype('f')
 def rgb(prefix):return np.stack([sh[prefix+'.'+c] for c in 'RGB'],axis=-1).astype('f')
 pos=xyz('World')
 normal=xyz('Normal')@basis.T.astype('f')
 xy=pos@p[:,:3].T+p[:,3]
 yy,xx=np.where(mask>.5)
 require(np.max(abs(xy[yy,xx]-np.stack([xx,yy],1)-.5))<.36,'incoherent projection')
 depth=pos@(away*.61566148-np.array([0,0,.78801075]))
 height=pos[:,:,2]*scale*unit
 team=sh['Team'];colors=rgb('BaseColor')
 if i==3:ao,rough,metal=map(sh.get,['ORM.R','ORM.G','ORM.B'])
 else:ao,rough,metal=map(sh.get,['Occlusion.Sky','Roughness','Metalness'])
 # Project measured shell receivers back onto the engine's sun grid.
 side=int(np.ceil(span));y,x=np.nonzero(mask>.5)
 u=np.floor(side/2+(x+.5-ax)*unit).astype(int)
 v=np.floor(side/2+(y+.5-ay)*unit+height[y,x]*.61566148).astype(int)
 good=(u>=0)&(u<side)&(v>=0)&(v<side)
 top=np.zeros((side,side),'f')
 np.maximum.at(top,(v[good],u[good]),height[y[good],x[good]])
 current=ix['asset'].endswith(('-T04', '-T06', '-T10'))
 if current:
  settings=integration.contract(ix,role)
  if ix['asset']=='Generator-T06' and state=='Damaged':
   integration.fallen_access(sh,doc(role('objects.Damaged')))
  skip=set()
  if i==2:
   skip={j['name'] for j in doc(role('doors'))['byState'][state]['slide']}
  integration.static_height(role('blocker.'+state),p,scale,unit,view['anchor'],top,glb,skip)
  if state!='Ruin' and i>=2:
   spec=settings['openings']
   require(all(spec[k]==markers[k] for k in ('thresholds','dorm')[:4-i]),'markers inconsistent')
   require(settings['production']==doc(role('timeline'))['productionLight'],'light clock changed')
 w.put('column',np.ceil(np.clip(top,0,255)).astype('u1'))
 def rel(point):
  v=np.array(point)
  return [float(x) for x in [*((p[:,:3]@v+p[:,3]-view['anchor'])*unit),v[2]*scale*unit]]
 def yUp(point):return T@np.array(point)
 lamps=[];vents=[];thresholds=[]
 def lamp(g,q,r,c,gain,ground=False):
  lamps.append(dict(group=int(g),relative=q,radius=float(r),color=c,gain=float(gain),ground=ground))
 def vent(q,gain,production=False):
  vents.append(dict(relative=q,gain=float(gain),production=production))
 L=doc(role('lights'));time=doc(role('timeline'))
 warm=[1.,.52,.17];cool=[.27,.75,1.]
 emission=np.zeros_like(colors);group=np.zeros(mask.shape,'u1')
 facing=str(view['degrees'])
 if state=='Ruin':
  # Static debris casts from its own shell, with no functioning circuits.
  pass
 elif i==1:
  require(time['rotor']['rpm']==60 and time['rotor']['loop']==60 and not time['rotor']['powerRequired'],'fan speed')
  for l in L['visible'][facing+'/'+state]['static']:
   g={'grid':1,'beacon':2,'powered':0,'frontCold':3,'rearCold':3}[l['group']]
   lamp(g,relative(view,l['xyz']),l['radius']*span/view['siteSpan'],l['color'],l['gain'],l['ground'])
  for fx in doc(role('site'))[facing]['fx'][state.lower()]:
   if fx['type']=='vent':vent(relative(view,fx['xyz']),fx['gain'])
  require(len(vents)==1,'single outlet')
  emission=rgb('Emission');group=sh['Lamp.ID'].astype('u1');group[group>=8]=3
  if state=='Damaged':
   # Only energise circuits surviving on this facade.
   for code,k in [(8,'frontCold'),(9,'rearCold')]:
    if not any(l['group']==k for l in L['visible'][facing+'/'+state]['static']):
     emission[sh['Lamp.ID']==code]=0
 elif i==2:
  light=sh['Lamp.ID']>.5
  for name,q in L['world'].items():
   rear=name.startswith('Far');reader=name.endswith('Indicator');header=name.endswith('.Lamp')
   g=(8 if rear else 5) if reader else (9 if rear else 6) if header else 1
   color=([.09,.88,1.] if reader else warm if ('Tower' in name or header) else cool)
   if current:
    if header: g=18 if rear else 17
    fixed={e['id']:e['color'] for e in L['GLB']['fixed']}
    color=fixed.get(name,color)
    if name.endswith('StepLight'):g=0
   point=yUp(q);socket=rel(point)
   require(np.linalg.norm(np.array(socket[:2])/unit+view['anchor']-L['facings'][facing][name])<.1,'lantern aim')
   lamp(g,socket,5.3 if reader else (13 if header else 11),color,1.1 if reader else .91,'StepLight' in name)
   # Retain luminous surfaces only on the measured fixture; room IDs also
   # include non-emitting wall faces. Light spread is evaluated by the game.
   dist=np.linalg.norm(pos-point,axis=2)
   zone=(light & (dist<(.31 if reader else .72))) | (dist<(.115 if reader else .10))
   emission[zone]=color;group[zone]=g
  for key,row in doc(role('openings'))[state].items():
   if not row[3]:continue
   socket=rel(yUp(row[:3]))
   if 'Observation' in key or 'Clerestory' in key:
    if current and 'Clerestory' in key:
     g=9 if key.startswith('Far') else 6
     lamp(g,socket,6,cool,.38)
     dist=np.linalg.norm(pos-yUp(row[:3]),axis=2)
     pane=(dist<.26)&(sh['Team']<.02)&(sh['Lamp.ID']==0)
     emission[pane]=cool;group[pane]=g
    else:
     lamp(1,socket,6,warm,.44)
  for lane,point in enumerate(markers['thresholds']):
   pt=rel(yUp(point));thresholds.append(pt[:2])
   lamp(6 if lane==0 else 9,rel(yUp(markers['dorm'][lane])),10,cool if current else warm,1.08)
   if current:
    lamp(20 if lane else 19,rel(yUp(L['world'][('Far' if lane else 'Near')+'.Lamp'])),12,cool,.88)
  if current and state=='Damaged':
   hole=(sh['Room.ID']>0)&(sh['Room.ID']!=3)&(pos[:,:,2]<3.1)&(emission.sum(2)==0)
   group[hole]=np.where(pos[:,:,1][hole]<0,6,9)
   emission[hole]=np.array(cool)*.15
 else:
  oid=sh['OpticID'].astype('u1')
  # Warm headers acquire a cool local source during powered work. The
  # two jambs and floor strip have separate emergency supplies.
  if current:
   integration.factory(settings,state,angle,pos,oid,sh.get('Interior',np.zeros_like(oid)),L,lamp,rel,group,emission,role)
  else:
   for value,g,color in [(2,10,cool),(3,10,cool),(4,8,cool),(5,9,cool),(6,11,warm),(7,11,warm),(8,1,warm),(9,0,warm),(11,0,warm),(13,12,warm)]:
    take=oid==value
    emission[take]=color;group[take]=g
   for fixture in L['fixtures'][state]:
    label=fixture['node'];point=rel(fixture['world'])
    if 'pool' in label:
     k=int(label[-1]);lamp(11,point,7,warm,.39);lamp(13+(k-1)%2,point,7,cool,.61)
    elif '41 /' in label:lamp(8 if 'Left' in label else 9,point,7,cool,.84)
    elif 'Sill' in label:lamp(12,point,7,warm,.82,True)
    elif 'Landing' in label or '42 /' in label or 'access light' in label:lamp(0,point,10,warm,.72)
    elif 'Inspection' in label:lamp(10,point,9,cool,.40)
  if not angle and state=='Normal':
   require(set([4,5,6,7,13]).issubset(np.unique(oid)), 'factory optical groups')
  if not current and np.any(oid==13):lamp(12,rel(pos[oid==13].mean(0)),10,warm,1.1,True)
  fx=time['exhaust']
  for q in fx['chimney'][state]:vent(rel(q),.42)
  for q in fx['roof']['anchors'][int(state=='Damaged')]:vent(rel(q),.085,True)
  thresholds.append(rel(markers['thresholds'][0])[:2])
 if state!='Ruin':require(0<len(lamps)<=32 and len(thresholds)==[0,0,2,1][i],'circuit count')
 def byte(a):return np.rint(np.clip(a,0,1)*255).astype('u1')
 for n in ix['lod']:
  alpha=area(mask,n)
  factor=1/np.maximum(alpha,1e-8)
  def avg(a):return area(a*mask,n)*factor
  idx=representative(mask,n)
  atlas=np.zeros((2*n,2*n,4),'u1')
  for k in range(3):atlas[:n,:n,k]=byte(np.sqrt(avg(colors[:,:,k])))
  atlas[:n,:n,3]=byte(alpha)
  normals=np.stack([avg(normal[:,:,k]) for k in range(3)],axis=2)
  normals/=np.maximum(np.linalg.norm(normals,axis=2,keepdims=True),.00001)
  atlas[:n,n:,:3]=byte(.5+.5*normals);atlas[:n,n:,3]=byte(avg(height)/64)
  for k,a in enumerate([ao,rough,metal,team]):atlas[n:,:n,k]=byte(avg(a))
  # Keep each tiny indicator on its own circuit even in the lowest tier.
  best=np.zeros((n,n),'f')
  for g in np.unique(group):
   active=emission*((group==g)&(mask>0))[:,:,None]
   if not np.any(active):continue
   e=np.stack([avg(active[:,:,k]) for k in range(3)],2)
   strength=e.sum(2);sel=strength>best
   atlas[n:,n:,3][sel]=g;atlas[n:,n:,:3][sel]=byte(np.sqrt(e[sel]));best[sel]=strength[sel]
  for u in [0,n]:
   for v in [0,n]:atlas[u:u+n,v:v+n][alpha==0]=0
  if current and i==3 and state!='Ruin':
   # Preserve A/B ownership before the warm lenses are merged into their resting circuit.
   a,b=(area((oid==code)*mask,n) for code in (6,7))
   owners=np.where(atlas[n:,n:,3]==11,13+(b>a).astype('u1'),0).astype('u1')
   w.put(str(n)+'/header',owners)
  w.put(str(n)+'/atlas',atlas)
  w.put(str(n)+'/depth',np.where(alpha>.5,depth.take(idx),10000).astype('<f4'))
 return dict(basis=[*right[:2],*away[:2]],lamps=lamps,vents=vents,thresholds=thresholds)

def site_editions(records):
 names=tuple(record["building"] for record in records)
 for versions in (("T71","T69","T65","T34"),("T01",)*4,("T04",)*4,("T06",)*4,("T10",)*4):
  if names==tuple(name+"-"+v for name,v in zip(("ConstructionYard","Generator","Barracks","WarFactory"),versions)):
   return versions
 raise ValueError("unsupported or mixed four-building study")

def convert(root,lock,output):
 active=doc(lock);versions=site_editions(active['buildings'])
 page=review_page(root,versions)
 require(digest(page)==active['reviewSha256'],'active selection')
 items=review_items(root,page,versions)
 require(all(not b['issues'] and b['plan']==item['plan'] for b,item in zip(active['buildings'],items,strict=True)), 'invalid R0')
 require(not output.resolve().is_relative_to(lock.resolve().parent), 'keep output outside R0 evidence')
 require(not output.resolve().is_relative_to(root.resolve()), "keep output outside masters")
 require(len(active['buildings'])==len(items),'incomplete lock')
 markers={i:openings(active['buildings'][i]['building'],active['buildings'][i]['inventory'],lanes)
          for i,lanes in ((2,2),(3,1))}
 output.mkdir(exist_ok=False)
 report=[]
 for i,item in enumerate(items[1:],1):
  d=root/item['path']; record=active['buildings'][i]; inv=file_under(d,'SHA256SUMS.txt' if i==3 else 'Master/SHA256SUMS.txt')
  require(not record['issues'] and d.name==record['building'] and digest(inv)==record['inventory'] and record['plan']==item['plan'],'stale input')
  ix=doc(file_under(d,'Master/Relight/Index.json'));role=lambda k:file_under(d,ix['roles'][k])
  spec=doc(role('placement'));placement(item,spec,ix)
  v=ix['views'][0];a=spec['angles'][0];row=v['layers']['Normal'];ix['views'][0]['source']=ix['source']
  require(ix['lod']==[64*(i+1)*2**t for t in range(3)] and not v['degrees'] and ix['tickHz']==60,'scope')
  shell=decode(file_under(d,row['shell']),ix['source'])
  if 'position' in row:shell.update(decode(file_under(d,row['position']),ix['source']))
  require(set(shell)==set(ix['samples']['Normal']) and int(np.count_nonzero(shell['Coverage']))==record['coverage']['0/Normal'],'shell')
  out=output/d.name;out.mkdir()
  with Writer(out) as w:
   obj=mesh(i,role,w,shell)
   rig=surfaces(i,ix,role,shell,w,a['worldSpan'],markers.get(i))
   data=dict(asset=d.name,identity=record['inventory'],body=spec['body'],canvas=ix['source'],views=a['levels'],span=a['worldSpan'],projection=v['blenderToSourcePixel'],rig=rig,mesh=obj)
   w.finish(data)
  bank=out/'yard.r1a'
  with Bank(bank) as b:
   for key in b.arrays:b.get(key)
   require(b.meta['asset']==d.name,'mixed package')
   for n in ix['lod']:
    im=b.get(str(n)+'/atlas')
    require(im.shape==(2*n,2*n,4) and b.get(str(n)+'/depth').shape==(n,n) and im[:n,:n,3].max()==255,'tier shape')
   require(digest(inv)==record['inventory'] and checksums(d)==record['verifiedFiles'],'source changed')
   report.append(dict(asset=d.name,sha=digest(bank),size=bank.stat().st_size,faces=len(b.get('mesh/indices')),lamps=len(rig['lamps']),vents=len(rig['vents']),doors=rig['thresholds']))
  print(report[-1],flush=True)
 require(digest(page)==active['reviewSha256'],'selection changed')
 (output/'manifest.json').write_text(json.dumps(report,indent=2),'utf8')
if __name__=='__main__':
 parser=argparse.ArgumentParser(description=__doc__)
 for arg in ('structures','r0_lock','new_output'):
  parser.add_argument(arg,type=Path)
 args=parser.parse_args()
 convert(args.structures.resolve(),args.r0_lock.resolve(),args.new_output.resolve())
