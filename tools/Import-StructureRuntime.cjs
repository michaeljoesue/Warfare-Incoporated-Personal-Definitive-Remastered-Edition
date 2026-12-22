'use strict';
// Read only the data files consumed by the game. Never run a release's scripts.
const fs=require('node:fs'),path=require('node:path');
const {createHash,randomUUID}=require('node:crypto');
const check=(ok,why)=>{if(!ok) throw Error(why)};
const formats={
    generator:['Generator','Generator-R21',2,74,[128,256,512],{Rotor:60}],
    yard:['ConstructionYard','Yard-T24 / CY02',4,144,[256,512,1024],{Work:360,Idle:30}],
    barracks:['Barracks','Barracks-T40',3,111,[192,384,768],{Idle:1,Production:108,Dispatch:63,DispatchQueued:63}]
};
function inventory(data) {
    const rows=new Map();
    for(const line of data.toString('utf8').trim().split(/\r?\n/)) {
        const m=/^([a-fA-F0-9]{64})  (.+)$/.exec(line);
        check(m && !rows.has(m[2]),'Malformed or duplicate inventory entry');
        rows.set(m[2],m[1].toLowerCase());
    }
    return rows;
}
function checked(root,rows,name) {
    const file=path.join(root,name);
    const stat=fs.lstatSync(file);
    check(rows.has(name) && stat.isFile() && stat.size>0 && stat.size<=320*1024*1024,'Unexpected file '+name);
    const data=fs.readFileSync(file);
    check(createHash('sha256').update(data).digest('hex')===rows.get(name),'Changed asset '+name);
    return data;
}
function files(key,sizes) {
    const result=['LICENSE.txt'];
    if(key!=='generator') result.push('rig.txt');
    for(const n of sizes) {
        const dir=n===512 && key==='generator'?'':n+'x'+n+'/';
        if(key==='generator') for(const file of ['rig.txt','Lights.json','LampWeights/Normal.png','LampWeights/Damaged.png'])
            result.push(dir+file);
        for(const state of ['Normal','Damaged','Ruin']) for(const sky of ['Day','Night']) {
            if(key!=='generator') {
                result.push(dir+state+sky+'.bin');
                continue;
            }
            const base=dir+state+'/'+sky+'/';
            for(const layer of ['Off','Power','TeamColor','Emissive','Beacon','BeaconMask','Cool','CoolMask'])
                result.push(base+layer+'.png');
            if(state==='Ruin') continue;
            result.push(base+'Rotor.json');
            for(const layer of ['Off','Power','Emissive']) result.push(base+'Sheets/Rotor/'+layer+'/0000.png');
        }
    }
    return result;
}
function importRuntime(key,source) {
    check(Object.hasOwn(formats,key),'Unknown runtime');
    const [building,format,cells,span,sizes,actions]=formats[key];
    const root=inventory(fs.readFileSync(path.join(source,'SHA256SUMS.txt')));
    const pkg=JSON.parse(checked(source,root,'Package.json').toString('utf8'));
    const prefix='structures/'+key;
    check(pkg.building===building && pkg.engineFormat===format && pkg.runtime==='Runtime/assets/'+prefix &&
          pkg.cells.length===2 && pkg.cells.every(v=>v===cells) && pkg.span===span &&
          pkg.angle===52 && pkg.projection==='orthographic' && pkg.fps===30 && pkg.bakedGroundShadow===false &&
          Object.entries(actions).every(([track,n])=>pkg.actions[track]===n),'Incompatible '+building+' package');
    if(key==='yard' && (pkg.packageRevision==='T48' || pkg.animationMap)) {
        // The native player implements this exact CY02 timeline. Never execute
        // the release's inspector or silently ignore a changed animation map.
        const name='Runtime/YardCycle.json';
        check(pkg.animationMap===name && pkg.playbackRate===30,'Missing yard cycle');
        const map=JSON.parse(checked(source,root,name).toString('utf8'));
        check(map.format===format && map.building===building && map.fps===30 &&
              map.frameBase===0 && map.rangeEnd==='inclusive' &&
              map.dryExitByOffset.length===120,'Incompatible yard cycle');
        for(const [clip,track,first,last,loop] of [
            ['Idle','Idle',0,29,true],['Start','Work',0,149,false],
            ['Weld','Work',150,269,true],['Finish','Work',270,359,false]
        ]) for(const c of [pkg.clips[clip],map.clips[clip]]) {
            check(c.track===track && c.first===first && c.last===last && c.loop===loop &&
                  c.length===last-first+1,'Incompatible yard clip '+clip);
        }
        // Same length-prefixed frame sequence as the native regression test.
        let signature=2166136261;
        for(const path of map.dryExitByOffset) {
            check(Array.isArray(path) && path.length<=37 &&
                  path.every(f=>Number.isInteger(f) && f>=150 && f<270),'Invalid dry exit');
            for(const value of [path.length,...path]) signature=Math.imul(signature^value,16777619)>>>0;
        }
        check(signature===4257235508,'Unsupported yard withdrawal paths');
        console.log('CY02: Start / Weld / Finish, 120 withdrawal paths verified');
    }
    const rows=inventory(checked(source,root,'Runtime/SHA256SUMS-'+key+'.txt'));
    const required=files(key,sizes);
    check(rows.size===required.length,'Unexpected runtime inventory');
    const stage=path.join(__dirname,'../assets/structures',key+'-'+randomUUID());
    require('./InstallStructure.cjs')(key,stage,()=>{
        // Only fixed paths from the engine schema can be copied to the private library.
        for(const file of required) {
            const data=checked(path.join(source,'Runtime/assets'),rows,prefix+'/'+file);
            if(file.endsWith('rig.txt')) check(data.toString('utf8').split(/\r?\n/,1)[0]===format.split(' ')[0],'Invalid rig');
            const dest=path.join(stage,file);
            fs.mkdirSync(path.dirname(dest),{recursive:true});
            fs.writeFileSync(dest,data,{flag:'wx'});
        }
    });
}
module.exports=importRuntime;
if(require.main===module) importRuntime(process.argv[2],fs.realpathSync(process.argv[3]));
