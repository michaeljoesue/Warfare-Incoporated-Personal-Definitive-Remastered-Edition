// Bundle an offline reference demo. The C++ engine and this oracle share
// the map and expected behavior, never the implementation.
const fs = require('node:fs');
const path = require('node:path');
const read = name => fs.readFileSync(path.join(__dirname,name),'utf8').replace(/\r\n/g,'\n');
const level = read('../scenarios/T01.map');
const html = read('preview/template.html')
    .replace('/*ORACLE*/',()=>read('reference.cjs'))
    .replace('/*SCENARIO*/',()=>JSON.stringify(level))
    .replace('/*RENDER*/',()=>read('preview/renderer.js'))
    .replace('/*CONTROLS*/',()=>read('preview/controls.js'));
const output=path.join(__dirname,'../T01.html');
if(process.argv.includes('--check')) {
    if(fs.readFileSync(output,'utf8').replace(/\r\n/g,'\n')!==html)
        throw Error('T01.html is stale. Run node tools/build-preview.cjs');
} else {
    fs.writeFileSync(output,html);
    console.log('Generated T01.html');
}
