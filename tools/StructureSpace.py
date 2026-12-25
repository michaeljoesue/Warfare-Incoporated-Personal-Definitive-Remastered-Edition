"""Read a static glTF 2.0 occlusion mesh offline. All output is diagnostic.

Run with one or two structure roots containing Placement.json and T07/.
No mesh is distributed or used by simulation. Heights and projected floor
offsets are logical pixels. The 0.25 px scan envelope fills internal holes.
"""
import argparse
import json
from pathlib import Path
import struct

import numpy as np


def document(path):
    data = path.read_bytes()
    magic, version, length, size, chunk = struct.unpack_from("<4s4I", data)
    if (magic, version, length, chunk) != (b"glTF", 2, len(data), 0x4E4F534A):
        raise ValueError("expected GLB 2.0")
    doc = json.loads(data[20:20+size])
    binary_size, tag = struct.unpack_from("<II", data, 20+size)
    if tag != 0x004E4942 or binary_size+28+size != length:
        raise ValueError("expected embedded BIN")

    def read(index, position=None):
        a = doc["accessors"][index]
        view = doc["bufferViews"][a["bufferView"]]
        if "sparse" in a or view["buffer"] != 0:
            raise ValueError("only dense, embedded geometry is supported")
        dtype = {5121: "u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}[a["componentType"]]
        if position is not None and (a["type"], dtype == "<f4") != (("VEC3", True) if position else ("SCALAR", False)):
            raise ValueError("unexpected position or index")
        offset = view.get("byteOffset", 0) + a.get("byteOffset", 0)
        count = a["count"]
        channels = {"SCALAR": 1, "VEC3": 3, "VEC4": 4}[a["type"]]
        if position is None and dtype != "<f4":
            raise ValueError("expected float samples")
        width = channels*np.dtype(dtype).itemsize
        stride = view.get("byteStride", width)
        if (offset < 0 or stride < width or not 0 < count <= 10000000
                or offset + (count-1)*stride + width > binary_size):
            raise ValueError("invalid mesh bounds")
        return np.ndarray((count, channels) if channels > 1 else (count,), dtype, data, 28+size+offset,
                          (stride, 4) if channels > 1 else (stride,))
    return doc, read


def triangles(path, pad_only=False, exclude=()):
    doc, read = document(path)

    todo = [(i, np.eye(4)) for i in doc["scenes"][doc.get("scene", 0)]["nodes"]]
    seen = set()
    while todo:
        index, parent = todo.pop()
        if index in seen:
            raise ValueError("duplicate node")
        seen.add(index)
        node = doc["nodes"][index]
        if "skin" in node:
            raise ValueError("flatten the occlusion model before measuring")
        apron = node.get("extras", {}).get("T07_layer") == "apron"
        if "matrix" in node:
            mat = np.reshape(node["matrix"], (4, 4)).T
        else:
            x, y, z, w = node.get("rotation", (0, 0, 0, 1))
            rot = np.array([[1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)],
                            [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)],
                            [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]])
            mat = np.eye(4)
            mat[:3, :3] = rot @ np.diag(node.get("scale", (1, 1, 1)))
            mat[:3, 3] = node.get("translation", (0, 0, 0))
        mat = parent @ mat
        todo.extend((i, mat) for i in node.get("children", []))
        if "mesh" not in node or (pad_only and not apron) or index in exclude:
            continue
        for item in doc["meshes"][node["mesh"]]["primitives"]:
            if item.get("mode", 4) != 4:
                raise ValueError("triangles required")
            pos = read(item["attributes"]["POSITION"], True)
            xyz = (pos @ mat[:3, :3].T + mat[:3, 3])[:, [0, 2, 1]] * [1, -1, 1]
            if not np.isfinite(xyz).all():
                raise ValueError("nonfinite geometry")
            if "indices" in item:
                xyz = xyz[read(item["indices"], False)]
            yield apron, xyz.reshape(-1, 3, 3)


def project(root, config, pad_only=False, state="Normal", exclude=()):
    placement = json.loads((root/"Placement.json").read_text(encoding="utf-8-sig"))
    info = next(p for p in placement["angles"] if p["degrees"] == config["angle"])
    camera = config["camera"]
    if (info["bodyAnchor"] != camera["anchor"] or
            abs(info["worldSpan"]-camera["worldSpan"]) > .001):
        raise ValueError("placement does not match the material camera")
    matrix = np.array(info["camera"]["matrix"])[:2, :2]*[1, -1]
    scale = 32/camera["unitsPerTile"]
    pads, solids = [], []
    # A decimated shadow proxy can include raised machinery in its floor.
    # Use the authored floor in preference to that proxy when available.
    source = root/"Model3D"/"GLB"/(state+".glb")
    proxy = root/"Model3D"/"Occlusion"/(state+".glb")
    detailed = list(triangles(source, True)) if source.is_file() else []
    pieces = detailed.copy()
    if not (pad_only and detailed):
        pieces.extend((a, t) for a, t in triangles(proxy, pad_only, exclude) if not (a and detailed))
    for apron, xyz in pieces:
        xyz[:, :, :2] = xyz[:, :, :2] @ matrix
        xyz[:, :, 2] -= camera["floorZ"]
        (pads if apron else solids).append(xyz*scale)
    if not pads or (not pad_only and not solids):
        raise ValueError("missing floor or body mesh")
    return np.concatenate(pads), None if pad_only else np.concatenate(solids)


