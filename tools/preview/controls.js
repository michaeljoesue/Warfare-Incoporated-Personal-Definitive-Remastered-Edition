const byId=id=>document.getElementById(id);
let selected=true, paused=false, showGrid=false, showFog=false, hover=null;
let errorTile=null,errorUntil=0,angle=0,roverXY=xy(g.start);
let last=performance.now(), phase=0;
const period=185, explored=new Set([g.start]);
let dirty=true;
const digits=(value,size=2)=>String(value).padStart(size,"0");
function status(label,msg,warn=false){
    byId("state").textContent=label;
    byId("state").dataset.warn=String(warn);
    byId("message").textContent=msg;
    dirty=true;
}
function counters(){
    byId("left").textContent=digits(g.path.length);
    byId("pos").textContent=digits(g.position%g.width)+", "+digits(Math.floor(g.position/g.width));
    byId("tick").textContent=digits(g.tick,4);
    byId("stop").disabled=!g.path.length;
}
function issue(id){
    const wasMoving=g.path.length>0;
    const result=g.move(id%g.width,Math.floor(id/g.width));
    errorTile=null;
    if(result==="accepted"){
        if(!wasMoving) phase=0;
        selected=true;
        status(paused?"已暂停":"移动中","路径已更新 · "+g.path.length+" 步");
    }else if(result==="already_there"){
        phase=0;roverXY=xy(g.position);
        status("当前位置","已停止");
    }else{
        errorTile=id;errorUntil=performance.now()+1050;
        status(result==="unreachable"?"目标不可达":"地形阻挡",wasMoving?"继续执行原命令":"请指定其他位置",true);
    }
    counters();
}
function stop(){
    g.stop();phase=0;roverXY=xy(g.position);errorTile=null;
    status("已停止","等待移动命令");counters();
}
function toggle(id,value){ byId(id).setAttribute("aria-pressed",String(value));dirty=true; }
function pause(){
    paused=!paused;last=performance.now();
    toggle("pause",paused);
    byId("pause").textContent=paused?"继续":"暂停";
    status(paused?"已暂停":g.path.length?"移动中":"待命",paused?"可重新指定目标":"模拟运行中");
}
function reset(){
    g.reset();selected=true;paused=false;errorTile=null;hover=null;
    phase=0;roverXY=xy(g.start);angle=0;last=performance.now();
    explored.clear();explored.add(g.start);
    toggle("pause",false);byId("pause").textContent="暂停";
    counters();status("已选中","选择 A 点，观察绕行");
}
byId("go").onclick=()=>issue(A);
byId("reject").onclick=()=>issue(B);
byId("stop").onclick=stop;
byId("pause").onclick=pause;
byId("reset").onclick=reset;
byId("fog").onclick=()=>toggle("fog",showFog=!showFog);
byId("grid").onclick=()=>toggle("grid",showGrid=!showGrid);
function pointer(e){
    const r=canvas.getBoundingClientRect();
    return [(e.clientX-r.left)*W/r.width,(e.clientY-r.top)*H/r.height];
}
function pick(e){
    const [px,py]=pointer(e),x=Math.floor(px/tile),y=Math.floor(py/tile);
    return g.inside(x,y)?y*g.width+x:null;
}
canvas.addEventListener("pointermove",e=>{hover=pick(e);dirty=true;});
canvas.addEventListener("pointerleave",()=>{hover=null;dirty=true;});
canvas.addEventListener("contextmenu",e=>e.preventDefault());
canvas.addEventListener("pointerdown",e=>{
    const id=pick(e);if(id===null)return;
    const [x,y]=pointer(e);
    if (e.pointerType==="touch") { selected=true;issue(id); }
    else if(e.button===2){
        if(selected)issue(id); else status("未选中","请先左键选择青色探测车",true);
    }else if(e.button===0){
        if(id===A || id===B) {selected=true;issue(id);return;}
        selected=Math.hypot(x-roverXY[0],y-roverXY[1])<=27;
        status(selected?"已选中":"已取消选择",selected?"右键指定移动目标":"左键选择青色探测车");
    }
});
window.addEventListener("keydown",e=>{
    if(e.repeat || e.altKey || e.ctrlKey || e.metaKey)return;
    if(e.code==="Space"){e.preventDefault();pause();}
    else if(e.code==="KeyR")reset();
    else if(e.code==="KeyS" && selected)stop();
    else if(e.code==="Escape"){selected=false;status("已取消选择","左键选择青色探测车");}
});
function frame(now){
    const delta=Math.max(0,Math.min(250,now-last)); last=now;
    if(!paused && g.path.length){
        phase+=delta;
        while(phase>=period && g.path.length){
            phase-=period;g.step();explored.add(g.position);counters();
            if(!g.path.length){phase=0;status("已抵达",g.position===A?"中继站 · 绕行成功":"等待下一个目标");}
        }
        const p=xy(g.position);
        roverXY=p;
        if(g.path.length){
            const q=xy(g.path[0]);
            angle=Math.atan2(q[1]-p[1],q[0]-p[0]);
            roverXY=p.map((v,i)=>v+(q[i]-v)*phase/period);
        }
        dirty=true;
    }
    if(errorTile!==null && now>=errorUntil){errorTile=null;dirty=true;}
    if(dirty){
        byId('flags').classList.toggle('right',roverXY[1]<130 && roverXY[0]<W/2);
        paint(now);dirty=false;
    }
    requestAnimationFrame(frame);
}
reset();
requestAnimationFrame(frame);
