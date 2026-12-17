"""Independent segment clipping and aggregate checks on both planners' output."""
import csv
import math
from pathlib import Path
from corpus import generate, PAIRS, W, H

root = Path("results")


def read(stem):
    rows = {}
    for line in (root / (stem+".txt")).read_text().splitlines():
        i,q,*xy = map(int, line.split())
        if len(xy)%2 or (i,q) in rows:
            raise ValueError("Duplicate key or broken plan")
        rows[i,q] = list(zip(xy[::2],xy[1::2]))
    if len(rows)!=400:
        raise ValueError("Expected 400 plans")
    return rows


def hit(a, b, x, y):
    lo, hi = 0., 1.
    for s,t,c in zip(a,b,(x,y)):
        left,right = c*32-10,c*32+42
        if s == t:
            if not left < s < right:
                return False
        else:
            p,q = (left-s)/(t-s), (right-s)/(t-s)
            lo,hi = max(lo,min(p,q)), min(hi,max(p,q))
            if hi-lo < 1e-12:
                return False
    return True


def audit(points, pair, walls):
    x,y,a,b = pair
    if not points or points[0] != (32*x+16,32*y+16) or points[-1] != (32*a+16,32*b+16):
        raise ValueError(("Incomplete", pair, points))
    valid = all(10<=x<=W*32-10 and 10<=y<=H*32-10 for x,y in points)
    distance = 0.
    for a,b in zip(points,points[1:]):
        if a == b:
            raise ValueError("Duplicate waypoint")
        distance += math.dist(a,b)/32
        if valid:
            valid = not any(hit(a,b,x,y) for x,y in walls)
    return distance, int(valid), len(points)-2


def report(name,data):
    a,b = (sum(r[k] for r in data) for k in (2,5))
    wins = sum(r[2]-r[5]>1e-6 for r in data)
    lost = sum(r[5]-r[2]>1e-6 for r in data)
    print(f"SWEEP {name}: n={len(data)} modern={a:.4f} wi={b:.4f} gain={1-b/a:.4%} "
          f"wins={wins} ties={len(data)-wins-lost} losses={lost} "
          f"clear={sum(r[3] for r in data)}/{sum(r[6] for r in data)} "
          f"turns={sum(r[4] for r in data)}/{sum(r[7] for r in data)}")
    return b<=a*.99 and wins>lost


def main():
    ref,wi = read("modern"),read("atlas")
    data = []
    for seed in range(1,101):
        board = generate(seed)
        walls = [(x,y) for y,line in enumerate(board) for x,c in enumerate(line) if c=="#"]
        for i,pair in enumerate(PAIRS):
            data.append([seed,i,*audit(ref[seed,i],pair,walls),*audit(wi[seed,i],pair,walls)])
    with (root/"routes.csv").open("w",newline="") as f:
        w = csv.writer(f)
        w.writerow("seed query modern_length modern_clear modern_bends wi_length wi_clear wi_bends".split())
        w.writerows(data)
    common = [r for r in data if r[3] and r[6]]
    tail = [r for r in common if r[0]>80]
    ok = report("all",data)
    ok &= report("common",common)
    report("last20_common",tail)
    for i in range(4):
        report(("blocks","slalom","scatter","courts")[i],[r for r in data if (r[0]-1)%4==i])
    if not (ok and len(common)>=200 and all(r[6] for r in data)
            and sum(r[2]-r[5] for r in tail)>0):
        raise SystemExit("Route gate failed")


if __name__=="__main__":
    main()
