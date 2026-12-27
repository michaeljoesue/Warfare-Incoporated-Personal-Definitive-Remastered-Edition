"""Convert linear planes independently. No display transform, pre-lit beauty or guessed lamps."""
from functools import lru_cache

import numpy as np

from bank import require

LIGHT_PARTS = ("Surface", "Floor", "Ground", "Lens", "Glow")
CHANNELS = frozenset(k+"."+c for k in LIGHT_PARTS for c in "RGB")
TIMES = ("Dawn", "Noon", "Dusk", "Night")
LEVELS = (256, 512, 1024)


@lru_cache(maxsize=16)
def spans(n, size):
    # Union of texel boundaries in integer units of 1/(n*size). No 1440->1024 rounding.
    edges = np.union1d(np.arange(n+1)*size, np.arange(size+1)*n)
    starts = np.flatnonzero(edges[:-1] % n == 0)
    return edges[:-1]//size, (np.diff(edges)/n).astype("f"), starts


def area(a, size):
    a = np.asarray(a, dtype="f")
    if a.shape == (size, size):
        return a
    for axis in (0, 1):
        ids, w, locations = spans(a.shape[axis], size)
        tmp = a.take(ids, axis=axis)
        tmp *= w[:, None] if axis == 0 else w[None, :]
        a = np.add.reduceat(tmp, locations, axis=axis)
    return a


def representative(mask, size):
    # Select an actual covered sample nearest the footprint center. Never average IDs.
    n = len(mask)
    start = np.arange(size)*n//size
    stop = ((np.arange(size)+1)*n+size-1)//size
    center = (np.arange(size)+.5)*n/size
    winners = np.zeros((size, size), np.int64)
    score = np.full_like(winners, np.inf, dtype="f")
    for dy in range(max(stop-start)):
        sy = start+dy
        for dx in range(max(stop-start)):
            sx = start+dx
            pick = np.minimum(sy, n-1)[:, None]*n+np.minimum(sx, n-1)
            d = (sy+.5-center)[:, None]**2 + (sx+.5-center)**2
            valid = (sy < stop)[:, None] & (sx < stop) & (mask.take(pick) > 0)
            select = valid & (d < score)
            np.copyto(score, d, where=select, casting="unsafe")
            np.copyto(winners, pick, where=select)
    require(np.array_equal(np.isfinite(score), area(mask, size) > 0), "no covered sample")
    return winners


def to_half(image):
    result = image.astype("<f2")
    require(np.isfinite(result).all(), "half overflow")
    return result


def unassociate(a, weight):
    return np.divide(a, weight, out=np.zeros_like(a), where=weight > 0)


def pack_shell(writer, planes, declared, objects, material_count):
    require(set(planes) == set(declared), "shell channels")
    mask = planes["Coverage"].astype("f")
    live = mask > 0
    require(live.any() and mask.max() <= 1 and mask.min() >= 0, "shell coverage")
    discrete = {"MaterialID", "ObjectID", "Lamp.ID"}
    coord = {"World."+c for c in "XYZ"} | {"Depth"}
    normals = {"Normal."+c for c in "XYZ"}
    for k in discrete:
        v = planes[k][live].astype("f")
        require(v.min() >= 0 and v.max() < 256 and np.array_equal(v, v.round()), k)
    require(planes["MaterialID"][live].max() < material_count, "shell material")
    require(all(objects[int(i)]["route"] == 0 for i in np.unique(planes["ObjectID"][live])),
            "moving object in shell")
    ids = [int(i) for i in np.unique(planes["Lamp.ID"][live]) if i > 0]
    for n in LEVELS:
        prefix = f"{n}/shell/"
        weight = area(mask, n)
        writer.put(prefix+"Coverage", to_half(weight), sparse=True)
        selected = representative(mask, n)
        for k in sorted(coord | discrete):
            v = np.where(weight > 0, planes[k].take(selected), 0)
            writer.put(prefix+k, v.astype("u1" if k in discrete else "<f2"), sparse=True)
        normal = np.array([area(planes[k]*mask, n) for k in sorted(normals)])
        length = np.sqrt(np.sum(normal**2, axis=0))
        for i, k in enumerate(sorted(normals)):
            direction = unassociate(normal[i], length)
            unstable = (weight > 0) & (length < .01*weight)
            direction[unstable] = planes[k].take(selected[unstable])
            writer.put(prefix+k, to_half(direction), sparse=True)
        for k in sorted(set(planes)-coord-normals-discrete-{"Coverage"}):
            writer.put(prefix+k, to_half(unassociate(area(planes[k]*mask, n), weight)), sparse=True)
        # Preserve sub-texel fixtures even when a neighbouring ID wins.
        for i in ids:
            fraction = unassociate(area(mask*(planes["Lamp.ID"] == i), n), weight)
            writer.put(prefix+"lampFraction/"+str(i), to_half(fraction), sparse=True)
    return ids


def pack_straight(writer, base, planes, reference=False):
    mask = planes["Coverage"].astype("f")
    require(0 <= mask.min() <= mask.max() <= 1 and mask.any(), base)
    for n in LEVELS:
        weight = area(mask, n)
        for channel in sorted(planes):
            data = weight if channel == "Coverage" else unassociate(area(planes[channel]*mask, n), weight)
            writer.put(f"{n}/{base}/{channel}", to_half(data), sparse=True, reference=reference)


def pack_lighting(writer, folder, tests, decode, source_size):
    # Four time-of-day controls. The sun and ambient terms already include their source shading.
    for i, name in enumerate(TIMES):
        path = folder / "Direct" / f"Normal-0-{i}.exr"
        planes = decode(path, 1024)
        expected = {"Coverage"} | {tag+"."+c for tag in ("Sun", "AmbientBounce") for c in "RGB"}
        require(set(planes) == expected, name)
        pack_straight(writer, "solar/"+name, planes)
    schedule = [(hour, tick, lamp) for hour in (1, 3) for tick in (367, 394, 447)
                for lamp in (("Entrance", "Weld") if hour == 1 else ("Beacon", "Entrance", "Task", "Weld"))]
    require(len(tests) == len(schedule) and
            {(i["hour"], i["tick"], i["light"]) for i in tests} == set(schedule), "light controls")
    records = []
    for hour, tick, lamp in schedule:
        name = TIMES[hour]+"/"+str(tick)
        path = folder / "R1" / name
        if lamp == ("Entrance" if hour == 1 else "Beacon"):
            off = decode(path/"Off.exr", source_size)
            require(set(off) == {"Coverage", "Combined.R", "Combined.G", "Combined.B"}, name)
            # A fully posed reference is not a runtime material.
            for key, raw in sorted(off.items()):
                writer.put("off/"+name+"/"+key, raw, reference=True, sparse=True)
            del off
        part = decode(path/(lamp+".exr"), source_size)
        require(set(part) == CHANNELS, (name, lamp))
        # Already linear increments, not illuminated frames. Never subtract Off from them.
        energies = {}
        for key in sorted(part):
            image = part[key]
            energy = float(image.mean(dtype="d"))
            require(image.min() >= 0, (name, lamp, key))
            energies[key] = energy
            for n in LEVELS:
                pixels = to_half(area(image, n)) if energy else np.zeros((n, n), "<f2")
                writer.put(f"{n}/local/{name}/{lamp}/{key}", pixels, sparse=True)
        require(sum(energies.values()) > 0, (lamp, tick, "empty response"))
        if lamp == "Weld":
            require(energies["Lens.B"] > 0, ("missing weld core", tick))
        records.append(dict(time=TIMES[hour], tick=tick, lamp=lamp, mean=energies))
        del part
    return records
