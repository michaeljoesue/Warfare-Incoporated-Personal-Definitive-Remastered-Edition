"""R1-C numerical cross-check of the calibration, before visibility and display."""
from pathlib import Path
import argparse
import json
import numpy as np
from bank import Bank, require, sha


def inspect(path):
    from calibration import yard_release
    version = yard_release(sha(path.read_bytes()))
    b = Bank(path)
    m = b.meta
    require(m["asset"] == version, "release mismatch")
    arc = {int(t): p for t, p in m["rig"]["arc"].items()}
    require(sorted(arc) == list(range(362, 410)) + list(range(428, 476)), "weld intervals")
    xy = {t: np.array(s["relative"][:2], dtype=np.float32) for t, s in arc.items()}
    samples = (367, 394, 447)
    out = {}
    for n in m["levels"]:
        def energy(t):
            planes = [b.get(f"{n}/local/Night/{t}/Weld/{part}.{ch}").astype(np.float32)
                      for part in ("Surface", "Floor", "Lens", "Glow") for ch in "RGB"]
            values = sum(planes)
            return float(values[values > .0005].sum(dtype=np.float64))
        calibrated = {t: energy(t) for t in samples}
        require(min(calibrated.values()) > 0, "missing calibration")
        span = np.float32(m["span"])
        old, new, scale, nearest, phase = {}, {}, {}, {}, {}
        for t in sorted(arc):
            p = xy[t]
            key = min(samples, key=lambda i: np.linalg.norm(p - xy[i]))
            nearest[t] = key
            old[t] = xy[key] + np.round((p-xy[key])*n/span)*span/n
            a, z = (367, 394) if t < 428 else (447, 447)
            axis = xy[z]-xy[a]
            q = float(np.clip((p-xy[a])@axis / (axis@axis), 0, 1)) if z != a else 0.
            phase[t] = q
            center = np.zeros(2)
            total = 0.
            for j, f in ((a, 1-q), (z, q)):
                shift = (p-xy[j])*n/span
                x, y = np.floor(shift)
                u, v = shift - (x, y)
                weights = np.array([(1-u)*(1-v), u*(1-v), (1-u)*v, u*v])
                require(np.all(weights >= 0) and abs(weights.sum()-1) < 1e-6, "weight")
                centroid = weights @ np.array([(x,y), (x+1,y), (x,y+1), (x+1,y+1)])
                e = calibrated[j] * f * arc[t]["gain"]/arc[j]["gain"]
                center += e*(xy[j]+centroid*span/n)
                total += e
            new[t] = center/total
            scale[t] = total
        for k in samples:
            require(abs(scale[k]-calibrated[k]) < 1e-5 and np.linalg.norm(new[k]-xy[k]) < 1e-5, k)
        def step(track):
            return max(float(np.linalg.norm(track[i]-track[i-1])) for i in track if i-1 in track)
        def error(track):
            return max(float(np.linalg.norm(track[i]-xy[i])) for i in track)
        changes = [t for t in sorted(arc) if t-1 in arc and nearest[t-1] != nearest[t]]
        require(changes == [381] and error(old) > .08 and error(new) < 1e-5, "counterexample")
        require(all(phase[t] == 0. for t in range(428,476)), "cross-stroke blend")
        out[n] = dict(ticks=len(arc), switches=changes, oldError=error(old), newError=error(new),
                      observedStep=step(xy), oldStep=step(old), newStep=step(new),
                      oldEnergy381=calibrated[nearest[381]] / calibrated[nearest[380]],
                      newEnergy381=scale[381]/scale[380], mix=[phase[t] for t in (380,381)])
    return out


def compare(continuous, control):
    """Compare same-build hardware captures without the version label or other UI."""
    from PIL import Image
    left, = continuous.glob("R1C-*/hybrid")
    right, = control.glob("R1B-*/hybrid")
    for path, switch in ((continuous, "--r1c-gpu"), (control, "--r1b-gpu")):
        run = json.loads((path/"run.json").read_text("utf-8-sig"))
        require(run["exit"] == 0 and run["option"] == switch, "wrong path")
    require(json.loads((continuous/"run.json").read_text("utf-8-sig"))["exe"] ==
            json.loads((control/"run.json").read_text("utf-8-sig"))["exe"], "mixed builds")

    def read(folder, name):
        with Image.open(folder/(name+".png")) as im:
            require(im.size == (1440, 900), name)
            return np.asarray(im.convert("RGB"), dtype=np.int16)
    for tick in (361, 367, 394, 410, 427, 447, 476, 477):
        name = "motion-"+str(tick)
        a, b = (read(f, name)[180:755, 50:1055] for f in (left, right))
        require(np.array_equal(a, b), "reference or shutdown changed at "+name)
    traces = {}
    for label, folder in (("continuous", left), ("control", right)):
        ticks = range(378, 385, 1 if folder == left else 2)
        frames = {t: read(folder, f"motion-{t}")[546:661, 174:300] for t in ticks}
        traces[label] = dict(means={k: float(img.mean()) for k, img in frames.items()},
                             change=float(np.abs(frames[382]-frames[380]).mean()))
    require(traces["continuous"]["change"] < traces["control"]["change"], "switch not improved")
    traces["inhibited"] = {}
    for key in ("no-funds", "no-funds-fans", "no-funds-repeat"):
        a, b = (read(f, key)[546:661, 654:780] for f in (left, right))
        d = a-b
        # A non-zero difference is diagnostic. Neither path is a zero-emission reference.
        traces["inhibited"][key] = dict(changed=int(np.any(d != 0, axis=2).sum()),
                                       minimum=int(d.min()), maximum=int(d.max()),
                                       absolute=int(np.abs(d).sum()))
    return traces


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bank", type=Path)
    parser.add_argument("--compare", type=Path, nargs=2, metavar=("R1C", "R1B"))
    args = parser.parse_args()
    result = inspect(args.bank)
    if args.compare:
        result["frames"] = compare(*args.compare)
    print(json.dumps(result, indent=2))
