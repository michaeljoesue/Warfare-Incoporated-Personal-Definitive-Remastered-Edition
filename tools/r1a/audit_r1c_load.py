"""Frame-time report from the packaged R1-C review. Never discard outliers."""
from pathlib import Path
import argparse
import json
from statistics import median
from audit_r1b import fields, digest, require


def results(root, program, specimen):
    run = json.loads((root/'run.json').read_text('utf-8-sig'))
    require(run["exit"] == 0 and run["exe"].lower() == program and run["option"]=="--r1c-gpu", "build or path")
    lines = (root/'result.txt').read_text('utf-8-sig').splitlines()
    require(any("R1-C loaded ConstructionYard-"+specimen+" " in s for s in lines), "unexpected specimen")
    def records(tag):
        return [{k:float(v) for k,v in fields(line).items()} for line in lines if line.startswith(tag+" ")]
    def only(tag):
        row, = records(tag)
        return row
    timings = records("TIMING")
    require(len(timings)==360,"missing frames")
    rows = {}
    for entry,tail,zoom in zip(records("R1 PERF hybrid"),records(specimen+" tail hybrid"),(100,150,300),strict=True):
        require(entry["zoom"]==tail["zoom"]==zoom and entry["frames"]==120, "bad zoom sequence")
        seq=[s for s in timings if s["zoom"]==zoom]
        require([s["tick"] for s in seq]==list(range(378,498)), "unexpected timing window")
        def quantile(k,i):
            return sorted(s[k] for s in seq)[i]
        for key,i in (('p50',59),('p95',113),('p99',118),('max',119)):
            require(quantile('total',i)==entry[key],"percentile mismatch")
        require(quantile('pose',113)==tail["pose95"],"pose mismatch")
        rows[zoom]={**entry, **tail, 'maxFrame':max(seq,key=lambda s:s["total"]),
                    'tails':[s for s in seq if s['total']>=33.333],
                    'passes':entry['p95']<=1000/60 and entry['p99']<=25}
    stress = records("YARDS")
    require([(s["count"],s["spacing"]) for s in stress]==[(2,0),(4,0),(2,7),(4,7)],"mixed loads")
    fan = only("FANS")
    require(fan["poses"]==60 and fan["atlasDiff"]>0,"no fan motion")
    first, = [float(fields(s)['first_ms']) for s in lines if "first_ms=" in s]
    return dict(zoom=rows,stress=stress,fan=fan,memory={k:run[k] for k in
                ("workingBytes","dedicatedBytes","sharedBytes")},first=first)


def collect(root,game=None,specimen="T71"):
    exe=digest((game or root/'game')/'wi_front.exe')
    runs=[results(root/f'verified/GPU-{i}',exe,specimen) for i in (1,2,3)]
    fields_=("p50","p95","p99","max","pose95")
    regular={}
    for z in (100,150,300):
        points=[r["zoom"][z] for r in runs]
        regular[z]=dict(median={k:median(s[k] for s in points) for k in fields_},
                        high={k:max(s[k] for s in points) for k in fields_},
                        passes=sum(s["passes"] for s in points),over33=sum(s["over33"] for s in points))
    stress=[]
    for i in range(4):
        points=[r["stress"][i] for r in runs]
        stress.append(dict(count=points[0]["count"],spacing=points[0]["spacing"],
                      median={k:median(s[k] for s in points) for k in (*fields_,"presentMean")},
                      max=max(s["max"] for s in points),over33=sum(s["over33"] for s in points)))
    return dict(exe=exe,regular=regular,stress=stress,runs=runs)


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path)
    parser.add_argument("--game",type=Path)
    parser.add_argument("--specimen", choices=("T71","T01"), default="T71")
    args = parser.parse_args()
    print(json.dumps(collect(args.root,args.game,args.specimen), indent=2))
