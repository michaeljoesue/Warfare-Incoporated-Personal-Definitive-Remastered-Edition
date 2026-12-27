"""QA only: compare paired linear light samples, including a nearest-neighbour negative control."""
import argparse
import base64
import json
from pathlib import Path
import zlib

import numpy as np

from bank import Bank, require
from convert import decode, sources
from layers import area, to_half


def centroid(blue):
    y, x = np.nonzero(blue)
    require(len(x) > 0, "weld core disappeared")
    return np.average(np.c_[x+.5,y+.5], weights=blue[y,x].astype("d"), axis=0)


def crop(fields):
    # Common source UV on a 32x32 grid. The unmodified readbacks are stored as half floats.
    n = len(fields[0])
    require(n % 32 == 0, n)
    k = n//32
    a = np.stack([i[20*k:25*k,10*k:15*k] for i in fields], axis=-1).astype("<f2")
    return base64.b64encode(zlib.compress(a.tobytes(), 6)).decode("ascii")


def review(root, lock, directory):
    master, _, frozen, _ = sources(root, lock)
    payload = {}
    report = []
    with Bank(directory/"yard.r1a") as bank, Bank(directory/"reference.r1a", yard=bank) as refs:
        m = bank.meta
        require(m["identity"] == frozen["inventory"], "edition")
        for hour in ("Noon", "Night"):
            for tick in (367,394,447):
                label = hour+"/"+str(tick)
                original = decode(master/"Master/Relight/R1"/label/"Weld.exr", 1440)
                fields = [k+"."+c for k in ("Lens","Surface","Floor","Glow","Ground") for c in "RGB"]
                raw = [original[k] for k in fields]
                off = [refs.get("off/"+label+"/Combined."+c) for c in "RGB"]
                spot = centroid(raw[2])
                tip = m["rig"]["arc"][str(tick)]["relative"][:2]
                anchor = np.array(tip)/m["unitsPerPixel"]+m["pivot"]
                payload[label] = {"source": crop(off+raw)}
                for n in m["levels"]:
                    dst = [bank.get(f"{n}/local/{label}/Weld/{k}") for k in fields]
                    indexes = ((np.arange(n)+.5)*1440/n).astype(int)
                    bad = [im[np.ix_(indexes,indexes)] for im in raw]
                    base = [to_half(area(im,n)) for im in off]
                    shift = float(np.linalg.norm(centroid(dst[2])-spot*(n/1440)))
                    require(shift <= .5, ("weld shifted", label,n,shift))
                    err = abs(float(dst[2].mean(dtype="d")/raw[2].mean(dtype="d"))-1)
                    metrics = dict(hour=hour, tick=tick, size=n, sourcePixels=int(np.count_nonzero(raw[2])),
                                   nearestPixels=int(np.count_nonzero(bad[2])),
                                   bankPixels=int(np.count_nonzero(dst[2])), drift=shift, energyError=err,
                                   sourceCenterToTip=float(np.linalg.norm(spot-anchor)))
                    report.append(metrics)
                    payload[label][str(n)] = dict(bad=crop(base+bad), bank=crop(base+dst), **metrics)
    page = Path(__file__).with_name("weld_review.html").read_text(encoding="utf8")
    require(page.count("/*DATA*/{}") == 1, "weld review template")
    (directory/"weld.html").write_text(page.replace("/*DATA*/{}", json.dumps(payload)), encoding="utf8")
    (directory/"weld.json").write_text(json.dumps(report, indent=2), encoding="utf8")
    print("Weld readbacks:",len(report), "missing nearest:",sum(r["nearestPixels"]==0 for r in report),
          "max centroid shift:",max(r["drift"] for r in report))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("structures", type=Path)
    parser.add_argument("r0_lock", type=Path)
    parser.add_argument("bundle", type=Path)
    args = parser.parse_args()
    review(args.structures.resolve(), args.r0_lock, args.bundle)
