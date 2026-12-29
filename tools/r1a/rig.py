"""Extract measured mechanical streams and measured sockets. Never execute preview scripts."""
import ast
import base64
import json
import re
import struct
import zlib

import numpy as np

from bank import require, sha


def json_constant(text, prefix):
    return json.JSONDecoder().raw_decode(text.split(prefix, 1)[1].lstrip())[0]


def validated_proxy(data, mapped, mapping, version):
    if sha(data) == mapped["sha256"]:
        return mapped
    # Only individually pinned studies can reach the node-by-node checks below.
    from calibration import proxy_size
    count = proxy_size(version, sha(mapping), mapped["sha256"], sha(data))
    glb = json.loads(data[20:20+int.from_bytes(data[12:16], "little")])
    require(len(glb["meshes"]) == len(set(n["name"] for n in glb["nodes"])) == count == len(glb["nodes"]) == len(mapped["nodes"]), "proxy identities")
    rebound = []
    for i, (spec, node) in enumerate(zip(mapped["nodes"], glb["nodes"], strict=True)):
        require(spec["name"] == node["name"] and spec["track"] == node["extras"]["T07_track"]
                and i == spec["index"] == node["mesh"] and spec["parent"] is None
                and not set(node).intersection(("matrix","children")) and
                all(spec["rest"][k] == node.get(k, default) for k, default in
                    (("translation",[0]*3), ("rotation",[0,0,0,1]), ("scale",[1]*3))), "proxy correspondence")
        rebound.append(dict(spec, sourceMesh=i))
    print(version, "in-memory proxy binding verified", len(rebound), flush=True)
    return dict(mapped, nodes=rebound, sha256=sha(data))


def static_caster(data, nodes, writer):
    # Occlusion proxies are glTF Y-up. The moving mesh is already Blender Z-up.
    require(sha(data) == nodes["sha256"], "occlusion binding")
    magic, version, total, size, typ = struct.unpack_from("<4sIII4s", data)
    require((magic, version, total, typ) == (b"glTF", 2, len(data), b"JSON"), "proxy GLB")
    glb = json.loads(data[20:20+size])
    length, kind = struct.unpack_from("<I4s", data, 20+size)
    blob = memoryview(data)[28+size:]
    require(kind == b"BIN\0" and len(blob) == length and len(glb["buffers"]) == 1, "proxy buffer")

    def read(index, components):
        a = glb["accessors"][index]
        v = glb["bufferViews"][a["bufferView"]]
        dtype = {5123: "<u2", 5125: "<u4", 5126: "<f4"}[a["componentType"]]
        require(v["buffer"] == 0 and "byteStride" not in v and "sparse" not in a and
                a["type"] == ("VEC3" if components == 3 else "SCALAR"), "proxy layout")
        offset = v.get("byteOffset", 0)+a.get("byteOffset", 0)
        return np.frombuffer(blob, dtype, a["count"]*components, offset).reshape(-1, 3)

    xyz, tris, base = [], [], 0
    for spec, node in zip(nodes["nodes"], glb["nodes"], strict=True):
        require(spec["name"] == node["name"] and spec["track"] == node["extras"]["T07_track"],
                "proxy node")
        require(spec.get("proxyMesh", node["mesh"]) == node["mesh"], "occlusion mesh")
        if spec["track"] != "base":
            continue
        require(spec["parent"] is None and not any(k in node for k in ("matrix", "rotation", "scale"))
                and spec["rest"]["translation"] == node.get("translation", [0]*3), "static transform")
        for prim in glb["meshes"][node["mesh"]]["primitives"]:
            require(prim.get("mode", 4) == 4, "nontriangle")
            p = read(prim["attributes"]["POSITION"], 3) + np.float32(spec["rest"]["translation"])
            i = read(prim["indices"], 1).astype("<u4")
            require(i.max() < len(p), "static index")
            xyz.append(p[:, [0, 2, 1]] * np.float32([1, -1, 1]))
            tris.append(i+base)
            base += len(p)
    points, indices = np.concatenate(xyz), np.concatenate(tris)
    if len(points) > 10**6:
        # Damaged proxies duplicate positions across material seams. Only
        # weld identical binary coordinates, preserving every face and winding.
        bits = np.ascontiguousarray(points).view("V12").ravel()
        _, keep, remap = np.unique(bits, return_index=True, return_inverse=True)
        points = points[keep]
        indices = remap.reshape(-1)[indices].astype("<u4")
        require(len(points) <= 10**6, "caster vertex budget")
    writer.put("caster/position", points)
    writer.put("caster/indices", indices)
    return len(xyz)


