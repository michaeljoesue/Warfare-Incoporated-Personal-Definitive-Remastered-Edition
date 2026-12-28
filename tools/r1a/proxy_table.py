"""Rebuild a game-side node table from the final, R0-verified occlusion exports."""
import json
import struct

from bank import require, sha


def reconcile(record, raw, expected):
    require(sha(raw) == expected, "mesh changed after inventory validation")
    magic, version, size, length, kind = struct.unpack_from("<4sIII4s", raw)
    require((magic, version, size, kind) == (b"glTF", 2, len(raw), b"JSON"), "proxy header")
    glb = json.loads(raw[20:20+length])
    nodes = glb["nodes"]
    require(len(nodes) == len(record["nodes"]) == len(glb["meshes"]) == len({n["name"] for n in nodes})
            and sorted(glb["scenes"][glb["scene"]]["nodes"]) == list(range(len(nodes))), "proxy identities")
    updated = []
    for index, (node, spec) in enumerate(zip(nodes, record["nodes"], strict=True)):
        require(spec["name"] == node["name"] and spec["track"] == node["extras"]["T07_track"]
                and index == spec["index"] == node["mesh"] and spec["parent"] is None
                and spec["pivotLocal"] == [0, 0, 0] and not {"matrix", "children"}.intersection(node)
                and all(spec["rest"][k] == node.get(k, default) for k, default in
                        (("translation", [0]*3), ("rotation", [0, 0, 0, 1]), ("scale", [1]*3))),
                "proxy correspondence")
        # sourceMesh indexes the artist's original model. Keep it intact.
        updated.append(dict(spec, proxyMesh=node["mesh"]))
    anims = glb.get("animations", [])
    clips = {c["clip"]: c for c in record["clips"]}
    require(len(anims) == len(clips) == len(record["clips"]) and
            set(clips) == {a["name"] for a in anims}, "animation inventory")
    for anim in anims:
        clip = clips[anim["name"]]
        ticks = clip["sourceTicks"]
        require(clip["fps"] == 60 and clip["clock"] in ("work", "age") and
                ticks == list(range(ticks[0], ticks[0]+len(ticks))), "clip clock")
        targets = set()
        for channel in anim["channels"]:
            track = channel["target"]
            index = track["node"]
            targets.add(index)
            require(nodes[index]["extras"]["T07_track"] == ("fans" if clip["clock"] == "age" else "work"),
                    "incorrect animation track")
            sample = anim["samplers"][channel["sampler"]]
            timeline = glb["accessors"][sample["input"]]
            values = glb["accessors"][sample["output"]]
            require(timeline["count"] == values["count"] == len(ticks)
                    and timeline["min"] == [0] and abs(timeline["max"][0]*60+1-len(ticks)) < .001,
                    "clip length")
        require(sorted(targets) == sorted(clip["targets"]), "clip targets")
    return dict(record, nodes=updated, sha256=expected)


def resolve(index, source):
    # convert.sources has already checked the review, the inventory digest
    # and every individual file. Pin each state independently a second time.
    inventory = {}
    for line in source("Master/SHA256SUMS.txt").read_text(encoding="utf-8-sig").splitlines():
        if line.strip():
            digest, name = line.split(maxsplit=1)
            inventory[name.replace("\\", "/")] = digest
    def read(name):
        data = source(name).read_bytes()
        require(sha(data) == inventory[name], "changed or unlisted input")
        return data
    original = json.loads(read(index["roles"]["channels"]))
    states = {}
    for state in ("Normal", "Damaged", "Ruin"):
        record = original["states"][state]
        name = record["path"]
        require(name == index["roles"]["blocker."+state], "proxy role")
        states[state] = reconcile(record, read(name), inventory[name])
    return dict(original, states=states)
