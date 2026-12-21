// node tools/Import-Barracks.cjs <Barracks T38 directory>
// Unpack the left (Near) wing at import time. The client needs no external
// art directory, JSON parser or script engine.
'use strict';
const fs=require('node:fs'),path=require('node:path');
const {createHash,randomUUID}=require('node:crypto');
const check=(ok,msg)=>{if(!ok) throw Error(msg)};
const source=fs.realpathSync(process.argv[2]);
const stage=path.join(__dirname,'../assets/structures','barracks-'+randomUUID());
const sha=b=>createHash('sha256').update(b).digest('hex').toLowerCase();
function tier(n) {
    const folder=n+'x'+n,root=path.join(source,folder);
    const files=new Map(fs.readFileSync(path.join(root,'SHA256SUMS.txt'),'utf8').trim().split(/\r?\n/).map(line=>{
        const [,hash,name]=line.match(/^([a-f0-9]{64})  (.+)$/i);
        return [name.replace(/^Barracks\//,''),hash.toLowerCase()];
    }));
    const dir=fs.existsSync(path.join(root,'Barracks/Lights.json'))?'Barracks':'';
    function read(name) {
        check(/^[\w][\w./-]*$/.test(name)&&!name.includes('..')&&files.has(name),'Unknown file '+name);
        const p=path.join(name.startsWith('Icons/')?source:root,
            /^(Manifest\.json|LICENSE\.txt|Icons\/)/.test(name)?'':dir,name);
        const b=fs.readFileSync(p);
        check(sha(b)===files.get(name),'Checksum '+name);
        return b;
    }
    const png=require('./StructurePng.cjs').bind(null,read);
    const meta=JSON.parse(read('Manifest.json')),art=meta.buildings.Barracks;
    check(meta.packageRevision==='T38' && meta.fps===30 && meta.patchDefault==='addWrap' &&
          art.canvas.join()===[n,n].join() && art.anchorPx.join()===[n/2,n/2].join(),'T38 layout');
    const lights=JSON.parse(read('Lights.json'));
    check(lights.backup.layer==='Battery' && !lights.backup.requiresMainPower,'Door reader battery');
    const dest=path.join(stage,folder);
    fs.mkdirSync(dest,{recursive:true});
    if(n===512) {
        for(const dim of [64,128,256]) for(const file of ['icon.png','TeamColor.png']) {
            const key='Icons/'+dim+'/'+file,im=png(key);
            check(im.w===dim && im.h===dim,'Icon size');
            fs.mkdirSync(path.dirname(path.join(stage,key)),{recursive:true});
            fs.writeFileSync(path.join(stage,key),read(key));
        }
        fs.writeFileSync(path.join(stage,'LICENSE.txt'),read('LICENSE.txt'));
        fs.writeFileSync(path.join(stage,'rig.txt'),'Barracks-T38\n');
    }
    const pixels=n*n;
    for(const state of ['Normal','Damaged','Ruin']) for(const sky of ['Day','Night']) {
        const key=state+'/'+sky+'/',output=path.join(dest,state+sky+'.bin');
        const fd=fs.openSync(output,'wx');
        const write=b=>check(fs.writeSync(fd,b)===b.length,'Short write');
        const word=v=>{const buf=Buffer.alloc(4);buf.writeUInt32LE(v);write(buf)};
        const sheetCache=new Map();
        function plane(d,c) {
            const data=Buffer.alloc(pixels*c);
            if(!d) return data;
            if(!sheetCache.has(d.sheet)) sheetCache.set(d.sheet,png(d.sheet));
            const im=sheetCache.get(d.sheet),[x,y,w,h]=d.rect,[u,v]=d.at;
            check(d.op==='addWrap' && im.c===c && d.size.join()===[w,h].join() &&
                  [x,y,w,h,u,v].every(Number.isInteger) && w>0 && h>0 && x>=0 && y>=0 &&
                  x+w<=im.w && y+h<=im.h && u>=0 && v>=0 && u+w<=n && v+h<=n,'Invalid patch');
            for(let j=0;j<h;j++){
                const p=((y+j)*im.w+x)*c;
                im.data.copy(data,((v+j)*n+u)*c,p,p+w*c);
            }
            return data;
        }
        // Store only rows with changes, in pixel coordinates. Deltas always
        // apply to the original base, never to the previous frame.
        function spans(buf,c) {
            if(!buf) { word(0); return; }
            const rows=[],zero=Buffer.alloc(n*c);
            let bytes=0;
            for(let y=0;y<n;y++) {
                const start=y*n*c;
                if(buf.compare(zero,0,n*c,start,start+n*c)===0) continue;
                let x=0,end=n*c;
                while(!buf[start+x]) x++;
                while(!buf[start+end-1]) end--;
                const p=y*n+Math.floor(x/c),len=y*n+Math.ceil(end/c)-p;
                const header=Buffer.alloc(8);
                header.writeUInt32LE(p);header.writeUInt32LE(len,4);
                rows.push(header,buf.subarray(p*c,(p+len)*c));
                bytes+=8+len*c;
            }
            word(bytes);
            if(bytes)write(Buffer.concat(rows,bytes));
        }
        try {
            word(n);
            const base={};
            for(const [id,c] of [['Off',4],['On',4],['TeamColor',1]]) {
                const im=png(key+id+'.png');
                check(im.w===n&&im.h===n&&im.c===c,'Base '+key+id);
                write(base[id]=im.data);
            }
            if(state==='Ruin') continue;
            let dorm;
            for(const [action,count] of [['Production',108],['Dispatch',63]]) {
                const clip=JSON.parse(read(key+action+'.json'));
                check(clip.count===count && clip.frames.length===count && clip.loop===(action==='Production'),'Clip '+action);
                const production=action==='Production';
                // The supplied window fades at both ends of the loop and is
                // absent from Dispatch. Hold its full sample west of the
                // card reader. Retain the original pulse and sliding doors.
                if(production) dorm=plane(clip.frames[30].layers.NearOn,3);
                for(const frame of clip.frames) {
                    const q=frame.layers,lit=plane(q.NearOn,3);
                    for(let y=0;y<n;y++) for(let x=0;x<232*n/512;x++) {
                        const p=y*n+x;
                        for(let c=0;c<3;c++){
                            const i=p*3+c,b=base.On[4*p+c];
                            if(production)lit[i]=dorm[i];
                            else if(dorm[i]) {
                                const value=((b+lit[i])&255)+((b+dorm[i])&255)-b;
                                lit[i]=Math.min(255,Math.max(0,value))-b;
                            }
                        }
                    }
                    spans(q.NearOff&&plane(q.NearOff,3),3);
                    spans(lit,3);
                    spans(q.NearTeamColor&&plane(q.NearTeamColor,1),1);
                    spans(q.NearBattery&&plane(q.NearBattery,3),3);
                }
                sheetCache.clear();
            }
        } finally { fs.closeSync(fd); }
    }
    console.log('Verified',folder);
}
require('./InstallStructure.cjs')('barracks',stage,()=>[512,256,128].forEach(tier));