def finishes(source, writer):
    # Read the embedded texture array as data only. Resolve material names from its generator.
    text = source("Preview/Scene/Finishes.js").read_text("utf-8-sig")
    args = json.loads("[" + text.strip().removeprefix("YardData(").removesuffix(");") + "]")
    require(args[0] == "Finishes", "scan table")
    packed = base64.b64decode(args[2], validate=True)
    raw = zlib.decompress(packed)
    script = source("Master/Source/Geometry.py").read_text("utf-8-sig")
    lookup = re.search(r"tex\s*=\s*(\[[^\n]+\])\.index\(mat\['texture'\]\)", script)
    require(lookup is not None, "finish order")
    names = ast.literal_eval(lookup[1])
    require(len(set(names)) == len(names) == 6 and len(raw) == 6*1024**2, "finish layout")
    for name, image in zip(names, np.frombuffer(raw, "u1").reshape(6, 1024, 1024)):
        writer.put("finish/"+name, image)
    return names


def pack_motion(role, source, writer, clock, model, node_map, state="Normal"):
    objects = model["objects"]
    require([o["id"] for o in objects] == list(range(len(objects))), "object mapping")
    materials = model["materials"]
    require([m["id"] for m in materials] == list(range(len(materials))), "material mapping")
    routes = np.array([o["route"] for o in objects])
    with np.load(role("moving.Normal"), allow_pickle=False) as data:
        mesh = dict(data)
    n = len(mesh["position"])
    require(mesh["position"].shape == mesh["normal"].shape == (n, 3) and
            mesh["indices"].shape[1:] == (3,) and mesh["indices"].max() < n and
            mesh["material"].max() < len(materials) and
            np.array_equal(routes[mesh["object"]], mesh["route"]), "moving mesh mapping")
    require(set(np.unique(mesh["route"])) == {1, 2}, "moving routes")
    for field in ("position", "normal", "material", "object", "route", "indices"):
        writer.put("mesh/"+field, mesh[field])
    with np.load(role("poses.Normal"), allow_pickle=False) as data:
        matrices, ids = data["matrices"], data["objects"]
    require(sorted(ids.tolist()) == np.unique(mesh["object"]).tolist()
            and matrices.shape == (720, len(ids), 3, 4), "motion coverage")
    ids = ids.astype("<u2")
    require(clock["work"]["sample"] == node_map["clock"]["workSample"] == list(range(720))
            and node_map["clock"]["ageSample"] == list(range(clock["fan"]["count"])) == list(range(60)),
            "unexpected clock map")
    for part, route, count in [("fan", 1, 60), ("work", 2, 720)]:
        mask = routes[ids] == route
        writer.put(part+"/objects", ids[mask])
        writer.put(part+"/matrices", matrices[:count, mask])
    require(np.count_nonzero(routes[ids] == 1) == 3, "fan count")
    mapped = node_map["states"][state]
    require(role("blocker.Normal") == source(mapped["path"]), "occlusion path")
    raw = role("blocker.Normal").read_bytes()
    resolved = validated_proxy(raw, mapped, role("channels").read_bytes(), clock["version"])
    count = static_caster(raw, resolved, writer)
    names = finishes(source, writer)
    require(all(o["texture"] in names for o in materials), "unresolved material")
    return dict(objects=objects, materials=materials, stationaryPrimitives=count, finishes=names,
                space="Blender XYZ. z up, positive depth away. Local mesh transformed by row-major 3x4, normals inverse transpose.")


