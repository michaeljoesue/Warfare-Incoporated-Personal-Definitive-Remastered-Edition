"""Build local, seekable WI7C runtime banks from the existing WI7B import.
No game state, paths to the masters or Blender files are written into a bank.
"""
import argparse
import hashlib
import io
import json
import math
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image
from StructureSpace import project


def caster(root, angle, state):
    cfg = json.loads((root/"T07"/str(angle)/"manifest.json").read_text(encoding="utf-8-sig"))
    if cfg["angle"] != angle:
        raise ValueError("incorrect camera")
    pad, mesh = project(root, cfg, state=state)
    # Project each triangle on the ground plane, retaining both sides of
    # suspended gantries. Half-pixel samples mapped to one column per pixel.
    size = math.ceil(cfg["camera"]["worldSpan"])
    lo = np.full((size, size), 255, np.uint8)
    hi = np.zeros_like(lo)
    for start in range(0, len(mesh), 512):
        t = mesh[start:start+512].copy()
        t[:, :, :2] += size//2
        a = np.clip(np.floor(2*t[:, :, :2].min(1)).astype(int), 0, 2*size)
        b = np.clip(np.ceil(2*t[:, :, :2].max(1)).astype(int), 0, 2*size)
        nx, ny = (b-a).T
        n = nx*ny
        idx = np.repeat(np.arange(len(t)), n)
        offset = np.arange(len(idx))-(n.cumsum()-n)[idx]
        x = a[idx, 0]+offset % nx[idx]
        y = a[idx, 1]+offset // nx[idx]
        p, q, r = t.transpose(1, 0, 2)
        u, v = q-p, r-p
        det = u[:, 0]*v[:, 1]-u[:, 1]*v[:, 0]
        dx, dy = (x+.5)*.5-p[idx, 0], (y+.5)*.5-p[idx, 1]
        with np.errstate(invalid="ignore", divide="ignore"):
            s = (dx*v[idx, 1]-dy*v[idx, 0])/det[idx]
            t = (dy*u[idx, 0]-dx*u[idx, 1])/det[idx]
            keep = (s >= 0) & (t >= 0) & (s+t <= 1)
        k = idx[keep]
        z = np.clip(np.rint(p[k, 2]+s[keep]*u[k, 2]+t[keep]*v[k, 2]), 0, 254).astype(np.uint8)
        xy = y[keep]//2, x[keep]//2
        np.minimum.at(lo, xy, z)
        np.maximum.at(hi, xy, z)
    if not hi.any():
        raise ValueError("empty caster")
    low, high = pad[:, :, :2].min((0, 1)), pad[:, :, :2].max((0, 1))
    return -(low+high)/2, np.stack([lo, hi], axis=2).tobytes()


