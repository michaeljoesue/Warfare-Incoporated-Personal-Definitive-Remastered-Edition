"""T69 / T71 R1-C. Compare only like-for-like pairs under the same renderer and clock."""
import argparse
from pathlib import Path
import json

import numpy as np

from audit_r1b import check, digest, fields, pixels, require
from audit_r1c import inspect


def record(path):
    return json.loads((path / "run.json").read_text("utf-8-sig"))


def delta(a, b):
    d = a.astype(np.int16)-b.astype(np.int16)
    mask = np.any(d != 0, axis=2)
    return dict(pixels=int(mask.sum()), peak=int(np.abs(d).max()), absolute=int(np.abs(d).sum()),
                mean=float(d.mean()), increased=int((d.sum(axis=2)>0).sum()),
                decreased=int((d.sum(axis=2)<0).sum()))


def probes(path, exe):
    info = record(path)
    require(info["option"] in ("--r1c-gpu", "--r1c-software"), "wrong review path")
    hardware = info["option"] == "--r1c-gpu"
    states = check(path, exe)
    root, = path.glob("R1C-*")
    folder = root / "checks"
    lines = (path / "result.txt").read_text("utf-8-sig").splitlines()
    log = {line.split()[1]: fields(line) for line in lines if line.startswith("PROBE ")}
    names = {p.stem for p in folder.glob("*.png")}
    require(names == set(log) and len(names) == 77, "incomplete controls")

    def read(key):
        return pixels(folder / (key+".png"))

    def equal(a, b):
        require(np.array_equal(read(a), read(b)), f"{a} differs from {b}")

    for tick in (367, 394, 447):
        equal(f"anchor-{tick}", f"nearest-{tick}")
        require(int(log[f"anchor-{tick}"]["work"]) == tick, "wrong pose")
    stalls = {}
    for zoom in (100, 150, 300):
        prefix = f"stall-{zoom}-"
        for k in ("off", "repeat", "old", "old-empty", "empty", "working", "resumed"):
            row = log[prefix+k]
            live = k in ("working", "resumed")
            require(int(row["work"]) == 384 and int(row["rotor"]) == 24, "clock drift")
            require(int(row["arcs"]) == (2 if live else 1), "missing neighbour or stuck torch")
        equal(prefix+"off", prefix+"repeat")
        equal(prefix+"working", prefix+"resumed")
        off, blank, old, counter = (read(prefix+k) for k in ("off", "empty", "old", "old-empty"))
        stalls[zoom] = dict(new=delta(off, blank), previous=delta(old, counter))
        if zoom == 300:
            stalls[zoom]["oldRight"] = delta(old[546:661,654:780], counter[546:661,654:780])
            stalls[zoom]["newRight"] = delta(off[546:661,654:780], blank[546:661,654:780])
            require(np.array_equal(read(prefix+"working")[546:661,174:300],
                                   off[546:661,174:300]), "neighbouring active yard changed")
        require(np.array_equal(off, blank), f"{zoom}%: disabled contribution visible")
    if hardware:
        require(stalls[300]["oldRight"]["pixels"] > 0, "old filter counterexample not reproduced")
    else:
        require(not any(r["previous"]["pixels"] for r in stalls.values()), "unexpected CPU leak")

    lamps = {}
    for tick in (362, 384):
        prefix = f"lamp-{tick}-"
        region = np.s_[150:745, 30:1040]
        base = read(prefix+"0")[region]
        groups = {}
        for mask in (1, 2, 4, 8, 16, 31):
            name = prefix+str(mask)
            change = delta(read(name)[region], base)
            expected = not ((mask == 4 and tick == 384) or (mask == 8 and tick == 362))
            require(int(log[name]["work"]) == tick, name)
            require((change["pixels"] > 0) == expected, f"unexpected circuit response at {name}")
            require(int(log[name]["arcs"]) == (2 if mask & 16 else 0), name)
            groups[mask] = change
        lamps[tick] = groups
    sunlight = {}
    for tick in (362, 447):
        phases = {}
        for slot in (0, 1, 2, 3, 4, 6):
            prefix = f"sun-{tick}-{slot}-"
            fine, coarse, flat = (read(prefix+k) for k in ("fine", "coarse", "contact"))
            row = log[prefix+"fine"]
            require(int(row["work"]) == tick and int(log[prefix+"contact"]["shadow"]) == 0, prefix)
            region = np.s_[155:732, 25:1040]
            extra = int(row["moving"])-int(log[prefix+"coarse"]["moving"])
            require(int(row["shadow"]) > 0 if slot != 6 else int(row["shadow"]) == 0, "sun strength")
            if slot == 6:
                equal(prefix+"fine", prefix+"coarse")
            else:
                require(extra > 0, "moving faces were not projected")
                require(not np.array_equal(fine[region], coarse[region]), "receiver not exercised")
            sides = []
            for strip in (np.s_[310:708,26:100], np.s_[310:708,968:1045]):
                sides.append(delta(fine[strip], flat[strip])["absolute"])
            # G29. Only the low-angle disc is guaranteed to reach the
            # outer strips. Test the actual morning/evening reference keys.
            if slot == 0:
                require(sides[1] > sides[0], "dawn shadow did not extend right")
            if slot == 4:
                require(sides[0] > sides[1], "dusk shadow did not extend left")
            if slot == 6:
                equal(prefix+"fine", prefix+"contact")
            phases[slot] = dict(fineVsOld=delta(fine[region], coarse[region]),
                                fineVsContact=delta(fine[region], flat[region]), added=extra,
                                groundSamples=int(row["shadow"]), westEastEdge=sides)
        sunlight[tick] = phases
    return dict(mode=info["option"], samples=len(log), states=states,
                stall=stalls, lamps=lamps, sun=sunlight)


def compare_previous(result, original):
    """Decompose the first round's difference without assuming either path was correct."""
    a = next(result.glob("R1C-*/checks"))
    c = next(original.glob("verified/GPU-1/R1C-*/hybrid"))
    b = next(original.glob("control/GPU-1/R1B-*/hybrid"))
    def region(folder, file):
        return pixels(folder/(file+".png"))[546:661,654:780]
    before = region(c, "no-funds")
    other = region(b, "no-funds")
    old = region(a, "stall-300-old")
    without = region(a, "stall-300-old-empty")
    after = region(a, "stall-300-off")
    return dict(firstGap=delta(before, other), oldReconstruction=delta(old, before),
                firstContinuousVsBlank=delta(before, without), firstNearestVsBlank=delta(other, without),
                currentVsOldBlank=delta(after, without))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("runs", type=Path, nargs="+")
    parser.add_argument("--previous", type=Path, help="first R1-C evidence folder")
    args = parser.parse_args()
    expected = digest(args.game / "wi_front.exe")
    report = dict(exe=expected, isolated=inspect(args.game / "assets/r1b/yard.r1a"),
                  runs={str(path): probes(path, expected) for path in args.runs})
    if args.previous:
        report["before"] = compare_previous(args.runs[0], args.previous)
    print(json.dumps(report, indent=2))
