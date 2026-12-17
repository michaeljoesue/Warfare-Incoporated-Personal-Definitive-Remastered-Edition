"""Additional pairs with a shared starting cell and a changed road network."""
import random
import statistics
import sys
import csv

from score import audit, report, root
from corpus import W, H


def case(seed, closed):
    r = random.Random(0x892D14 + seed)
    top, bottom = r.randrange(2,10), r.randrange(24,33)
    source, target = (r.randrange(2,8),top), (r.randrange(41,46),top)
    rows = [['.']*W for _ in range(H)]
    for row in range(H):
        if not (bottom <= row <= bottom+1 or (not closed and top<=row<=top+1)):
            rows[row][24] = '#'
    for j in range(28):
        # Leave the launch columns and one vertical approach at each gate
        # accessible. Use different non-overlapping ranges to vary the detour.
        x = r.choice([r.randrange(9,20),r.randrange(27,38)])
        y = r.randrange(0, H-3)
        for col in range(x,x+r.randrange(1,4)):
            for row in range(y,y+r.randrange(1,4)):
                if row != top:
                    rows[row][col] = '#'
    return [''.join(row) for row in rows], (*source,*target)


def emit():
    for seed in range(1,101):
        for closed in range(2):
            rows,pair = case(seed,closed)
            print(2*seed+closed,W,H,1)
            print(*rows,sep="\n")
            print(*pair)


def collect(stem):
    out = {}
    for line in (root/(stem+"-changes.txt")).read_text().splitlines():
        i,q,*xy = map(int,line.split())
        if i in out or q or len(xy)%2:
            raise ValueError("bad case")
        out[i] = list(zip(xy[::2],xy[1::2]))
    if len(out)!=200:
        raise ValueError("sample count")
    return out


def check():
    ref,wi = collect("modern"),collect("atlas")
    samples = []
    for seed in range(1,101):
        for closed in range(2):
            rows,query = case(seed,closed)
            walls = [(x,y) for y,row in enumerate(rows) for x,c in enumerate(row) if c=="#"]
            k = 2*seed+closed
            a,b = audit(ref[k],query,walls),audit(wi[k],query,walls)
            if not b[1] or (not closed and abs(a[0]-b[0])>1e-6):
                raise ValueError("clearance or open straight")
            if closed and min(a[0],b[0]) <= query[2]-query[0]:
                raise ValueError("inconsistent closure")
            samples.append([seed,closed,*a,*b])
    with (root/"diversions.csv").open("w",newline="") as f:
        w = csv.writer(f)
        w.writerow("seed closed modern_length modern_clear modern_bends wi_length wi_clear wi_bends".split())
        w.writerows(samples)
    report("open",samples[::2])
    report("detour",samples[1::2])
    report("detour_common",[row for row in samples[1::2] if row[3] and row[6]])
    for stem in ("modern","atlas"):
        for suffix,n in [("",400),("-changes",200)]:
            with (root/(stem+suffix+".csv")).open() as f:
                times = sorted(int(row[2])/1000 for row in csv.reader(f))
            if len(times)!=n:
                raise ValueError("missing timings")
            print(f"QUERY {stem}{suffix} n={n} median_us={statistics.median(times):.1f} "
                  f"p95_us={times[int(n*.95)-1]:.1f} max_us={times[-1]:.1f}")


if __name__ == "__main__":
    if sys.argv[1]=="generate":
        emit()
    else:
        check()