def filter_maps(im, n, m):
    # Crop on a common sample lattice so moving edges never change phase.
    box = im.crop((0, 0, n, n)).getbbox()
    if not box:
        raise ValueError("empty layer")
    step = n//math.gcd(n, m)
    x, y = [max(0, (v-4)//step*step) for v in box[:2]]
    r, b = [min(n, (v+step+3)//step*step) for v in box[2:]]
    dims = ((r-x)*m//n, (b-y)*m//n)
    def channels(i, j):
        return im.crop((x+i, y+j, r+i, b+j)).split()
    base = channels(0, 0)
    normal = channels(n, 0)
    orm = channels(0, n)
    emit = channels(n, n)
    def down(ch, method=Image.Resampling.BILINEAR):
        return ch.resize(dims, method)
    def weighted(ch):
        return Image.merge("RGBA", (*ch, base[3])).resize(dims, Image.Resampling.BICUBIC).split()
    # All continuous channels use coverage-weighted reconstruction. Treat
    # circuit numbers as categorical data, including one-pixel beacons.
    albedo = weighted(base[:3])
    nh = list(weighted(normal[:3])[:3])
    props = list(weighted(orm[:3])[:3])
    height, team, _ = weighted((normal[3], orm[3], base[3]))[:3]
    # Normal length lost by filtering measures unresolved specular variance.
    norm = np.stack([np.asarray(c) for c in nh], axis=2).astype(np.float32)/127.5-1
    variance = np.maximum(0, 1-np.sum(norm*norm, axis=2))
    rough = np.asarray(props[1], dtype=np.float32)
    props[1] = Image.fromarray(np.minimum(255, np.sqrt(rough*rough+variance*15500)).astype("uint8"))
    ids = down(emit[3], Image.Resampling.NEAREST)
    rgb = [down(c) for c in emit[:3]]
    if any(c.getbbox() for c in emit[:3]):
        labels = np.asarray(emit[3])
        strength = np.maximum.reduce([np.asarray(c) for c in emit[:3]])
        winner = np.zeros(dims[::-1], dtype=np.uint8)
        best = np.zeros_like(winner)
        for group in np.unique(labels[strength > 0]):
            power = np.asarray(down(Image.fromarray(np.where(labels == group, strength, 0))))
            winner[power > best] = group
            best = np.maximum(best, power)
        ids = Image.fromarray(winner)
    maps = [albedo, (*nh, height), (*props, team), (*rgb, ids)]
    raw = b"".join(Image.merge("RGBA", c).tobytes() for c in maps)
    return f"RECT {x*m//n} {y*m//n} {dims[0]} {dims[1]}\n".encode()+raw


def build(source, master, out, slot, workers):
    folder = source/slot
    files = sorted(folder.rglob("*.wi7"))
    if not files:
        raise ValueError("empty slot")
    out.mkdir(parents=True, exist_ok=False)
    geometry = {}
    for angle in (0, 90, 180, 270):
        for state in ("Normal", "Damaged", "Ruin"):
            shift, data = caster(master, angle, state)
            if state == "Normal":
                correction = shift
            prefix = (f"angle-{angle}/" if angle else "")+state.lower()
            geometry[prefix] = (f"CAST {correction[0]:.6f} {correction[1]:.6f} {len(data)}\n".encode()+data)
            print(slot, prefix, "shift", correction.round(3), "columns", np.count_nonzero(np.frombuffer(data, np.uint8)[1::2]), flush=True)

    def encode(file):
        d = file.read_bytes()
        key = file.relative_to(folder).as_posix()
        if d.startswith(b"WI7R "):
            target = d.decode("ascii").split()[1]
            if not target.replace("-", "").isalnum():
                raise ValueError("bad reference")
            return key, file.with_name(target+".wi7").relative_to(folder).as_posix(), None
        header, png = d.split(b"\x89PNG", 1)
        line, rest = header.split(b"\n", 1)
        fields = line.decode("ascii").split()
        n = int(fields[1])
        if fields[0] != "WI7B" or n != (64*int(fields[2])) << int(file.stem[-1]):
            raise ValueError(file)
        # Separate prefiltered levels for the three zoom bands.
        m = (96, 176, 248)[int(file.stem[-1])] if slot == "generator" else (168, 312, 480)[int(file.stem[-1])]
        fields[:2] = ["WI7C", str(m)]
        for i in (5, 6):
            fields[i] = str(float(fields[i])*m/n)
        im = Image.open(io.BytesIO(b"\x89PNG"+png))
        if im.size != (2*n, 2*n) or im.mode != "RGBA":
            raise ValueError(file)
        cast = geometry.get(key.rsplit("/", 1)[0], b"")
        return key, key, (" ".join(fields)+"\n").encode()+rest+cast+filter_maps(im, n, m)

    offsets, names = {}, {}
    with (out/"frames.wi7c").open("xb") as bank, ThreadPoolExecutor(workers) as pool:
        for i in range(0, len(files), 128):
            for key, target, payload in pool.map(encode, files[i:i+128]):
                if payload:
                    offsets[key] = (bank.tell(), len(payload))
                    bank.write(payload)
                names[key] = target
            if i % 2048 == 0:
                print(slot, i, len(files), bank.tell(), flush=True)
    with (out/"frames.idx").open("x", encoding="ascii", newline="\n") as index:
        print("WI7C", len(names), file=index)
        for key, target in names.items():
            print(key, target, *offsets[target], file=index)
    inventory = source.parent/"SHA256SUMS"
    digest = hashlib.sha256(inventory.read_bytes()).hexdigest()
    (out/"inventory.sha256").write_text(digest, encoding="ascii")
    print(slot, "poses", len(names), "records", len(offsets), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("slot", choices=["generator", "yard"])
    parser.add_argument("master", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--source", type=Path, default=Path("assets/relight"))
    parser.add_argument("--workers", type=int, default=6)
    args = parser.parse_args()
    build(args.source, args.master, args.output/args.slot, args.slot, args.workers)
