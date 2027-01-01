"""Offline bank verification. Run from a clean folder with only bank.py, verify.py and NumPy."""
import argparse
import hashlib
import json
from contextlib import nullcontext
from pathlib import Path

import numpy as np

from bank import Bank, require


def file_record(p):
    h = hashlib.sha256()
    with p.open("rb") as f:
        for part in iter(lambda: f.read(1 << 20), b""):
            h.update(part)
    return {"bytes": p.stat().st_size, "sha256": h.hexdigest()}


def check_rig(bank):
    meta, get = bank.meta, bank.get
    rig = meta["rig"]
    work_ids, age_ids = get("work/objects"), get("fan/objects")
    work, fan = get("work/matrices"), get("fan/matrices")
    require(work.shape == (720, 110, 3, 4) and fan.shape == (60, 3, 3, 4), "clock axes")
    require(not set(work_ids) & set(age_ids), "coupled clocks")
    obj = get("mesh/object")
    for stream, names in ((1, age_ids), (2, work_ids)):
        require(set(obj[get("mesh/route") == stream]) == set(names), stream)
    for prefix in ("mesh/", "caster/"):
        pos, faces = get(prefix+"position"), get(prefix+"indices")
        require(faces.max() < len(pos) and pos.shape[1] == faces.shape[1] == 3, prefix)
    angle = np.arctan2(fan[:, :, 1, 0], fan[:, :, 0, 0])
    step = np.degrees(np.diff(np.unwrap(np.vstack((angle, angle[:1])), axis=0), axis=0))
    require(np.allclose(step, 6, atol=.001), "fan discontinuity")
    torch_id, = [o["id"] for o in meta["mesh"]["objects"] if o["name"] == rig["tipObject"]]
    col, = np.flatnonzero(work_ids == torch_id)
    positions = work[:, col] @ np.r_[rig["tipLocal"], 1.]
    projected = np.column_stack((positions, np.ones(len(work)))) @ np.array(meta["projection"]).T
    live = set(range(362, 410)) | set(range(428, 476))
    require(set(map(int, rig["arc"])) == live and len(rig["rig"]) == 720, "missing/late weld")
    require(not any(s["group"] == "weld" for row in [rig["static"], *rig["rig"]] for s in row),
            "duplicate arc source")
    errors = []
    for i in live:
        contact = rig["arc"][str(i)]
        require(contact["group"] == "weld" and contact["gain"] > 0, i)
        p = np.array(contact["relative"][:2])/meta["unitsPerPixel"] + meta["pivot"]
        errors.append(float(np.linalg.norm(projected[i]-p)))
        require(np.linalg.norm(positions[i]-contact["contact"]) < .0001, ("torch", i))
    require(max(errors) < .01, "reprojected torch moved")
    return dict(poses=len(work), fans=len(age_ids), workObjects=len(work_ids), meshFaces=len(get("mesh/indices")),
                staticProxyFaces=len(get("caster/indices")), arcTicks=len(live), maxTorchErrorSourcePx=max(errors))


