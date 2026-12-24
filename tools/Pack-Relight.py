#!/usr/bin/env python3
"""Convert aligned, straight-alpha Blender passes. Requires numpy, Pillow,
and (for EXR inputs) OpenEXR >= 3.3. No rendering or game files modified.

Usage: python Pack-Relight.py manifest.json NEW_OUTPUT_DIRECTORY
The output is a staged asset tree with a separate SHA256SUMS. Review before
merging into a private library. Never put the masters into the runtime tree.

Manifest example (all names relative to manifest, channels linear, except
BaseColor and Emission in PNG which are sRGB). Repeat the frame for other
poses. Layers are listed back-to-front and share the same camera. PositionWS
and signed NormalWS may be EXR channel lists or float32 .npy arrays. Instead
of PositionWS, Height can be supplied in game pixels as a float array, or
0..maxZ encoded as an 8-bit PNG. Blender +Y points away from the camera.
Named EXR channels use the form "passes.exr#ViewLayer.Normal.X,ViewLayer.Normal.Y,ViewLayer.Normal.Z".
Accepted group IDs are raw integers, not a grayscale ramp.

{
  "slot":"generator", "grid":[2,2], "angle":0, "fps":60,
  "camera":{"elevation":52, "roll":0, "worldSpan":80, "anchor":[512,512],
            "floorZ":0, "unitsPerTile":1, "maxZ":80},
  "frames":[{"pose":"idle","state":"normal",
    "layers":[{"BaseColor":"base.png","NormalWS":"normal.npy",
               "PositionWS":"position.npy","ORM":"orm.png","TeamColor":"paint.png",
               "Emission":"emit.png","LightGroup":"group.png"}],
    "sockets":[{"group":"grid","xyz":[0,8,12],"radius":17,
                "color":[1,0.6,0.3],"gain":1.2,"ground":true}]}]
}

Sockets use projected XY offsets from the footprint centre, plus height
above the ground, all in game pixels. Evaluate moving parents on export.
0 powered, 1 grid at night, 2 emergency beacon, 3 entrance on the body,
4 active weld, 5 independent reader, 6 occupied dormitory, 7 working.
All animation indices are zero-based. Nonzero angles are staged outside
the active slot. War Factory stays unmounted until its simulation fits.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import tempfile

import numpy as np
from PIL import Image

TRACKS = {
    "generator": (2, {"rotor": 120}),
    "yard": (4, {"idle": 60, "work": 720}),
    "barracks": (3, {"production": 216, "dispatch": 126, "queued": 126}),
    "warfactory": (4, {"idle": 60, "startup": 48, "production": 72,
                       "dispatch": 204, "queued": 204, "cancel": 18}),
}
GROUPS = ("powered", "grid", "beacon", "entrance", "weld", "reader", "dormitory", "working")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def number(value, low, high):
    require(type(value) in (float, int) and low <= value <= high, f"expected {low}..{high}, got {value}")
    return float(value)


def read_pass(folder, spec, key, cache):
    name, _, channels = spec.partition("#")
    path = (folder / name).resolve()
    require(path.is_relative_to(folder), "pass outside manifest directory")
    ext = path.suffix.lower()
    if ext == ".exr":
        import OpenEXR
        if path not in cache:
            with OpenEXR.File(str(path), separate_channels=True) as exr:
                require(len(exr.parts) == 1, "use a single EXR part with named channels")
                cache[path] = {k: v.pixels for k, v in exr.channels().items()}
        a = np.stack([cache[path][c] for c in channels.split(",")], axis=-1)
    elif ext == ".npy":
        a = np.load(path, allow_pickle=False)
    else:
        require(ext == ".png" and key != "PositionWS", "unsupported pass " + key)
        with Image.open(path) as p:
            require(p.mode in ("L", "RGB", "RGBA"), "use L, RGB or RGBA8 PNG")
            a = np.asarray(p, dtype=np.float32)
        if key != "LightGroup":
            a /= 255
        if key in ("Emission", "BaseColor"):
            a[..., :3] = np.where(a[..., :3] <= .04045, a[..., :3]/12.92, ((a[..., :3]+.055)/1.055)**2.4)
        if key == "NormalWS":
            a = a*2-1
    a = a.astype(np.float32)
    if a.ndim == 2:
        a = a[..., None]
    require(a.ndim == 3 and max(a.shape) <= 8192 and np.isfinite(a).all(), "invalid data in " + key)
    return a


def stack_layers(folder, layers, cam):
    cache = {}
    result = None
    for layer in layers:
        def channel(name, count):
            a = read_pass(folder, layer[name], name, cache)
            require(a.shape[-1] == count and (name == "BaseColor" or a.shape[:2] == rgb.shape[:2]),
                    "channel count or alignment " + name)
            return a
        rgb = channel("BaseColor", 3 if "Alpha" in layer else 4)
        alpha = channel("Alpha", 1) if "Alpha" in layer else rgb[..., 3:]
        normal = channel("NormalWS", 3)
        normal[..., 1] *= -1
        if "PositionWS" in layer:
            pos = channel("PositionWS", 3)
            z = (pos[..., 2:] - cam["floorZ"]) * (32 / cam["unitsPerTile"])
        else:
            z = channel("Height", 1)
            if layer["Height"].lower().endswith(".png"):
                z *= cam["maxZ"]
        orm = channel("ORM", 3) if "ORM" in layer else np.concatenate(
            [channel(k, 1) for k in ("AO", "Roughness", "Metallic")], -1)
        paint = channel("TeamColor", 1)
        emit = channel("Emission", 3)
        group = channel("LightGroup", 1)
        require(np.all((group >= 0) & (group < 8) & (group == np.floor(group))), "unknown circuit")
        require(np.all((alpha >= 0) & (alpha <= 1)), "invalid coverage")
        valid = alpha[:, :, 0] > .001
        require(np.all(np.linalg.norm(normal[valid], axis=1) > .25), "missing visible normal")
        require(np.all((z[valid] >= -.01) & (z[valid] <= cam["maxZ"]+.01)), "height range")
        for a in (rgb[..., :3], orm, paint, emit):
            require(np.all((a[valid] >= 0) & (a[valid] <= 1)), "normalise colour and masks to 0..1")
        # Lights are never painted in team colour. Store the strongest
        # contributing circuit separately from the filterable parameters.
        paint[np.max(emit, axis=2) > 0] = 0
        values = np.concatenate([rgb[..., :3], normal, z/cam["maxZ"], orm, paint, emit], -1)
        if result is None:
            result = np.zeros_like(values)
            coverage = np.zeros_like(alpha)
            ids = np.zeros_like(group)
            strength = np.zeros_like(alpha)
        require(values.shape == result.shape, "layers use different cameras")
        result = values * alpha + result * (1-alpha)
        coverage = alpha + coverage * (1-alpha)
        peak = np.max(emit, axis=2, keepdims=True) * alpha
        ids = np.where(peak > strength*(1-alpha), group, ids)
        strength = np.maximum(peak, strength*(1-alpha))
    require(result is not None and np.any(coverage > 0), "empty frame")
    return result, coverage, ids


def convert(data, tier):
    premul, coverage, ids = data
    side = max(coverage.shape[:2])

    def resize(a, discrete=False):
        h, w = a.shape
        canvas = Image.new("F", (side, side))
        canvas.paste(Image.fromarray(a), ((side-w)//2, (side-h)//2))
        return np.asarray(canvas.resize((tier, tier), Image.Resampling.NEAREST if discrete else Image.Resampling.BOX))

    alpha = resize(coverage[..., 0])
    values = np.stack([resize(a) for a in premul.transpose(2, 0, 1)], axis=-1)
    values /= np.maximum(.000001, alpha[..., None])
    normal = values[..., 3:6]
    normal /= np.maximum(.000001, np.linalg.norm(normal, axis=-1, keepdims=True))
    normal[alpha == 0] = [0, 0, 1]
    def rgba(color, a):
        return np.dstack([color, a])

    base = rgba(np.sqrt(values[..., :3]), alpha)
    nh = rgba(normal*.5+.5, values[..., 6])
    orm = values[..., 7:11]
    emission = rgba(np.sqrt(values[..., 11:14]), resize(ids[..., 0], True)/255)
    atlas = np.vstack([np.hstack([base, nh]), np.hstack([orm, emission])])
    return np.rint(255*atlas.clip(0, 1)).astype(np.uint8).tobytes()

def sockets_for(frame, span):
    sockets = []
    for lamp in frame.get("sockets", []):
        group = GROUPS.index(lamp["group"])
        x, y, z = lamp["xyz"]
        r, g, b = lamp["color"]
        ground = lamp.get("ground", False)
        require(type(ground) is bool, "ground must be boolean")
        sockets.append([group + (8 if ground and group != 3 else 0),
                        number(x, -span, span), number(y, -span, span), number(z, 0, 256),
                        number(lamp["radius"], .1, 256), *[number(c, 0, 1) for c in (r, g, b)],
                        number(lamp["gain"], 0, 16)])
    require(len(sockets) <= 32, "at most 32 fixtures per pose")
    return sockets


def build(manifest, output):
    manifest = manifest.resolve()
    config = json.loads(manifest.read_text(encoding="utf-8-sig"))
    slot = config["slot"]
    grid, tracks = TRACKS[slot]
    angle = config["angle"]
    require(type(angle) is int and (angle == 0 or (angle in (90, 180, 270) and slot in ("warfactory", "barracks"))),
            "angle must be a supported quarter turn")
    require(config["grid"] == [grid, grid] and config["fps"] == 60, "footprint or animation rate")
    cam = config["camera"]
    require(cam["elevation"] == 52 and cam["roll"] == 0, "expected orthographic 52-degree view")
    span = number(cam["worldSpan"], 8, 320)
    number(cam["unitsPerTile"], 1e-6, 1e6)
    number(cam["floorZ"], -1e6, 1e6)
    z = number(cam["maxZ"], .01, 256)
    require(not output.exists() and config["frames"], "supply frames and a new destination")
    hashes = []
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        stage = Path(tmp)/"assets"
        dims = None
        for frame in config["frames"]:
            pose, state = frame["pose"], frame["state"]
            require(state in ("normal", "damaged", "ruin"), "unknown structure state")
            if pose != "idle":
                name, _, index = pose.partition("-")
                require(name in tracks and index.isascii() and index.isdigit() and
                        str(int(index)) == index and int(index) < tracks[name], "invalid pose")
            require(state != "ruin" or pose == "idle", "ruins are static")
            data = stack_layers(manifest.parent, frame["layers"], cam)
            h, w = data[0].shape[:2]
            if dims is None:
                dims = (h, w)
            require(dims == (h, w), "camera dimensions changed")
            side = max(h, w)
            ax, ay = cam["anchor"]
            u = (number(ax, 0, w)+(side-w)//2)/side
            v = (number(ay, 0, h)+(side-h)//2)/side
            folder = stage/"relight"/slot
            if angle:
                folder = folder/f"angle-{angle}"
            folder = folder/state
            folder.mkdir(parents=True, exist_ok=True)
            sockets = sockets_for(frame, span)
            for quality in range(3):
                size = (64*grid) << quality
                header = ["WI7A", size, grid, grid, span, u*size, v*size, z, len(sockets)]
                lead = "".join(" ".join(map(str, row))+"\n" for row in [header, *sockets]).encode("ascii")
                require(len(lead) <= 4096, "oversize header")
                blob = lead + convert(data, size)
                file = folder/f"{pose}-{quality}.wi7"
                with file.open("xb") as stream:
                    stream.write(blob)
                hashes.append(hashlib.sha256(blob).hexdigest()+"  "+file.relative_to(stage).as_posix())
        (stage/"SHA256SUMS").write_text("\n".join(sorted(hashes))+"\n", encoding="ascii")
        stage.rename(output)
    print(f"{slot} {len(hashes)} runtime frames including tiers")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    build(args.manifest, args.destination)
