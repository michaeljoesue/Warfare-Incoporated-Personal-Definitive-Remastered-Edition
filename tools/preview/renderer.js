// All map artwork is procedural. The only data input is the test grid.
const canvas=document.getElementById("map"), ctx=canvas.getContext("2d");
const W=canvas.width, H=canvas.height, tile=W/g.width;
const xy=id=>[(id%g.width+.5)*tile,(Math.floor(id/g.width)+.5)*tile];
const centre=(x,y)=>[x*tile+tile/2,y*tile+tile/2];
const blocked=(x,y)=>g.inside(x,y) && g.rows[y][x]==="#";
const A=g.cells.indexOf("A"), B=g.cells.indexOf("B");
function layer(){
    const sheet=document.createElement("canvas"); sheet.width=W;sheet.height=H;
    return sheet;
}
const terrain=layer(), veil=layer();
function polygon(c,points,color,edge){
    c.beginPath(); for(const p of points) c.lineTo(...p);
    c.closePath(); c.fillStyle=color;c.fill();
    if(edge){c.strokeStyle=edge;c.lineWidth=1;c.stroke();}
}
function circle(c,x,y,r,fill,stroke,width=1){
    c.beginPath();c.arc(x,y,r,0,Math.PI*2);
    if(fill){c.fillStyle=fill;c.fill();}
    if(stroke){c.strokeStyle=stroke;c.lineWidth=width;c.stroke();}
}
function glow(c,x,y,r,col){
    const bloom=c.createRadialGradient(x,y,0,x,y,r);
    bloom.addColorStop(0,col);bloom.addColorStop(1,"transparent");
    c.fillStyle=bloom;c.fillRect(x-r,y-r,2*r,2*r);
}
function surface(){
    const c=terrain.getContext("2d");
    let seed=491;
    const rnd=()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296);
    const pick=arr=>arr[Math.floor(rnd()*arr.length)];
    c.fillStyle="#233a3e";c.fillRect(0,0,W,H);
    for(let i=0;i<170;i++)glow(c,rnd()*W,rnd()*H,45+rnd()*200,pick(["#72876e30","#19767734","#03192542","#ba91571c"]));
    // Fine gravel, seams and faded survey marks.
    for(let i=0;i<17000;i++){
        c.fillStyle=pick(["#0a171d38","#cfd5b018","#0b23273b","#c2d4c51a"]);
        c.fillRect(rnd()*W,rnd()*H,1+rnd()*2.6,1+rnd()*1.4);
    }
    for(let i=0;i<360;i++){
        const x=rnd()*W,y=rnd()*H;
        for(let j=0;j<4;j++) {
            const a=x+rnd()*26,b=y+rnd()*18,r=1+rnd()*3;
            polygon(c,[[a-r,b],[a,b-r],[a+r,b+.3],[a,b+r]],"#101c2280");
            c.fillStyle="#849c9166";c.fillRect(a-r,b-1,r,1);
        }
    }
    for(let x=0;x<W;x+=tile) for(let y=0;y<H;y+=tile){
        c.fillStyle="#bddec431";c.fillRect(x-1,y,3,1);c.fillRect(x,y-1,1,3);
    }
    // Mark the pass, with twin tire tracks and edge lights.
    for(let x=7*tile;x<16*tile;x+=9){
        for(let y of [484,498]){c.fillStyle="#101d2240";c.fillRect(x,y,5,11);}
    }
    for(let x of [365,590])for(let y of [452,547]){
        c.fillStyle="#0c141a";c.fillRect(x-8,y-3,17,8);
        c.fillStyle="#f7bf6b";c.fillRect(x-5,y-3,11,3);
        glow(c,x,y,16,"#ffad464d");
    }
    for(let y=0;y<g.height;y++)for(let x=0;x<g.width;x++)if(blocked(x,y)){
        c.fillStyle="#080e1688";c.fillRect(x*tile+6,y*tile+9,tile+2,tile+2);
        c.fillStyle="#121e25";c.fillRect(x*tile,y*tile,tile,tile);
    }
    // Rock plates use shared edges. Lighter upper-left facets show the cliff face.
    for(let y=0;y<g.height;y++)for(let x=0;x<g.width;x++)if(blocked(x,y)){
        const L=x*tile,T=y*tile,R=L+tile,D=T+tile;
        const l=L+(blocked(x-1,y)?0:3),t=T+(blocked(x,y-1)?0:2);
        const r=R-(blocked(x+1,y)?0:4),d=D-(blocked(x,y+1)?0:9);
        const cap=[[l,t+4],[l+6,t],[r-5,t],[r,t+6],[r,d-4],[r-5,d],[l+5,d],[l,d-6]];
        if(!blocked(x,y+1)){
            polygon(c,[[L,d-1],[R,d-3],[R-4,D-2],[L+5,D]],"#26313a");
            for(let i=0;i<5;i++)polygon(c,[[L+4+i*7,d-4],[L+10+i*7,d-3],[L+8+i*7,D-2]],pick(["#45535a","#303c42","#1a262c"]));
        }
        const mid=[l+9+rnd()*(r-l-16),t+7+rnd()*(d-t-13)];
        const tint=pick(["#495856","#4b5c5b","#46575a","#576662"]);
        polygon(c,[[L,T],[R,T],[R,d],[L,d]],tint);
        for (let j=0;j<8;j++){
            const col=j<3?pick(["#687b72","#607572",tint]):j<6?pick(["#37464b","#34444a",tint]):tint;
            polygon(c,[cap[j],cap[(j+1)%8],mid],col);
        }
        for(let k=0;k<12;k++){
            c.fillStyle=pick(["#acb6a529","#1629323b"]);
            c.fillRect(l+2+rnd()*(r-l-5),t+2+rnd()*(d-t-5),1+rnd()*3,2);
        }
        if(!blocked(x,y-1)){c.fillStyle="#afbc968f";c.fillRect(l+2,t-1,r-l-5,2);}
        if(!blocked(x-1,y)){c.fillStyle="#99ad9880";c.fillRect(l,t+2,2,d-t-3);}
        if(!blocked(x+1,y)){c.fillStyle="#192630";c.fillRect(r,t,3,d-t);}
    }
    // Start pad.
    const [sx,sy]=xy(g.start);
    circle(c,sx,sy,45,"#13262bc9","#91cbb77a",2);
    circle(c,sx,sy,38,null,"#597479",4);
    c.save();c.translate(sx,sy);
    for(let j=0;j<12;j++){c.rotate(Math.PI/6);c.fillStyle=j%3===0?"#73e1c6":"#6a8583";c.fillRect(-4,-45,8,4);}
    c.restore();
    for(const id of [A,B]){
        const [x,y]=xy(id);
        const color=id===A?"#75ebca":"#f5b15e";
        c.save();c.translate(x,y);
        circle(c,0,0,18,"#0c1b22",color,2);
        for(let n=0;n<4;n++){c.rotate(Math.PI/2);c.fillStyle=color;c.fillRect(-4,-24,8,4);}
        c.restore();
    }
}
function rover(c,x,y,angle,selected){
    c.save(); c.translate(x,y);
    if(selected){
        circle(c,0,0,24,"#20efbd18","#62ffce",1.7);
        for(let j=0;j<4;j++){c.rotate(Math.PI/2);c.fillStyle="#9effe2";c.fillRect(-3,-26,6,3);}
    }
    c.rotate(angle);
    c.fillStyle="#09171da0";c.fillRect(-17,-10,38,28);
    for(let side of [-1,1]){
        const ty=side===1?7:-15;
        c.fillStyle="#071319";c.fillRect(-17,ty,34,8);
        for(let i=-15;i<17;i+=5){c.fillStyle="#49666d";c.fillRect(i,ty+1,3,5);}
    }
    polygon(c,[[-17,-9],[10,-9],[18,-4],[18,5],[10,9],[-17,9]],"#259d98","#122c37");
    polygon(c,[[-14,-8],[9,-8],[15,-4],[8,-2],[-14,-3]],"#8cf2df");
    c.fillStyle="#143d4e";c.fillRect(4,-6,7,12);
    c.fillStyle="#567f92";c.fillRect(6,-5,2,9);
    for(let i=-12;i<-2;i+=3){c.fillStyle="#0e555d";c.fillRect(i,-5,1.5,10);}
    for(let j of [-1,1]){
        c.fillStyle="#e5fff9";c.fillRect(14,j*5-1,3,3);
        c.fillStyle="#ffb775";c.fillRect(-17,j*6-1,2,3);
    }
    c.restore();
}
surface();
function paint(time){
    const c=ctx;
    c.drawImage(terrain,0,0);
    const [x,y]=roverXY;
    if(showGrid){
        c.fillStyle="#b4ecf436";
        for(let i=0;i<W;i+=tile)c.fillRect(i,0,1,H);
        for(let i=0;i<H;i+=tile)c.fillRect(0,i,W,1);
    }
    if(showFog){
        const f=veil.getContext("2d");
        f.globalCompositeOperation="source-over"; f.clearRect(0,0,W,H);
        f.fillStyle="#050f1adc";f.fillRect(0,0,W,H);
        f.globalCompositeOperation="destination-out";
        for(const id of explored){const p=xy(id); circle(f,p[0],p[1],tile*3.6,"#0005");}
        const light=f.createRadialGradient(x,y,tile*2.8,x,y,tile*5);
        light.addColorStop(0,"#000");light.addColorStop(1,"#0000");
        f.fillStyle=light;f.fillRect(0,0,W,H);
        c.drawImage(veil,0,0);
    }
    if(hover!==null){
        const [hx,hy]=xy(hover);
        c.fillStyle=g.cells[hover]==="#"?"#ff875347":"#72f5cc33";
        c.fillRect(hx-19,hy-19,38,38);
    }
    if(g.path.length){
        c.save(); c.beginPath();c.moveTo(x,y);
        for(const i of g.path)c.lineTo(...xy(i));
        c.lineWidth=4;c.strokeStyle="#0c3037";c.stroke();
        c.lineWidth=2.5;c.strokeStyle="#8bffe9";c.setLineDash([8,5]);c.stroke();
        c.restore();
        const end=xy(g.path.at(-1));
        circle(c,...end,11,null,"#bcffed",2);
    }
    for(const id of [A,B]){
        const [px,py]=xy(id), col=id===A?"#75ffda":"#ffbd6b";
        glow(c,px,py,42,id===A?"#4bffce35":"#ffac432e");
        circle(c,px,py,14,"#102329",col);
        c.fillStyle=col;c.font="bold 18px Consolas, monospace"; c.textAlign="center";
        c.fillText(id===A?"A":"B",px,py+6);
    }
    if(errorTile!==null && time<errorUntil){
        const [ex,ey]=xy(errorTile);
        circle(c,ex,ey,22,null,"#ff7e57",3);
        c.save();c.translate(ex,ey);c.rotate(.785);
        c.fillStyle="#ff8059";c.fillRect(-13,-2,26,4);c.fillRect(-2,-13,4,26);c.restore();
    }
    rover(c,x,y,angle,selected);
}
