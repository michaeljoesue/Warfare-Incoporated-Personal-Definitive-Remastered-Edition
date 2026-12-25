"""Offline rigid motion for the two T07 production rigs. No GLB enters the game."""
import json
import math
import numpy as np

from StructureSpace import document


def sample(times, values, at, rotation=False):
    """glTF LINEAR: clamp ends, shortest-path quaternion interpolation."""
    if (times.ndim != 1 or values.shape != (len(times), 4 if rotation else 3)
            or not np.all(np.diff(times) > 0) or not np.isfinite(times).all()
            or not np.isfinite(values).all() or not np.isfinite(at).all()):
        raise ValueError("invalid animation keys")
    t = np.clip(at, times[0], times[-1])
    hi = np.minimum(np.searchsorted(times, t), len(times)-1)
    lo = np.maximum(0, hi-1)
    w = ((t-times[lo])/np.maximum(times[hi]-times[lo], 1e-12))[:, None]
    a, b = values[lo], values[hi]
    if not rotation:
        return a+(b-a)*w
    dot = (a*b).sum(axis=1, keepdims=True)
    b = np.where(dot < 0, -b, b)
    theta = np.arccos(np.minimum(1, np.abs(dot)))
    # The common sin(theta) divisor cancels during normalization.
    q = np.where(theta < 1e-4, a+(b-a)*w, a*np.sin((1-w)*theta)+b*np.sin(w*theta))
    norm = np.linalg.norm(q, axis=1, keepdims=True)
    if np.any(norm < 1e-6):
        raise ValueError("singular quaternion")
    return q/norm


def transforms(node, tracks, count):
    if "matrix" in node:
        if tracks:
            raise ValueError("animated matrix needs TRS")
        return np.reshape(node["matrix"], (4, 4)).T
    mat = np.broadcast_to(np.eye(4), (count, 4, 4)).copy()
    mat[:, :3, 3] = tracks.get("translation", node.get("translation", [0]*3))
    q = tracks.get("rotation", node.get("rotation", [0, 0, 0, 1]))
    x, y, z, w = np.broadcast_to(q, (count, 4)).T
    mat[:, :3, :3] = np.array([[1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)],
                              [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)],
                              [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]]).transpose(2, 0, 1)
    mat[:, :3, :3] *= np.broadcast_to(tracks.get("scale", node.get("scale", [1]*3)), (count, 3))[:, None]
    return mat


class Clip:
    def __init__(self, doc, read, clip, steps, rate):
        frames = np.unique(list(steps.values()))
        self.lookup = {key: int(np.searchsorted(frames, value)) for key, value in steps.items()}
        self.times = frames/rate
        tracks = {}
        for channel in clip["channels"]:
            target = channel["target"]
            attr = target["path"]
            s = clip["samplers"][channel["sampler"]]
            if attr not in ("scale", "translation", "rotation") or s.get("interpolation", "LINEAR") != "LINEAR":
                raise ValueError("unsupported motion track")
            t = read(s["input"])
            tracks.setdefault(target["node"], {})[attr] = sample(t, read(s["output"]), self.times, attr == "rotation")
        self.moving = set()
        self.torch = None
        ids, points, matrices = [], [], []
        todo = [(n, np.eye(4), False) for n in doc["scenes"][doc.get("scene", 0)]["nodes"]]
        seen = set()
        while todo:
            index, parent, moving = todo.pop()
            if index in seen:
                raise ValueError("cyclic hierarchy")
            seen.add(index)
            node = doc["nodes"][index]
            matrix = parent @ transforms(node, tracks.get(index, {}), len(frames))
            moving = moving or index in tracks
            todo.extend((i, matrix, moving) for i in node.get("children", []))
            if not moving:
                continue
            if node.get("name") == "Robot.Torch":
                self.torch = matrix[:, :3, 3]
            if "mesh" not in node:
                continue
            if "skin" in node or node.get("extras", {}).get("T07_layer") == "apron":
                raise ValueError("expected rigid machinery above a fixed floor")
            self.moving.add(index)
            for primitive in doc["meshes"][node["mesh"]]["primitives"]:
                if primitive.get("mode", 4) != 4 or "targets" in primitive:
                    raise ValueError("expected rigid triangles")
                xyz = read(primitive["attributes"]["POSITION"], True)
                if "indices" in primitive:
                    xyz = xyz[read(primitive["indices"], False)]
                points.append(xyz)
                ids.append(np.full(len(xyz), len(matrices), np.int32))
                matrices.append(matrix)
        if not matrices:
            raise ValueError("no moving geometry")
        self.matrices = np.stack(matrices, axis=1)
        self.ids = np.concatenate(ids)
        self.points = np.column_stack((np.concatenate(points), np.ones(len(self.ids))))

    def pose(self, i, basis, cam):
        # Transform once per rigid primitive, then project to the same grid as CAST.
        world = np.einsum("nij,nj->ni", self.matrices[i, :, :3][self.ids], self.points)
        def project(xyz):
            out = xyz[..., [0, 2, 1]] * [1, -1, 1]
            out[..., :2] = out[..., :2] @ basis
            out[..., 2] -= cam["floorZ"]
            return out*(32/cam["unitsPerTile"])
        return project(world).reshape(-1, 3, 3), None if self.torch is None else project(self.torch[i])


