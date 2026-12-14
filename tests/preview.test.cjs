// Smoke-test the self-contained preview without a browser or a network.
const fs = require("node:fs");
const vm = require("node:vm");
const path = require("node:path");
const assert = require("node:assert/strict");
const html = fs.readFileSync(path.join(__dirname, "../T01.html"), "utf8");
const render = process.argv.includes("--render");
const createCanvas = render ? require("@napi-rs/canvas").createCanvas : null;
const stub = new Proxy({}, {get: (obj,key) => obj[key] || (()=>stub)});
const handlers = {};
function element() {
    return {classList:{toggle(){}},dataset:{}, setAttribute(k,v){ this[k]=v; }};
}
function canvas() {
    const c = render ? createCanvas(1200,680) : {width:1200,height:680,getContext:()=>stub};
    c.addEventListener=(name,handler)=>{handlers[name]=handler;};
    c.getBoundingClientRect=()=>({left:64,top:12,width:600,height:340});
    return c;
}
const el=Object.fromEntries(Array.from(html.matchAll(/\bid="([^"]+)"/g),m=>[m[1],element()]));
el.map=canvas();
let frameFn, now=0;
const env = vm.createContext({
    document:{getElementById:key=>el[key], createElement:canvas},
    window:{addEventListener:(k,fn)=>{handlers[k]=fn;}},
    performance:{now:()=>now}, requestAnimationFrame:fn=>{frameFn=fn;}
});
vm.runInContext(html.split("<script>")[1].split("</script>")[0],env);
const advance=(ms=185)=>{now+=ms;frameFn(now);};
function click(x,y,button,pointerType="mouse"){
    handlers.pointerdown({clientX:64+(x+.5)*20, clientY:12+(y+.5)*20,button,pointerType});
}
function image(name){
    if(!render)return;
    fs.mkdirSync("out",{recursive:true});
    fs.writeFileSync("out/"+name+".png",el.map.toBuffer("image/png"));
}
advance(0);
assert.equal(el.pos.textContent,"04, 07");
image("start");
el.go.onclick();advance(0);
assert.equal(el.left.textContent,"30");
image("route");
el.reject.onclick();
assert.equal(el.state.textContent,"目标不可达");
assert.equal(el.left.textContent,"30");
el.pause.onclick();advance(200);
assert.equal(el.tick.textContent,"0000");
el.pause.onclick();
for(let i=0;i<30;i++)advance();
assert.equal(el.pos.textContent,"24, 05");
assert.equal(el.state.textContent,"已抵达");
el.reset.onclick();
click(7,7,0);click(7,7,2);
assert.equal(el.left.textContent,"00");
click(4,7,0);click(7,7,2);advance();
assert.equal(el.pos.textContent,"05, 07");
click(10,7,2);
assert.equal(el.state.textContent,"地形阻挡");
assert.equal(el.left.textContent,"02");
click(5,6,2); advance();
assert.equal(el.pos.textContent,"05, 06");
el.grid.onclick();el.fog.onclick();advance();
assert.equal(el.fog["aria-pressed"],"true");
image("fog");
click(5,5,0,"touch");advance();
assert.equal(el.pos.textContent,"05, 05");
el.go.onclick();el.stop.onclick();advance();
assert.equal(el.left.textContent,"00");
handlers.keydown({code:"KeyR"});
assert.equal(el.tick.textContent,"0000");
assert.equal(el.pos.textContent,"04, 07");
console.log("Offline preview input, scale, routing, pause, touch, overlay and reset checks passed.");
