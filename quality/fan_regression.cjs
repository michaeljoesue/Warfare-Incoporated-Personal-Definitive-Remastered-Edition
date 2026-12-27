// Offline visual regression for the calibrated 0-degree 1024 Cutout framing.
// Usage: node fan_regression.cjs <structure directory> T69 T67
// Geometry/anchor changes require new measured receiver polygons, not relaxed tolerances.
const fs=require('node:fs'),path=require('node:path'),url=require('node:url')
const {chromium}=require('playwright')
const [root,yard,generator]=process.argv.slice(2)
async function run(){
 if(!root||![yard,generator].every(v=>/^T\d+$/.test(v)))throw Error('Expected explicit numbered yard and generator editions')
 if(path.resolve(root).split(path.sep).some(p=>/-final$/i.test(p)))throw Error('Backup directory')
 const file=process.env.WI_RELIGHT_PROFILE||path.join(__dirname,'relight.local.json')
 if(!fs.existsSync(file))throw Error('Missing local fan calibration. See docs/relight-tools.md')
 const config=JSON.parse(fs.readFileSync(file,'utf8').replace(/^\uFEFF/,''))
 if(config.format!==1||!config.fanRegions)throw Error('Missing fan regions')
 const b=await chromium.launch({channel:'msedge',headless:true,chromiumSandbox:true,args:['--disable-background-networking','--no-first-run','--enable-unsafe-swiftshader']})
 try{
 for(const [slot,folder,version] of [
  ['ConstructionYard','01. Construction Yard',yard],
  ['Generator','02. Generator',generator]]){
  const region=config.fanRegions[slot]
  const {pivot,span,centers,radial,wall}=region
  const valid=(a,n)=>Array.isArray(a)&&a.length===n&&a.every(Number.isFinite)
  if(!valid(pivot,2)||!Number.isFinite(span)||!valid(radial,3)||!valid(wall,4)||
     !Array.isArray(centers)||!centers.length||!centers.every(c=>valid(c,2)))throw Error('Invalid probe '+slot)
  const base=path.resolve(root,folder,slot+'-'+version)
  const pm=JSON.parse(fs.readFileSync(path.join(base,'Master','Placement.json'),'utf8').replace(/^\uFEFF/,''))
  const view=pm.angles.find(x=>x.degrees===0)
  if(pm.version!==slot+'-'+version||!view||view.bodyAnchor.some((v,i)=>Math.abs(v-pivot[i])>.01)||Math.abs(view.worldSpan-span)>.001)throw Error('Recalibrate probe '+slot)
  const page=await b.newPage({offline:true})
  let errors=[]
  page.on('pageerror',e=>errors.push(e.message.slice(0,160)))
  await page.goto(url.pathToFileURL(path.join(base,'Review.html')).href+'?render=1')
  for(const hour of [0,1,2,3]){
  const data=await page.evaluate(async ([region,h])=>{
   const n=1024,canvas=document.createElement('canvas')
   canvas.width=canvas.height=n
   const g=canvas.getContext('2d',{willReadFrequently:true})
   async function frame(k){
    await render({n,a:0,t:0,w:0,f:0,h,k,money:true,power:false,col:0})
    g.clearRect(0,0,n,n);g.drawImage(cv,0,0,n,n)
    return g.getImageData(0,0,n,n).data
   }
   // Same beacon intensity isolates the rotor from warning-light changes.
   const a=await frame(18),b=await frame(27),c=await frame(18)
   let inside=0,outside=0,peak=0,repeat=0,covered=0
   const dist=(p,q,i)=>Math.max(...[0,1,2].map(j=>Math.abs(p[i+j]-q[i+j])))
   const {centers,radial:[lo,hi,clear],wall:[x0,y0,x1,y1]}=region
   for(let y=55;y<540;y++)for(let x=300;x<900;x++){
    const i=(y*n+x)*4
    if(a[i+3]<245||b[i+3]<245)continue
    let r=Math.min(...centers.map(([u,v])=>Math.hypot(x-u,(y-v)/.788)))
    const inner=r>lo&&r<hi
    const wall=r>clear&&x>x0&&x<x1&&y>y0&&y<y1
    const delta=dist(a,b,i)
    if(inner&&delta>4)inside++
    if(wall){covered++;peak=Math.max(peak,delta);if(delta>4)outside++}
    if(dist(a,c,i)>4)repeat++
   }
   return {inside,outside,peak,covered,repeat}
  },[region,hour])
  console.log(JSON.stringify({slot,version,hour,ticks:[18,27,18],...data,errors}))
  if(errors.length||data.inside<50||data.covered<500||data.repeat||data.outside)process.exitCode=1
  }
  await page.close()
 }
 }finally{await b.close()}
}
run().catch(e=>{console.error(e.message);process.exitCode=2})
