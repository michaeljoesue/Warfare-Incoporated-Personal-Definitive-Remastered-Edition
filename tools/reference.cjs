// Independent shortest-path oracle for the browser inspector and CTest.
// Flood from the destination, then descend distances in N/E/S/W order.
function createReference(text) {
    const rows = text.trimEnd().split(/\r?\n/);
    const width = rows[0].length, height = rows.length, cells = rows.join("");
    const start = cells.indexOf("S");
    if (start < 0 || start !== cells.lastIndexOf("S") || !width || width > 256 || height > 256 ||
        rows.some(r => r.length !== width || /[^S.AB#]/.test(r))) throw Error("Invalid map");
    const inside = (x,y) => Number.isInteger(x) && Number.isInteger(y) &&
        x >= 0 && x < width && y >= 0 && y < height;
    const neighbours = i => {
        const x=i%width, y=Math.floor(i/width);
        return [[x,y-1],[x+1,y],[x,y+1],[x-1,y]].filter(([a,b])=>inside(a,b))
            .map(([a,b])=>b*width+a).filter(j=>cells[j]!=="#");
    };
    const game = {
        rows,width,height,cells,start,inside,position:start,tick:0,path:[],
        reset() { this.tick=0; this.position=start; this.stop(); },
        stop() { this.path=[]; },
        step() { ++this.tick; if (this.path.length) this.position=this.path.shift(); },
        move(x,y) {
            if (!inside(x,y)) return "outside";
            const target=y*width+x;
            if (cells[target]==="#") return "blocked";
            if (target===this.position) { this.stop(); return "already_there"; }
            const dist=new Int32Array(cells.length).fill(-1), queue=[target];
            dist[target]=0;
            for (let i=0; i<queue.length && dist[this.position]===-1; ++i) {
                for (const n of neighbours(queue[i])) {
                    if (dist[n]!==-1) continue;
                    dist[n]=dist[queue[i]]+1;
                    queue.push(n);
                }
            }
            if (dist[this.position]===-1) return "unreachable";
            const steps=[];
            for (let i=this.position; i!==target;) {
                i=neighbours(i).find(n=>dist[n]===dist[i]-1);
                steps.push(i);
            }
            this.path=steps;
            return "accepted";
        }
    };
    return game;
}
if (typeof module!=="undefined") module.exports=createReference;