def check_levels(bank, ref):
    m = bank.meta
    controls = {(e["time"], e["tick"], e["lamp"]): e["mean"] for e in m["controls"]}
    groups = {(time, i, lamp) for time in ("Noon", "Night") for i in (367, 394, 447)
              for lamp in (["Entrance", "Weld"] if time == "Noon" else ["Beacon","Task","Entrance","Weld"])}
    require(set(controls) == groups and len(m["controls"]) == 18, "study grid")
    for time, tick in sorted({(time, tick) for time, tick, _ in groups}) if ref else ():
        for k in ("Combined.R", "Combined.G", "Combined.B", "Coverage"):
            require(ref.get(f"off/{time}/{tick}/{k}").shape == (1440,1440), "Off comparison")
    stats = {}
    require(len(m["views"]) == 3 and m["levels"] == [256, 512, 1024], "missing level")
    for n, level in zip(m["levels"], m["views"]):
        require(n == level["size"] and np.allclose(np.array(m["pivot"])*n/m["canvas"],
                level["anchor"], atol=.001, rtol=0) and m["span"] == level["worldSpan"], "pivot")
        p = f"{n}/shell/"
        for k in [*m["shellChannels"], *("lampFraction/"+str(i) for i in m["lamps"])]:
            require(bank.arrays[p+k]["shape"] == [n, n], (n,k))
        mask = bank.get(p+"Coverage").astype("f")
        normal = sum(bank.get(p+"Normal."+axis).astype("f")**2 for axis in "XYZ")
        require(mask.max() <= 1 and mask.min() >= 0 and np.allclose(normal[mask > 0], 1, atol=.002),
                ("normal length", n))
        for h in ("Dawn", "Noon", "Dusk", "Night"):
            for tag in ("Sun", "AmbientBounce"):
                for c in "RGB":
                    require(bank.arrays[f"{n}/solar/{h}/{tag}.{c}"]["shape"] == [n,n], tag)
            for c in "RGB" if ref else ():
                require(ref.arrays[f"{n}/glossy/{h}/Glossy.{c}"]["shape"] == [n,n], h)
        weld, worst, valid = [], 0., 0
        for (time, tick, light), energies in controls.items():
            for layer in ("Lens", "Floor", "Surface", "Glow", "Ground"):
                for c in "RGB":
                    key = layer+"."+c
                    row = bank.get(f"{n}/local/{time}/{tick}/{light}/{key}")
                    require(row.shape == (n,n), key)
                    target = energies[key]
                    if target == 0:
                        require(not row.any(), ("spurious light", n, time, tick, light, key))
                        continue
                    actual = float(row.mean(dtype="d"))
                    err = abs(actual / target - 1.)
                    require(actual > 0 and err < .005, ("energy", n, time, tick, light, key, err))
                    valid += 1
                    worst = max(worst, err)
                    if light == "Weld" and layer == "Lens":
                        weld.append(err)
        require(len(weld) == 18, "missing weld core")
        stats[n] = dict(nonzeroPlanes=valid, maxRelativeError=worst, maxWeldLensError=max(weld),
                        equivalentCoverage=float(mask.mean(dtype="d")))
    return stats


def inspect(directory, lock=None, core_only=False):
    primary, reference = [directory/(n+".r1a") for n in ("yard", "reference")]
    with Bank(primary) as bank, (nullcontext() if core_only else Bank(reference, yard=bank)) as ref:
        m = bank.meta
        require(m["asset"] in ("ConstructionYard-T69", "ConstructionYard-T71", "ConstructionYard-T01", "ConstructionYard-T04", "ConstructionYard-T06", "ConstructionYard-T10") and m["selection"] == {"degrees":0,"state":"Normal"}
                and m["body"] == [4,4] and m["grid"] == 32 and m["pitch"] == 52, "wrong input")
        if lock:
            frozen = json.loads(lock.read_text("utf-8-sig"))
            require(frozen["buildings"][0]["building"] == m["asset"] and frozen["reviewSha256"] == m["review"] and
                    frozen["buildings"][0]["inventory"] == m["identity"], "wrong R0")
        require(m["clock"]["weld"]["intervals"] == [[362,409],[428,475]]
                and m["clock"]["fan"]["count"] == 60 and m["clock"]["fps"] == 60, "clock metadata")
        require(m["clock"]["weld"]["requiresFunding"] and m["clock"]["weld"]["supply"] == "backup"
                and m["clock"]["beacon"]["night"] and m["clock"]["entrance"]["requiresPower"], "gates")
        for tag, period in [("beacon",120), ("entrance",76)]:
            require(len(m["clock"][tag]["curve"])*2 == m["clock"][tag]["period"] == period, tag)
        for name in m["mesh"]["finishes"]:
            require(bank.arrays["finish/"+name]["shape"] == [1024,1024], name)
        for file in (bank,) if core_only else (bank, ref):
            for k in file.arrays:
                require(np.isfinite(file.get(k)).all(), k)
        return dict(asset=m["asset"], inventory=m["identity"], index=bank.hash,
                    files={p.name:file_record(p) for p in ((primary,) if core_only else (primary,reference))},
                    motion=check_rig(bank), levels=check_levels(bank, ref))


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("directory", type=Path)
    ap.add_argument("--lock", type=Path)
    ap.add_argument("--core-only", action="store_true", help="Do not open the optional offline references")
    args = ap.parse_args()
    report = inspect(args.directory, args.lock, args.core_only)
    sealed = args.directory/"report.json"
    if sealed.exists():
        expected = json.loads(sealed.read_text(encoding="utf8"))
        require(all(expected["files"][k] == v for k, v in report["files"].items()), "bank changed after conversion")
    print(json.dumps(report, indent=2))