def rig(root, slot, state):
    if state == "Ruin":
        return {}
    doc, read = document(root/"Model3D"/"Occlusion"/(state+".glb"))
    tracks = {a["name"]: a for a in doc["animations"]}
    anim = json.loads((root/"Animation.json").read_text(encoding="utf-8-sig"))
    if slot == "generator":
        rotor = anim["rotor"]
        samples = rotor["steps"]
        if len(tracks) != 1 or samples != [i//2 for i in range(120)]:
            raise ValueError("unrecognized rotor mapping")
        return {"rotor": Clip(doc, read, next(iter(tracks.values())),
                              {f"frame-{i}": i for i in range(rotor["count"])}, rotor["fps"])}
    work = anim["work"]["sample"]
    if len(work) != 720 or not all(isinstance(i, int) and 0 <= i < 720 for i in work):
        raise ValueError("invalid work source map")
    steps = {f"work-{i}": k for i, k in enumerate(work)}
    steps.update({f"idle-{i}": 0 for i in range(60)})
    steps["idle"] = 0
    fan = anim["fan"]
    return {"mechanism": Clip(doc, read, tracks["Production"], steps, 60),
            "fans": Clip(doc, read, tracks["Fans"],
                         {f"frame-{i}": i for i in range(fan["count"])}, fan["fps"])}


def bake(root, cfg, state, clips, raster):
    """Sparse independent intervals per moving layer. Keep holes above the static base."""
    if not clips:
        return {}
    cam = cfg["camera"]
    angles = json.loads((root/"Placement.json").read_text(encoding="utf-8-sig"))["angles"]
    info = next(a for a in angles if a["degrees"] == cfg["angle"])
    basis = np.array(info["camera"]["matrix"])[:2, :2]*[1, -1]
    size = math.ceil(cam["worldSpan"])
    parts = {part["name"]: part for part in cfg["parts"]}
    result = {}
    for name, clip in clips.items():
        part = parts[name]
        frames = [f for f in part["frames"] if f["state"] == state.lower()]
        if not frames:
            raise ValueError("missing moving layer")
        cache = {}
        for frame in frames:
            key = frame["pose"]
            i = clip.lookup[key]
            if i not in cache:
                mesh, torch = clip.pose(i, basis, cam)
                cells = np.frombuffer(raster(mesh, size), np.uint8).reshape(size, size, 2)
                y, x = np.nonzero(cells[:, :, 1])
                if not len(x):
                    raise ValueError(f"empty moving layer {name}")
                packed = np.column_stack((x, y, cells[y, x])).astype("<u2").tobytes()
                cache[i] = (packed, torch)
            packed, torch = cache[i]
            # Use the authored workpiece contact. Bias ejection away from the tool.
            axis = np.zeros(3)
            if torch is not None:
                for socket in frame.get("sockets", []):
                    if socket.get("group") == "weld":
                        x, y, z = socket["xyz"]
                        delta = np.array([x, y+.61566148*z, z])-torch
                        radius = np.linalg.norm(delta)
                        if .1 < radius < 32:
                            axis = delta/radius
                        break
            header = ("MOVE %d %.6f %.6f %.6f\n" % (len(packed)//8, *axis)).encode()
            result[f"parts/{name}/{key}"] = header+packed
    return result