def envelope(tri, axis=0):
    # Intersect edges with parallel scan lines (4 samples per logical pixel).
    a = tri[:, :, [axis, 1-axis]].reshape(-1, 2)
    b = tri[:, [1, 2, 0]][:, :, [axis, 1-axis]].reshape(-1, 2)
    if not len(a) or np.max(abs(a)) > 512:
        raise ValueError("empty or out-of-range geometry")
    swap = a[:, 1] > b[:, 1]
    a[swap], b[swap] = b[swap], a[swap]
    start = np.ceil(a[:, 1]*4-.5).astype(int)
    counts = np.ceil(b[:, 1]*4-.5).astype(int)-start
    lo = np.full(4096, np.inf)
    hi = -lo.copy()
    for offset in range(0, len(counts), 1024):
        count = counts[offset:offset+1024]
        index = np.repeat(np.arange(len(count))+offset, count)
        row = start[index]+np.arange(len(index))-np.repeat(count.cumsum()-count, count)
        d = b[index]-a[index]
        x = a[index, 0]+((row+.5)*.25-a[index, 1])*d[:, 0]/d[:, 1]
        np.minimum.at(lo, row+2048, x)
        np.maximum.at(hi, row+2048, x)
    return lo, hi


def simplify(points, tolerance):
    keep = {0, len(points)-1}
    stack = [(0, len(points)-1)]
    while stack:
        i, j = stack.pop()
        vec = points[j]-points[i]
        error = abs((points[i:j+1]-points[i]) @ np.array([-vec[1], vec[0]]))
        k = int(error.argmax())
        if 0 < k < j-i and error[k] > tolerance*np.linalg.norm(vec):
            keep.add(i+k)
            stack.extend([(i, i+k), (i+k, j)])
    return points[sorted(keep)]


def outline(pad):
    lo, hi = envelope(pad)
    ok = np.isfinite(lo)
    y = (np.flatnonzero(ok)-2047.5)*.25
    if len(y) < 2 or np.max(np.diff(y)) > .26:
        raise ValueError("use an explicit outline for disconnected pads")
    for tolerance in (.32, .5, .75, 1):
        sides = [simplify(np.column_stack((x[ok], y)), tolerance) for x in (lo, hi)]
        polygon = np.concatenate((sides[0], sides[1][::-1])).round(3).tolist()
        if len(polygon) <= 64 and len({tuple(p) for p in polygon}) == len(polygon):
            return polygon
    raise ValueError("provide an explicit outline for this pad")


def foundation(manifest, config):
    if len(manifest.parents) < 3:
        return []
    root = manifest.parents[2]
    if manifest.parent.parent.name != "T07" or not (root/"Placement.json").is_file() or not (
            (root/"Model3D"/"Occlusion"/"Normal.glb").is_file() or (root/"Model3D"/"GLB"/"Normal.glb").is_file()):
        return []
    return outline(project(root, config, True)[0])

def measure(root, state="Normal", ceiling=18):
    result = {}
    for angle in (0, 90, 180, 270):
        path = root/"T07"/str(angle)/"manifest.json"
        cfg = json.loads(path.read_text(encoding="utf-8-sig"))
        if cfg["angle"] != angle:
            raise ValueError("angle mismatch")
        pad, mesh = project(root, cfg, state=state)
        # Lower bound on free space: include a whole triangle if even one
        # vertex lies below the probe height. Never use this to open a cell.
        bottom = mesh[:, :, 2].min(axis=1)
        layers = {"pad": pad, "base": mesh[bottom <= 4],
                  "body": mesh[bottom <= ceiling], "roof": mesh}
        report = {"angle": angle, "grid": cfg["grid"], "foundation": outline(pad),
                  "ceiling": ceiling, "bounds": {}, "elevated": int(np.sum(bottom > ceiling))}
        for key, data in layers.items():
            values = data.reshape(-1, 3)
            report["bounds"][key] = np.r_[values.min(0), values.max(0)].round(3).tolist()
        result[angle] = (report, {k: [envelope(t, axis) for axis in (0, 1)] for k, t in layers.items()})
    return result


def compare(first, second):
    for a, (left, lhs) in first.items():
        for b, (right, rhs) in second.items():
            for axis, label in enumerate(("E", "S", "W", "N")):
                coord = axis % 2
                half = 16*(left["grid"][coord]+right["grid"][coord])
                for gap in (0, 1, 2):
                    distances = {}
                    for layer in lhs:
                        one, two = lhs[layer][coord], rhs[layer][coord]
                        if axis >= 2:
                            one, two = two, one
                        separation = np.min(two[0]-one[1])+half+gap*32
                        distances[layer] = round(float(separation), 3) if np.isfinite(separation) else None
                    width = distances["body"]
                    # A necessary cross-section check only. Does not account
                    # for path curvature, corners, docking or moving traffic.
                    thin = [r for r in (6, 8, 9, 10) if width is not None and width < 2*r]
                    yield dict(first=a, second=b, direction=label, gap=gap, t03Width=gap*32,
                               crossSection=distances, tooNarrowForRadii=thin)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("first", type=Path)
    parser.add_argument("second", type=Path, nargs="?")
    parser.add_argument("--state", choices=["Normal", "Damaged", "Ruin"], default="Normal")
    parser.add_argument("--ceiling", type=float, default=18)
    options = parser.parse_args()
    if not 4 <= options.ceiling <= 256:
        parser.error("provide a test height in [4,256]")
    one = measure(options.first, options.state, options.ceiling)
    output = {"state": options.state, "first": [v[0] for v in one.values()]}
    if options.second:
        two = measure(options.second, options.state, options.ceiling)
        output["second"] = [v[0] for v in two.values()]
        output["pairs"] = list(compare(one, two))
    print(json.dumps(output, indent=2, allow_nan=False))
