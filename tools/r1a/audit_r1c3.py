"""Private checks on real Sandbox captures, not synthetic CI artwork."""
from pathlib import Path
import argparse
import json
import numpy as np
from audit_r1b import fields, pixels, require, digest


def inspect(root, game):
    run = json.loads((root/'run.json').read_text('utf-8-sig'))
    require(run["exit"] == 0 and run["exe"].lower() == digest(game/'wi_front.exe'), "wrong build")
    folder, = root.glob("R1C-*/acceptance")
    require(len(list(folder.glob("*.png"))) == 104 and run["pictures"] == 276, "missing acceptance frame")
    lines = (root/"result.txt").read_text("utf-8-sig").splitlines()
    matches = [fields(s) for s in lines if s.startswith("MATCH ")]
    require(len(matches) == 3 and all(int(m["compared"]) >= 12 and int(m["live"]) == 96
                                     and int(m["tier"]) == i for i,m in enumerate(matches)), "strip audit")
    records = [fields(s) for s in lines if s.startswith("ARC ")]
    require(len(records) == 288, "missing live response")
    tiers = {}
    for size in (256,512,1024):
        data = [s for s in records if int(s["n"]) == size]
        require([int(s["tick"]) for s in data] == [*range(362,410), *range(428,476)], "wrong arc windows")
        values = np.array([[int(d[k]) for k in ("area","energy","peak")] for d in data], dtype=float)
        require(values.min() > 0, "missing response")
        # Squared encoded values, not a calibrated estimate of illuminance.
        values[:,0] /= (size/256)**2
        values[:,1] /= (size/256)**2 * 255**2
        values[:,2] /= 255**2
        tiers[size] = dict(zip(("area","energy","peak"), np.percentile(values,[0,50,100],axis=0).T.tolist()))
        tiers[size]["cross381"] = float(values[19,1]/values[18,1])
    def image(key):
        img = pixels(folder/(key+".png"))
        require(img.shape[:2] == (900,1440), key)
        return img
    edges = [fields(s) for s in lines if s.startswith("EDGE ")]
    require([int(s["x"]) for s in edges] == list(range(4,18)), "fog order")
    fog = {}
    for row in edges:
        edge = int(row["x"])
        key = f"fog-{edge}"
        on, off = image(key), image(key+"-off")
        # 1440 x 900, left field 24, width 1024, x=10.5 cells at center, 300%.
        end = max(24,min(1048,536 + (edge+1)*96 - 1008))
        changed = np.any(on!=off,axis=2)
        outside = int(changed[140:785,end:1048].sum())
        inside = int(changed[140:785,24:end].sum())
        require(outside == 0, ("lens beyond fog",edge,outside))
        if edge < 11:
            require(int(row["enemy"]) == 0, "enemy exposed")
            other = image(key+"-hidden")
            require(np.array_equal(on[140:785,24:1048],other[140:785,24:1048]), ("hidden work exposed",edge))
        fog[edge] = dict(on=inside, spill=outside, lenses=int(row["halos"]))
    require(any(s["on"]>0 for s in fog.values()),"no positive lens control")
    team = {}
    for terrain in range(3):
        for phase in (1,2,3,6):
            panels = [image(f"team-{terrain}-{p}-{phase}")[230:700,35:1037] for p in range(4)]
            diffs = [np.any(a!=b,axis=2) for i,a in enumerate(panels) for b in panels[i+1:]]
            changes = [int(d[:,part].sum()) for d in diffs for part in (slice(0,501),slice(501,None))]
            require(min(changes)>0, ("indistinguishable team pair",terrain,phase))
            team[f"{terrain}-{phase}"] = [min(changes),max(changes)]
    scale = [digest(folder/f"scale-{n}.png") for n in range(21)]
    require(len(set(scale)) == len(scale), "zoom stuck")
    return dict(exe=run["exe"],serial=matches,arc=tiers,fog=fog,paint=team,zoom=len(scale))


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game",type=Path)
    parser.add_argument("runs",type=Path,nargs="+")
    args = parser.parse_args()
    print(json.dumps({str(p):inspect(p,args.game) for p in args.runs}, indent=2))
