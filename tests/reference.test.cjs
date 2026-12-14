const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {execFileSync}=require('node:child_process');
const createReference=require('../tools/reference.cjs');
const file=path.join(__dirname,'../scenarios/T01.map');
const raw=fs.readFileSync(file,'utf8'), g=createReference(raw);
const cases=[], expected=[];
function apply(op,x,y) {
    const state=g[op](x,y)||'ok';
    cases.push(op==='move' ? [op,x,y].join(' ') : op);
    expected.push([g.tick,g.position%g.width,Math.floor(g.position/g.width),g.path.length,state].join(' '));
    return state;
}
const a=g.cells.indexOf('A');
assert.equal(apply('move',24,5),'accepted');
assert.equal(g.path.length,30);
const first=g.path.slice();
assert.equal(apply('move',23,11),'unreachable');
assert.equal(apply('move',10,7),'blocked');
assert.equal(apply('move',-1,1),'outside');
assert.equal(apply('move',30,17),'outside');
assert.deepEqual(g.path,first);
for (const tile of first) {
    const old=g.position;
    apply('step');
    assert.equal(g.position,tile);
    assert.notEqual(g.cells[tile],'#');
    assert.ok([1,g.width].includes(Math.abs(old-tile)));
}
assert.equal(g.position,a);
apply('reset'); apply('move',24,5);
assert.deepEqual(g.path,first);
apply('step');
apply('move',4,7);
assert.equal(g.path.length,1);
apply('step');
assert.equal(g.position,g.start);
apply('move',24,5);apply('stop');apply('step');
assert.equal(g.position,g.start);
assert.equal(apply('move',4,7),'already_there');
const totals={};
for(let y=0;y<g.height;y++) for(let x=0;x<g.width;x++) {
    apply('reset');
    const status=apply('move',x,y);
    totals[status]=(totals[status]||0)+1;
    while(g.path.length) apply('step');
    if(status==='accepted') assert.equal(g.position,y*g.width+x);
}
assert.equal(totals.unreachable,12);
assert.equal(totals.already_there,1);
console.log('T01 reference passed:',g.width*g.height,'cells',totals,cases.length,'operations');
if(process.argv[2]) {
    const actual=execFileSync(process.argv[2],[file],{input:cases.join('\n')+'\n',encoding:'utf8'}).trim().split(/\r?\n/);
    assert.equal(actual.length,expected.length);
    for(let i=0;i<expected.length;i++) assert.equal(actual[i],expected[i],'Divergence at operation '+i+' '+cases[i]);
    console.log('All native outputs match the reference.');
} else {
    console.log('No compiled CLI provided. Native comparison skipped.');
}