def relative(view, xyz):
    """SITE x,y are already projected, positive down. Never apply camera pitch twice."""
    size = view["unitsPerSourcePixel"]
    xy = (np.array(view["siteOrigin"]) + np.array(xyz[:2])/view["siteSpan"])*view["source"]
    return [*((xy - view["anchor"])*size).tolist(), xyz[2]*view["source"]*size/view["siteSpan"]]


def pack_rig(view, timeline, lamps, site, contacts, renderer, basis, state="Normal"):
    require(view["siteSpan"] == site["span"] and view["siteOrigin"] == site["origin"], "site mismatch")
    require(timeline["weld"]["intervals"] == [[362, 409], [428, 475]], "weld window")
    ticks = [k for lo, hi in timeline["weld"]["intervals"] for k in range(lo, hi+1)]
    arcs = view["arc"][state]
    require([o["tick"] for o in arcs] == ticks == contacts["liveTicks"] and
            len(contacts["samples"]) == len(ticks), "arc schedule")
    require(len(lamps["rig"]) == 720, "rig length")
    require(timeline["fan"]["clock"] == "age" and timeline["weld"]["requiresFunding"]
            and timeline["weld"]["supply"] == "backup", "power exception")
    for name, period in [("beacon", 120), ("entrance", 76)]:
        track = timeline[name]
        require(track["clock"] == "age" and track["sampleHz"] == 30 and
                2*len(track["curve"]) == track["periodTicks"] == period, name)
    orient = json_constant(renderer, "const orientation=")
    scale = view["source"]*view["unitsPerSourcePixel"]/view["siteSpan"]
    axes = np.array(basis).reshape(2, 2)

    def socket(item):
        d = item.copy()
        d["relative"] = relative(view, d.pop("xyz"))
        for key in ("radius", "diameterPx", "speedPxPerSecond"):
            if key in d:
                d[key] *= scale
        if "group" in d:
            require(d["group"] in ("grid", "powered", "beacon", "entrance", "weld"), d["id"])
            x, y, z = orient[d["id"]]
            d["aim"] = [*(axes @ [x, y]).tolist(), z]
        return d

    static = [socket(i) for i in lamps["static"]]
    vents = [socket(i) for i in site["fx"][state.lower()] if i["type"] == "vent"]
    require(len(vents) == 3 and all(x["powerIndependent"] for x in vents), "vents")
    rig, live = [], {}
    for k in range(720):
        row = lamps["rig"][str(k)]
        require(len(set(i["id"] for i in row)) == len(row), ("duplicate lamp", k))
        moving = [socket(i) for i in row if i["group"] != "weld"]
        require({i["group"] for i in moving} == {"grid", "beacon"}, ("rig", k))
        rig.append(moving)
        weld = [socket(i) for i in row if i["group"] == "weld"]
        require(len(weld) == int(k in ticks), ("arc count", k))
        if weld:
            live[str(k)] = weld[0]
    for tick, arc, tip in zip(ticks, arcs, contacts["samples"], strict=True):
        row = live[str(tick)]
        fx = site["ejection"][state][str(tick)]
        require(tip["start"] == tip["through"] == tip["source"] == tick and
                np.allclose(row["relative"], arc["relative"], rtol=0, atol=2e-6) and
                np.allclose(relative(view, tip["site"][str(view["degrees"])]), arc["relative"], rtol=0, atol=2e-6)
                and fx["direction"] == arc["direction"], ("socket disagreement", tick))
        # One event drives the emitter and the lens. Do not keep a second lamp in rig.
        row.update(relative=arc["relative"], direction=arc["direction"], particleGain=fx["gain"],
                   contact=tip["contact"], normal=tip["normal"])
    return dict(static=static, rig=rig, vents=vents, arc=live, tipObject=contacts["node"],
                tipLocal=contacts["localTip"], halfAngle=contacts["suggestedHalfAngleDeg"],
                basis=basis, units="projected pixels from occupied center (+right,+down,+height)",
                gates={"powered":"powered","grid":"powered * night","beacon":"night * beacon(age)",
                       "entrance":"powered * entrance(age)","weld":"working * funded * live(work) * !cancelling"})
