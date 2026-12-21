'use strict';
const zlib=require('node:zlib');
const check=(ok,why)=>{if(!ok) throw Error(why)};
// Only 8-bit, non-interlaced grayscale, RGB or RGBA data is accepted. Preserve
// raw channel values for signed deltas, even in transparent parts of a sheet.
module.exports=function png(read,name) {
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
;
