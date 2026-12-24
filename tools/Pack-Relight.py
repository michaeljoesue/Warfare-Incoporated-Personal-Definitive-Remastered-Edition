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
T07.1: all four slots accept 0/90/180/270 clockwise. Each direction is
an independent manifest. Default WI7B stores a lossless PNG atlas and a
WI7R sibling reference for repeated frames. "format":"WI7A" opts out and
supports the original eight groups and flattened poses only.

Optional root fields (same camera for all parts, states and poses):
 "circuits":[{"name":"rearDoor","trigger":"always","supply":"grid",
    "states":["normal","damaged"],"angles":[90,180,270],
    "period":76,"phase":0,"curve":[0.16,1,1,0.93,0.52,0.1,0]}],
 "fixtures":[{"group":"rearDoor","xyz":[0,-14,8],"radius":16,
              "color":[0.5,0.7,1],"gain":1.2,"ground":false}],
 "parts":[{"name":"fans","clock":"age","fps":30,"count":30,
           "frames":[{"state":"normal","pose":"frame-0","layers":[...]}]},
          {"name":"lintel","clock":"pose","plane":"front",
           "frames":[{"state":"normal","pose":"idle","layers":[...]}]}]
Custom names map to LightGroup 8..31 in declaration order. A trigger is
a preset name, always, night, dispatch, production, or stalled. Supply
is grid, backup, or outage. Curve samples divide a period of 60 Hz ticks
evenly (the example is illustrative). For exact door timing use trigger
"entrance" with supply "grid": custom doors use their own damage masks.
Age tracks loop on simulation time, pose tracks follow the producer and
both can fall back to idle. A part only appears in states it supplies.
List moving sockets on the corresponding part frame. Plain parts draw
over the base in order, then the exiting unit, then all front parts.
Keep each state, part and its references together when staging.

