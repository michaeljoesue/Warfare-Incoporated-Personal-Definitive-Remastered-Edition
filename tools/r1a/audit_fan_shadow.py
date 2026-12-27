"""Private geometric check of the stationary roof and rotating fan shadow.
Independent Blender-space projection into shadow cells. Omit other moving parts.
The ground occupancy and capped penumbra inputs are checked separately.
"""
import sys
from pathlib import Path
from bank import Bank
import numpy as np
from hashlib import sha256
from calibration import yard_release
release=yard_release(sha256(Path(sys.argv[1]).read_bytes()).hexdigest())
if release not in ("ConstructionYard-T71","ConstructionYard-T01"):
    raise ValueError("wrong input")
b=Bank(Path(sys.argv[1]));m=b.meta;rig=m['rig']; get=b.get
assert m["asset"]==release and m["levels"]==[256,512,1024]


cam=np.array(m["projection"],dtype='f');axis=np.array(rig['basis'],dtype='f').reshape(2,2);n=m["canvas"]
scale=np.hypot(*cam[0,:2])/n
anchor=np.array(m['views'][0]['anchor'],'f')/256
bias=74+(cam[:,3]/n-anchor)*m['span']
def foot(q):
 xy=q[:,:2]@axis.T*np.array([1,-.78801075],'f')*scale*m['span']+bias
 return np.c_[xy,np.maximum(0,(q[:,2]+.033)*scale*m['span'])]
static=foot(get('caster/position'))
def caster(points,t):
    p0,p1,p2=(points[t[:,i]] for i in range(3))
    u,v=p1-p0,p2-p0;den=u[:,0]*v[:,1]-u[:,1]*v[:,0]
    lo=np.maximum(0,np.minimum(np.minimum(p0,p1),p2)[:,:2].astype(int))
    hi=np.minimum(147,np.maximum(np.maximum(p0,p1),p2)[:,:2].astype(int))
    size=np.maximum(0,hi-lo+1)
    total=size[:,0]*size[:,1]*(abs(den)>.0001)
    i=np.repeat(np.arange(len(t)),total)
    off=np.arange(len(i))-np.repeat(total.cumsum()-total,total)
    xy=lo[i]+np.stack((off%size[i,0],off//size[i,0]),axis=1)
    x,y=(xy.astype('f')+.5-p0[i,:2]).T
    s=(x*v[i,1]-y*v[i,0])/den[i];r=(y*u[i,0]-x*u[i,1])/den[i]
    inside=(s>=0)&(r>=0)&(s+r<=1)
    z=p0[i,2]+s*u[i,2]+r*v[i,2]
    out=np.zeros((148,148),'f')
    np.maximum.at(out,(xy[inside,1],xy[inside,0]),np.ceil(z[inside]))
    return (out,xy[inside],z[inside])
shell,ss,zz=caster(static,get('caster/indices'))
moving=get('mesh/position');tri=get('mesh/indices');objects=get('mesh/object')
fan_ids=get('fan/objects'); mats=get('fan/matrices')
fanTri=tri[np.isin(objects[tri[:,0]],fan_ids)]
data=np.zeros_like(moving)
res=[]
for tick in range(60):
 for i,key in enumerate(fan_ids):
  p=objects==key
  data[p]=foot(moving[p]@mats[tick,i,:,:3].T+mats[tick,i,:,3])
 fan=caster(data,fanTri)[0]
 j,k=data[:,:2].astype(int).T
 np.maximum.at(fan,(k,j),np.ceil(data[:,2]))
 hit=fan>shell+1
 res.append(np.where(hit,fan,0))
arr=np.array(res)
print('blade casters',np.count_nonzero(arr,axis=(1,2)).min(),np.count_nonzero(arr,axis=(1,2)).max(),'cells that change',np.count_nonzero(np.ptp(arr,axis=0)), 'max height',arr.max())
low=np.full(shell.shape,65535,dtype=int)
np.minimum.at(low,(ss[:,1],ss[:,0]),np.floor(zz).astype(int))
# 31 sun angles, both horizontal and vertical alignments of the 2px grid.
samples=[]
for level in m["levels"]:
 x=np.arange(64,dtype=int)
 x=(2*x+1)*148//128
 j=np.minimum(level-1,((x+.5)*level/m["span"]).astype(int))
 index=np.ix_(j,j)
 height=get(str(level)+'/shell/World.Z').astype('f').reshape(level,level)[index]
 valid=(get(str(level)+'/shell/Coverage').astype('f').reshape(level,level)[index]*255+.5).astype(int)>=108
 z8=(np.maximum(0.,(height+.033)*scale*m['span'])*255/64+.5).clip(0,255).astype(int)
 z=(z8*64/255+.5).astype(int)
 xx,yy=np.meshgrid(x,x)
 samples.append((xx[valid]+74-round(anchor[0]*m['span']),yy[valid]+74-round(anchor[1]*m['span']),z[valid]))
for h in np.arange(1,32)/16:
 s,e=np.sin(h*np.pi/2),np.cos(h*np.pi/2)
 dx,dy=-e/np.sqrt(s*s+.128*1.1936),.78801*.44/np.sqrt(s*s+.128*1.1936)
 per=[]
 for bx in [0,1]:
  for by in [0,1]:
   def loc(y,x,z):
    return (np.floor((x+.5+bx+dx*z)/2)+100).astype(int)+210*(np.floor((y+.5+by+dy*z)/2)+100).astype(int)
   y,x=np.nonzero(shell)
   hi=shell[y,x];lo=low[y,x];steps=np.ceil((hi-lo)*max(abs(dx),abs(dy))).astype(int)
   a=np.repeat(np.arange(len(y)),steps+1)
   dz=(hi-lo)/np.maximum(steps,1)
   sz=hi[a]-dz[a]*(np.arange(len(a))-np.repeat(steps.cumsum()+np.arange(len(y))-steps,steps+1))
   staticZ=np.zeros(210*210)
   np.maximum.at(staticZ,loc(y[a],x[a],sz),sz)
   maps=[]
   for f in arr:
    z=staticZ.copy();y0,x0=np.nonzero(f)
    np.maximum.at(z,loc(y0,x0,f[y0,x0]),f[y0,x0])
    maps.append(z)
   maps=np.stack(maps)
   receiver=[]
   for xx,yy,z in samples:
    r=loc(yy+.61566148*z,xx,z)
    occluded=maps[:,r]>z[None,:]+4
    receiver.append(int((occluded.any(0)!=occluded.all(0)).sum()))
   per.append([*receiver,np.count_nonzero(np.any(maps>0.,axis=0)!=np.all(maps>0.,axis=0)),np.count_nonzero(np.ptp(np.minimum(26,maps),axis=0)),np.count_nonzero(np.ptp(maps,axis=0))])
 changes=np.max(per,axis=0)
 print(h,changes.tolist())
 if np.any(changes[:5]): raise ValueError("fan altered the static receivers or ground shadow")
