// node tools/Import-ConstructionYard.cjs <T24 root or R13 directory>
// Convert the supplied sheets to random-access material patches. Never execute
// scripts from the art directory. The game reads only its private library.
'use strict';
const fs=require('node:fs'), path=require('node:path'), zlib=require('node:zlib');
const {createHash,randomUUID}=require('node:crypto');
const check=(ok,why)=>{if(!ok) throw Error(why)};
check(process.argv[2],'Expected the release directory');
const source=fs.realpathSync(process.argv[2]);
const modern=fs.existsSync(path.join(source,'Sheets-1024x1024'));
const tiers=modern?[1024,512,256]:[1024];
const assets=path.join(__dirname,'../assets'), prefix='structures/yard/';
const stage=path.join(assets,'structures','yard-'+randomUUID());
const sha=b=>createHash('sha256').update(b).digest('hex').toUpperCase();
function importTier(size) {
const folder=size+'x'+size;
const root=modern?path.join(source,'Sheets-'+folder):source;
const dir=fs.existsSync(path.join(root,'ConstructionYard/Lights.json'))?'ConstructionYard/':'';
const target=modern?path.join(stage,folder):stage;
fs.mkdirSync(target,{recursive:true});
const sums=new Map(fs.readFileSync(path.join(root,'SHA256SUMS.txt'),'utf8').trim().split(/\r?\n/).map(line=>{
    const [,digest,name]=line.match(/^([\da-f]{64})  (.+)$/i);
    return [name.replace(/^ConstructionYard\//,''),digest.toUpperCase()];
}));
function read(name) {
    check(/^[\w./-]+$/.test(name) && !name.includes('..') && !name.startsWith('/'),name);
    const file=modern && name.startsWith('Icons/')?path.join(source,name):
        path.join(root,/^(Manifest.json|LICENSE.txt)$/.test(name)?'':dir,name);
    const bytes=fs.readFileSync(file);
    check(sha(bytes)===sums.get(name),'Asset checksum '+name);
    return bytes;
}
const json=name=>JSON.parse(read(name));
const manifest=json('Manifest.json'), art=manifest.buildings.ConstructionYard;
check(manifest.fps===30 && art.canvas.join()===[size,size].join() && art.anchorPx.join()===[size/2,size/2].join(),'Yard layout');
const lights=json('Lights.json');
check(lights.fixed.length===6 && lights.blink.gains.length===30 && lights.tracks.length===360,'Lamp tracks');
// Export both the bulb position and where it points. The crane light moves
// independently of the stationary floodlight over the assembly pad.
const sockets=['Walk','Stores','Service','Foot','WalkFront','Gate'].map(id=>lights.fixed.find(p=>p.key===id));
check(sockets.every(Boolean),'Unknown yard lights');
const aim=p=>[...p.screen,...p.axisOnPlane.planePx];
const rig=[modern?'Yard-T24':'Yard-2',lights.blink.gains.join(' ')];
if(modern) {
    check(manifest.release==='24' && manifest.storage==='Sheets' && lights.cool.fps===30 &&
          lights.cool.synchronous && lights.cool.requiresMainPower && lights.cool.gains.length===14 &&
          lights.cool.states.join()==='Normal,Damaged' && lights.cool.pulseTicks===6 && lights.cool.gapTicks===8 &&
          lights.cool.gains.every((x,i)=>i<6?x>0 && x<=1:x===0),'Unexpected entrance clock');
    rig.push(lights.cool.gains.join(' '));
}
rig.push(...[...sockets,lights.flood].map(p=>aim(p).join(' ')));
for(const t of lights.tracks)
    rig.push([...t.beacon.screen,...aim(t.crane),...t.weld.screen,t.weld.gain].join(' '));

// Only 8-bit, non-interlaced grayscale, RGB or RGBA data is accepted. Preserve
// raw channel values for signed deltas, even in transparent parts of a sheet.
function png(name) {
    const b=read(name),w=b.readUInt32BE(16),h=b.readUInt32BE(20),c=({0:1,2:3,6:4})[b[25]];
    check(b.readUInt32BE()===0x89504e47 && b[24]===8 && c && !b[28] &&
        w>0 && h>0 && w<=4096 && h<=4096,'PNG format '+name);
    const parts=[];
    for(let i=8;i<b.length;) {
        const n=b.readUInt32BE(i);
        check(i+n+12<=b.length,'PNG size');
        if(b.toString('ascii',i+4,i+8)==='IDAT') parts.push(b.subarray(i+8,i+8+n));
        i+=n+12;
    }
    const pitch=w*c, limit=(pitch+1)*h;
    const raw=zlib.inflateSync(Buffer.concat(parts),{maxOutputLength:limit});
    check(raw.length===limit,'Scanlines');
    const data=Buffer.alloc(pitch*h);
    for(let y=0;y<h;y++) {
        let i=y*(pitch+1),j=y*pitch;
        const f=raw[i++]; check(f<=4,'PNG filter');
        if(!f) { raw.copy(data,j,i,i+pitch); continue; }
        for(let x=0;x<pitch;x++,i++,j++) {
            const l=x<c?0:data[j-c],u=y?data[j-pitch]:0,d=x<c||!y?0:data[j-pitch-c];
            let v=f===1?l:f===2?u:(u+l)>>1;
            if(f===4) {
                const a=Math.abs(u-d),b=Math.abs(l-d),z=Math.abs(u+l-2*d);
                v=a<=b&&a<=z?l:b<=z?u:d;
            }
            data[j]=raw[i]+v;
        }
    }
    return {w,h,c,data};
}
const N=modern?size*size:512*512,depth=modern?21:17;
const channels={Off:4,Power:3,TeamColor:1,Beacon:3,Weld:3,WeldSubtract:3};
const offsets={Off:0,Power:4,TeamColor:7,Beacon:8,Weld:11,WeldSubtract:14};
if(modern) {
    Object.assign(channels,{Cool:3,CoolMask:1});
    Object.assign(offsets,{Cool:17,CoolMask:20});
}
function patch(dest,label,d,sheet) {
    const {w,h,c,data}=sheet;
    const [x,y,a,b]=d.rect,[u,v]=d.at;
    const delta=d.op==='add'||d.op==='subtract', erase=d.op==='eraseOff';
    // WeldSubtract is a replacement plane in its own right, not a fan delta.
    const key=erase?'Off':delta?label.replace(/(Add|Subtract)$/,''):label;
    const depth=channels[key],pixels=dest[key];
    check([x,y,a,b,u,v].every(Number.isInteger) && a>0 && b>0 && d.size.join()===[a,b].join() &&
        x>=0 && y>=0 && x+a<=w && y+b<=h && u>=0 && v>=0 && u+a<=size && v+b<=size &&
        pixels && (delta?c===3:erase?c===1:c===depth),'Patch '+label);
    for(let r=0;r<b;r++) {
        let i=((y+r)*w+x)*c,j=((v+r)*size+u)*depth;
        if(d.op==='replace') data.copy(pixels,j,i,i+a*c);
        else if(delta) {
            const k=d.op==='add'?1:-1;
            for(let t=0;t<a;t++,i+=c,j+=depth) {
                pixels[j]+=k*data[i]; pixels[j+1]+=k*data[i+1]; pixels[j+2]+=k*data[i+2];
            }
        } else if(erase) {
            for(let t=0;t<a;t++,i++,j+=4) if(data[i]) pixels.fill(0,j,j+4);
        } else {
            check(d.op==='copyVisible' && c===4,'Patch op');
            for(let t=0;t<a;t++,i+=4,j+=4) if(data[i+3]) pixels.writeUInt32LE(data.readUInt32LE(i),j);
        }
    }
}
// Resolve replacement, visibility and erasure at native scale. Filter only
// the final planes, with an alpha-weighted surface to avoid dark fringes.
function filter(input,key,out,fan=false) {
    const c=channels[key];
    let j=offsets[key]*N;
    for(let y=0;y<size;y+=2) for(let x=0;x<size;x+=2) {
        const a=(y*size+x)*c,b=a+c,d=a+size*c,e=d+c;
        if(key==='Off' && !fan) {
            const p=input[a+3],q=input[b+3],r=input[d+3],s=input[e+3],sum=p+q+r+s;
            for(let k=0;k<3;k++) out[j++]=sum?Math.round((input[a+k]*p+input[b+k]*q+input[d+k]*r+input[e+k]*s)/sum):0;
            out[j++]=(sum+2)>>2;
        } else for(let k=0;k<c;k++) {
            const t=Math.round((input[a+k]+input[b+k]+input[d+k]+input[e+k])/4);
            if(fan) out[j+(t<0?7*N:0)]=Math.min(255,Math.abs(t));
            else out[j]=t;
            j++;
        }
    }
}
// A patch is a list of little-endian byte ranges (offset, length, payload).
// Coalesce short gaps. Skip identical frames without dropping their time.
const out=Buffer.allocUnsafe(depth*N*2+32);
function runs(data,base,spans) {
    let n=0,start=-1,last=0;
    function flush() {
        n=out.writeUInt32LE(start,n); n=out.writeUInt32LE(last+1-start,n);
        n+=data.copy(out,n,start,last+1); start=-1;
    }
    for(const [begin,end] of spans) for(let i=begin;i<end;i++) if(data[i]!==base[i]) {
        if(start>=0 && i-last>9) flush();
        if(start<0) start=i;
        last=i;
    }
    if(start>=0) flush();
    return out.subarray(0,n);
}

function convert(state,sky) {
    const folder=state+'/'+sky+'/',live=state!=='Ruin';
    const images=new Map(),base={},baseBytes=Buffer.alloc(depth*N);
    const sheet=name=>{
        check(name.startsWith(folder+'Sheets/'),name);
        if(!images.has(name)) images.set(name,png(name));
        return images.get(name);
    };
    for(const [key,c] of Object.entries(channels)) {
        const im=png(folder+key+'.png');
        check(im.w===size && im.h===size && im.c===c,'Base '+key);
        base[key]=im.data;
        if(modern) im.data.copy(baseBytes,offsets[key]*N);
        else filter(im.data,key,baseBytes);
    }
    function frames(name,n) {
        const clip=json(folder+name+'.json');
        check(clip.count===n && clip.frames.length===n && clip.loop && clip.fps===30 &&
            (n===360 || (clip.rpm===60 && (!modern || clip.direction==='counterclockwise'))),'Unexpected track '+name);
        return clip.frames.map((f,i)=>{check(f.index===i,'Frame sequence');return f.layers});
    }
    const file=path.join(target,state+sky+'.bin');
    const fd=fs.openSync(file,'wx');
    const header=Buffer.alloc(4+392*4); header.write(modern?'CY02':'CY01');
    let pos=header.length,index=4;
    function append(bytes) {
        index=header.writeUInt32LE(pos,index);
        check(fs.writeSync(fd,bytes,0,bytes.length,pos)===bytes.length,'Short write');
        pos+=bytes.length;
    }
    try {
        append(baseBytes);
        if(live) {
            const frame=Buffer.from(baseBytes);
            for(const layers of frames('Work',360)) {
                const current={},ranges={};
                for(const [key,d] of Object.entries(layers)) {
                    // The game uses projected lamp coordinates for the light map.
                    if(['Emissive','BeaconMask','WeldMask'].includes(key)) continue;
                    const plane=key==='Erase'?'Off':key;
                    if(modern) {
                        // Keep the native planes, including the gate lamps behind the crane.
                        const offset=offsets[plane]*N,c=channels[plane];
                        check(c,'Unexpected channel '+key);
                        current[plane]??=frame.subarray(offset,offset+c*N);
                        const begin=offset+d.at[1]*size*c,end=begin+d.size[1]*size*c;
                        const prev=ranges[plane]||[begin,end];
                        ranges[plane]=[Math.min(begin,prev[0]),Math.max(end,prev[1])];
                    } else current[plane]??=Buffer.from(base[plane]);
                    patch(current,key,d,sheet(d.sheet));
                }
                if(!modern) for(const [key,data] of Object.entries(current)) filter(data,key,frame);
                const spans=modern?Object.values(ranges).sort((a,b)=>a[0]-b[0]):[[0,frame.length]];
                append(runs(frame,baseBytes,spans));
                for(const [begin,end] of spans) baseBytes.copy(frame,begin,begin,end);
            }
            images.clear();
            const fans=['Fan1','Fan2','Fan3'].map(k=>frames(k,30));
            const delta={Off:new Int16Array(4*size*size),Power:new Int16Array(3*size*size)};
            const zero=Buffer.alloc(14*N),changes=Buffer.alloc(14*N);
            for(let t=0;t<30;t++) {
                changes.fill(0); delta.Off.fill(0); delta.Power.fill(0);
                for(const fan of fans) for(const [key,d] of Object.entries(fan[t]))
                    patch(delta,key,d,sheet(d.sheet));
                for(const [key,data] of Object.entries(delta)) {
                    if(!modern) filter(data,key,changes,true);
                    else for(let i=0,offset=offsets[key]*N;i<data.length;i++) {
                        const value=data[i];
                        if(value) changes[offset+i+(value<0?7*N:0)]=Math.min(255,Math.abs(value));
                    }
                }
                append(runs(changes,zero,[[0,changes.length]]));
            }
        }
        while(index<header.length) index=header.writeUInt32LE(pos,index);
        check(fs.writeSync(fd,header,0,header.length,0)===header.length,'Index');
    } finally { fs.closeSync(fd); }
    console.log(folder,state,sky,pos);
}

for(const state of ['Normal','Damaged','Ruin']) for(const sky of ['Day','Night']) convert(state,sky);
for(const dim of modern?[64,128,256]:[128]) {
    const dest=modern?path.join(stage,'Icons',String(dim)):stage;
    fs.mkdirSync(dest,{recursive:true});
    for(const name of ['icon.png','TeamColor.png']) {
        const key='Icons/'+dim+'/'+name,im=png(key);
        check(im.w===dim && im.h===dim,'Icon size');
        if(size===1024) fs.writeFileSync(path.join(dest,name),read(key));
    }
}
if(size===1024) {
    fs.writeFileSync(path.join(stage,'LICENSE.txt'),read('LICENSE.txt'));
    fs.writeFileSync(path.join(stage,'rig.txt'),rig.join('\n')+'\n');
} else {
    const master=fs.readFileSync(path.join(stage,'rig.txt'),'utf8').split('\n');
    check(rig.every((line,i)=>i<3?line===master[i]:line.split(' ').every((v,j)=>{
        const reference=Number(master[i].split(' ')[j]);
        return Math.abs(Number(v)*(j===8?1:1024/size)-reference)<.01;
    })),'Inconsistent animation tracks at '+size);
}
}
const inventory=path.join(assets,'SHA256SUMS'), live=path.join(assets,'structures/yard');
const list=fs.readFileSync(inventory,'utf8').trim().split(/\r?\n/);
const former=list.filter(line=>line.slice(66).startsWith(prefix));
function paths(base,sub='') {
    return fs.readdirSync(path.join(base,sub),{withFileTypes:true}).flatMap(item=>{
        const name=sub+item.name;
        check(!item.isSymbolicLink() && (item.isFile()||item.isDirectory()),'Unexpected yard entry');
        return item.isDirectory()?paths(base,name+'/'):[name];
    });
}
if(fs.existsSync(live)) {
    const names=paths(live);
    check(former.length===names.length && names.every(f=>former.includes(sha(fs.readFileSync(path.join(live,f)))+'  '+prefix+f)),
          'Preserve changed or untracked yard files');
} else check(!former.length,'Missing installed yard');
for(const size of tiers) importTier(size);
const newList=list.filter(line=>!former.includes(line));
for(const name of paths(stage).sort())
    newList.push(sha(fs.readFileSync(path.join(stage,name)))+'  '+prefix+name);
check(fs.readFileSync(inventory,'utf8').trim().split(/\r?\n/).join('\n')===list.join('\n'),'Inventory changed during import');
fs.writeFileSync(stage+'.txt',newList.join('\n')+'\n');
const backup=path.join(__dirname,'../local-data/yard-backup-'+randomUUID());
if(former.length) {
    fs.mkdirSync(path.dirname(backup),{recursive:true});
    fs.renameSync(live,backup);
}
try {
    fs.renameSync(stage,live);
    fs.renameSync(stage+'.txt',inventory);
} catch(e) {
    if(!fs.existsSync(stage)) fs.renameSync(live,stage);
    if(former.length) fs.renameSync(backup,live);
    throw e;
}
console.log('Yard installed. Private inventory:',newList.length);