Optional "thresholds":{"near":[32,21],"far":[21,32]} on barracks or
"thresholds":{"vehicle":[48,48]} on warfactory gives projected offsets
from the footprint centre (game pixels, +Y down) for the start of the
walk. This is visual only. The rotated simulation owns landing cells.
Give a static fixture an "id" and override xyz or gain in a frame socket
of the same id. Put animated component sockets on that component only.
"""
import argparse
import hashlib
import io
import re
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


def stack_layers(folder, layers, cam, groups=8):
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
        require(np.all((group >= 0) & (group < groups) & (group == np.floor(group))), "unknown circuit")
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

def sockets_for(frame, span, groups=GROUPS, extended=False):
    sockets = []
    for lamp in frame.get("sockets", []):
        group = groups.index(lamp["group"])
        x, y, z = lamp["xyz"]
        r, g, b = lamp["color"]
        ground = lamp.get("ground", False)
        require(type(ground) is bool, "ground must be boolean")
        sockets.append([group + ((32 if extended else 8) if ground and group != 3 else 0),
                        number(x, -span, span), number(y, -span, span), number(z, 0, 256),
                        number(lamp["radius"], .1, 256), *[number(c, 0, 1) for c in (r, g, b)],
                        number(lamp["gain"], 0, 16)])
    require(len(sockets) <= 32, "at most 32 fixtures per pose")
    return sockets


def integer(v, low, high):
    require(type(v) is int and low <= v <= high, "expected bounded integer")
    return v


def label(v):
    require(isinstance(v, str) and re.fullmatch("[A-Za-z][A-Za-z0-9_-]{0,31}", v), "bad part or circuit name")
    return v


def controls(config):
    names = list(GROUPS)
    rows = []
    triggers = GROUPS + ("always", "night", "dispatch", "production", "stalled")
    for lamp in config.get("circuits", []):
        name = label(lamp["name"])
        require(name not in names and len(names) < 32, "duplicate or excess circuit")
        names.append(name)
        states = lamp.get("states", ["normal", "damaged"])
        angles = lamp.get("angles", [0, 90, 180, 270])
        require(all(s in ("normal", "damaged") for s in states) and
                all(type(a) is int and a in (0, 90, 180, 270) for a in angles), "bad circuit mask")
        mask = sum(1 << i for i, s in enumerate(("normal", "damaged")) if s in states)
        trigger = triggers.index(lamp.get("trigger", "always"))
        supply = ("grid", "backup", "outage").index(lamp.get("supply", "grid"))
        curve = lamp.get("curve", [1])
        require(1 <= len(curve) <= 128, "bad intensity curve")
        period = integer(lamp.get("period", 60), 1, 36000)
        phase = integer(lamp.get("phase", 0), 0, period-1)
        rows.append([trigger, supply, mask if config["angle"] in angles else 0, period, phase,
                     len(curve), *[number(x, 0, 4) for x in curve]])
    return names, rows


def components(config):
    records = {}
    for part in config.get("parts", []):
        name = label(part["name"])
        require(name.lower() not in records and len(records) < 12 and part["frames"], "invalid part")
        clock = ("pose", "age").index(part.get("clock", "pose"))
        count = integer(part.get("count", 1), 1, 720)
        fps = integer(part.get("fps", 60), 1, 60)
        phase = integer(part.get("phase", 0), 0, count-1)
        front = ("body", "front").index(part.get("plane", "body"))
        require(clock or (count, fps, phase) == (1, 60, 0), "pose follows producer clock")
        states = {frame["state"] for frame in part["frames"]}
        require(states <= {f["state"] for f in config["frames"]}, "orphan component state")
        for state in states:
            poses = {f["pose"] for f in part["frames"] if f["state"] == state}
            if clock and "idle" not in poses:
                require(all("frame-"+str(i) in poses for i in range(count)), "incomplete age loop")
        records[name.lower()] = ([name, front, clock, fps, count, phase], states, part["frames"])
    return list(records.values())


def fixtures(defaults, changes):
    lamps = list(defaults)
    known = {label(v["id"]): i for i, v in enumerate(lamps) if "id" in v}
    require(len(known) == sum("id" in v for v in lamps), "duplicate fixture id")
    updates = set()
    for socket in changes:
        if "id" in socket:
            identifier = label(socket["id"])
            require(identifier not in updates, "duplicate socket id")
            updates.add(identifier)
            if identifier in known:
                index = known[identifier]
                lamps[index] = dict(lamps[index], **socket)
                continue
        lamps.append(socket)
    return lamps


def thresholds(config, span):
    if "thresholds" not in config:
        return []
    lanes = {"barracks": ("near", "far"), "warfactory": ("vehicle",)}.get(config["slot"])
    table = config["thresholds"]
    require(lanes and isinstance(table, dict) and set(table) == set(lanes), "invalid exit lanes")
    points = []
    for name in lanes:
        x, y = table[name]
        points.extend([number(x, -span, span), number(y, -span, span)])
    return [["EXIT", len(lanes), *points]]


# Optional per-view, per-pose scenery. Coordinates use the same projected
# anchor/units as sockets. No filename, model or gameplay data in this block.
EMITTERS = ("exhaust", "vent", "damage", "electric", "weld", "dust", "destruction")


def site_rows(config, frame, part, state, span, extended):
    pad = [] if part else config.get("foundation", [])
    if "foundation" in frame:
        require(not part, "foundation belongs to the body")
        pad = frame["foundation"]
    fx = frame.get("emitters", None if part else config.get("emitters"))
    require(isinstance(pad, list) and (not pad or 3 <= len(pad) <= 64), "foundation vertices")
    if fx is None:
        fx = []
    require(isinstance(fx, list) and len(fx) <= 16, "emitter count")
    if not pad and not fx:
        return []
    require(extended, "site data requires WI7B")
    poly = [[number(x, -span, span), number(y, -span, span)] for x, y in pad]
    if poly:
        area = sum(a[0]*b[1]-a[1]*b[0] for a,b in zip(poly, poly[1:]+poly[:1]))
        require(abs(area) > .01 and len(set(map(tuple, poly))) == len(poly), "degenerate foundation")
    rows = []
    for source in fx:
        kind = source["type"]
        require(kind in EMITTERS, "unknown emitter type")
        x, y, z = source["xyz"]
        dx, dy, dz = [number(v, -1, 1) for v in source.get("direction", [0, 0, 1])]
        length = math.sqrt(dx*dx+dy*dy+dz*dz)
        require(length > .001, "zero direction")
        rows.append([EMITTERS.index(kind), number(x,-span,span), number(y,-span,span),
                     number(z,0,256), dx/length, dy/length, dz/length, number(source.get("gain",1),0,2)])
    return [["SITE",len(poly),len(rows)],*poly,*rows]


def pack_frame(rows, raw, size, extended):
    lead = "".join(" ".join(map(str, row))+"\n" for row in rows).encode("ascii")
    require(len(lead) <= (65536 if extended else 4096), "oversize header")
    if not extended:
        return lead + raw
    buf = io.BytesIO()
    Image.frombytes("RGBA", (2*size, 2*size), raw).save(buf, "PNG", compress_level=3)
    return lead + buf.getvalue()


def build(manifest, output):
    manifest = manifest.resolve()
    config = json.loads(manifest.read_text(encoding="utf-8-sig"))
    slot = config["slot"]
    grid, tracks = TRACKS[slot]
    angle = config["angle"]
    require(type(angle) is int and angle in (0, 90, 180, 270), "unsupported quarter turn")
    fmt = config.get("format", "WI7B")
    require(fmt in ("WI7A", "WI7B"), "unsupported format")
    extended = fmt == "WI7B"
    groups, circuits = controls(config)
    parts = components(config)
    require(extended or not (parts or circuits), "WI7A cannot store parts or circuits")
    require(config["grid"] == [grid, grid] and config["fps"] == 60, "footprint or animation rate")
    cam = config["camera"]
    require(cam["elevation"] == 52 and cam["roll"] == 0, "expected orthographic 52-degree view")
    span = number(cam["worldSpan"], 8, 320)
    exits = thresholds(config, span)
    # A supplied contour always wins. Automatically derive one only from
    # the matching tagged floor mesh in a complete, local master tree.
    if extended and "foundation" not in config and manifest.parent.parent.name == "T07":
        import runpy
        import struct
        import warnings
        utility = Path(__file__).with_name("StructureSpace.py")
        if utility.is_file():
            try:
                pad = runpy.run_path(str(utility))["foundation"](manifest, config)
                if pad:
                    site_rows({"foundation": pad}, {}, None, "normal", span, True)
                    config["foundation"] = pad
            except (OSError, ValueError, IndexError, KeyError, TypeError, StopIteration, OverflowError, struct.error) as exc:
                warnings.warn(f"Optional apron unavailable, using material heights: {exc}")
    require(extended or not exits, "WI7A has no thresholds")
    number(cam["unitsPerTile"], 1e-6, 1e6)
    number(cam["floorZ"], -1e6, 1e6)
    z = number(cam["maxZ"], .01, 256)
    require(not output.exists() and config["frames"], "supply frames and a new destination")
    hashes = []
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        stage = Path(tmp)/"assets"
        dims = None
        seen = {}
        jobs = [(None, frame) for frame in config["frames"]]
        jobs.extend((record, frame) for record, _, frames in parts for frame in frames)
        for record, frame in jobs:
            pose, state = frame["pose"], frame["state"]
            require(state in ("normal", "damaged", "ruin"), "unknown structure state")
            if pose != "idle":
                name, _, index = pose.partition("-")
                allowed = {"frame": record[4]} if record and record[2] else tracks
                require(name in allowed and index.isascii() and index.isdigit() and
                        str(int(index)) == index and int(index) < allowed[name], "invalid pose")
            require(state != "ruin" or pose == "idle", "ruins are static")
            data = stack_layers(manifest.parent, frame["layers"], cam, len(groups))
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
            if record:
                folder = folder/"parts"/record[0]
            folder.mkdir(parents=True, exist_ok=True)
            components_here = [] if record else [r for r, states, _ in parts if state in states]
            lamps = fixtures([] if record else config.get("fixtures", []), frame.get("sockets", []))
            site = site_rows(config, frame, record, state, span, extended)
            threshold = [] if record or state == "ruin" else exits
            sockets = sockets_for({"sockets": lamps}, span, groups, extended)
            if extended:
                for lamp in sockets:
                    idx = lamp[0] % 32
                    if idx >= 8 and circuits[idx-8][0] == 3:
                        lamp[0] = idx
            for quality in range(3):
                size = (64*grid) << quality
                header = [fmt, size, grid, grid, span, u*size, v*size, z, len(sockets)]
                if extended:
                    header.extend([len(circuits), len(components_here)])
                blob = pack_frame([header, *sockets, *circuits, *components_here, *threshold, *site],
                                  convert(data, size), size, extended)
                file = folder/f"{pose}-{quality}.wi7"
                if extended:
                    key = (folder, quality, hashlib.sha256(blob).digest())
                    if key in seen:
                        blob = f"WI7R {seen[key]}\n".encode("ascii")
                    else:
                        seen[key] = file.stem
                require(not file.exists(), "duplicate pose")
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
