'use strict';
const fs=require('node:fs'), path=require('node:path');
const {createHash,randomUUID}=require('node:crypto');
const sha=b=>createHash('sha256').update(b).digest('hex').toUpperCase();
const check=(ok,why)=>{if(!ok) throw Error(why)};
// Reject changes to private assets before switching a complete staged pack.
module.exports=function install(key,stage,convert) {
check(['generator','yard','barracks'].includes(key),'Unknown structure');
const assets=path.join(__dirname,'../assets'),prefix='structures/'+key+'/';
const inventory=path.join(assets,'SHA256SUMS'), live=path.join(assets,'structures',key);
const list=fs.readFileSync(inventory,'utf8').trim().split(/\r?\n/);
const former=list.filter(line=>line.slice(66).startsWith(prefix));
function paths(base,sub='') {
    return fs.readdirSync(path.join(base,sub),{withFileTypes:true}).flatMap(item=>{
        const name=sub+item.name;
        check(!item.isSymbolicLink() && (item.isFile()||item.isDirectory()),'Unexpected structure entry');
        return item.isDirectory()?paths(base,name+'/'):[name];
    });
}
if(fs.existsSync(live)) {
    const names=paths(live);
    check(former.length===names.length && names.every(f=>former.includes(sha(fs.readFileSync(path.join(live,f)))+'  '+prefix+f)),
          'Preserve changed or untracked structure files');
} else check(!former.length,'Missing installed structure');
convert();
const newList=list.filter(line=>!former.includes(line));
for(const name of paths(stage).sort())
    newList.push(sha(fs.readFileSync(path.join(stage,name)))+'  '+prefix+name);
check(fs.readFileSync(inventory,'utf8').trim().split(/\r?\n/).join('\n')===list.join('\n'),'Inventory changed during import');
fs.writeFileSync(stage+'.txt',newList.join('\n')+'\n');
const backup=path.join(__dirname,'../local-data/'+key+'-backup-'+randomUUID());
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
console.log(key+' installed. Private inventory:',newList.length);
};
