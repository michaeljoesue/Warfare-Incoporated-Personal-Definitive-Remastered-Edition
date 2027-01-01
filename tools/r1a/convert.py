"""R1-A. Build a fresh, private 0-degree intact Construction Yard study from the R0 lock."""
import argparse
import json
from pathlib import Path
import sys
import tempfile
import time

import numpy as np

from bank import Writer, require
from layers import LEVELS, TIMES, pack_lighting, pack_shell, pack_straight
from rig import json_constant, pack_motion, pack_rig
from verify import inspect

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/"quality"))
from audit_masters import SLOTS, digest, doc, read, verify
from lock_r0 import decode, file_under, placement, review_items, review_page


def sources(root, lock):
    registry = doc(lock)
    versions = [b["building"].rsplit("-", 1)[-1] for b in registry["buildings"]]
    page = review_page(root, versions)
    require(digest(page) == registry["reviewSha256"], "the active review differs from R0")
    item = review_items(root, page, versions)[0]
    locked = registry["buildings"][0]
    require(not locked["issues"] and locked["building"] in ("ConstructionYard-T69", "ConstructionYard-T71", "ConstructionYard-T01", "ConstructionYard-T04", "ConstructionYard-T06", "ConstructionYard-T10"), "unknown yard study")
    folder = root/item["path"]
    require(folder.resolve() == folder, "redirected source")
    inv = file_under(folder, "Master/SHA256SUMS.txt")
    require(digest(inv) == locked["inventory"], "inventory differs from R0")
    record = verify(root, SLOTS[0], item["ver"], True)
    require(not record["issues"] and record["verifiedFiles"] == locked["verifiedFiles"], record["issues"])
    require(locked["plan"] == item["plan"], "review placement changed")
    return folder, item, locked, registry["reviewSha256"]


def build(root, lock, output):
    folder, item, frozen, review_hash = sources(root, lock)

    def source(name):
        return file_under(folder, name)

    index = doc(source("Master/Relight/Index.json"))

    require(index["asset"] == frozen["building"], "wrong release")

    def role(key):
        return source(index["roles"][key])

    spec = doc(role("placement"))
    placement(item, spec, index)
    require(spec["grid"] == 32 and spec["body"] == [4, 4] and spec["zoomSizes"] == list(LEVELS),
            "floor or levels")
    view = dict(index["views"][0], source=index["source"])
    angle = spec["angles"][0]
    size = view["source"]
    timeline = doc(role("timeline"))
    require(timeline["fps"] == 60 and timeline["version"] == index["asset"]
            and index["weld60Hz"] == timeline["weld"]["intervals"], "clock")
    model = doc(role("objects.Normal"))
    table = doc(role("lights"))["0/Normal"]
    site = doc(role("site"))["0"]
    contacts = doc(role("weld"))["states"]["Normal"]
    renderer = read(role("renderer"))
    basis = json_constant(read(source("Preview/Projection.js")), "basis=")[0]
    lighting = doc(role("lighting"))
    sun = lighting["sun"]
    if index["asset"].endswith(("-T06", "-T10")):
        from integration import field_lighting
        sun = field_lighting(lighting, index["asset"].endswith("-T10"))["directions"]
    clocks = {k: timeline[k] for k in ("fan", "beacon", "entrance", "weld", "fps", "idle")}
    clocks["work"] = {k: timeline["work"][k] for k in ("start", "weld", "finish")}
    manifest = dict(asset=index["asset"], identity=frozen["inventory"], review=review_hash,
                    selection={"degrees": 0, "state": "Normal"}, levels=list(LEVELS),
                    canvas=size, grid=spec["grid"], body=spec["body"], pivot=view["anchor"],
                    views=angle["levels"], pitch=index["pitch"], span=angle["worldSpan"],
                    projection=view["blenderToSourcePixel"], unitsPerPixel=view["unitsPerSourcePixel"],
                    siteOrigin=view["siteOrigin"], siteSpan=view["siteSpan"], clock=clocks,
                    sun=sun, shellChannels=index["samples"]["Normal"],
                    color="scene-linear Rec709; straight surfaces; local layers additive, apply once",
                    depth="greater is farther", referenceOnly=["off", "glossy"],
                    rig=pack_rig(view, timeline, table, site, contacts, renderer, basis))
    node_map = doc(role("channels"))
    if index["asset"] in ("ConstructionYard-T01", "ConstructionYard-T04", "ConstructionYard-T06", "ConstructionYard-T10"):
        from proxy_table import resolve
        from rig import validated_proxy
        # Preserve the original strict release pins before deriving any new binding.
        validated_proxy(role("blocker.Normal").read_bytes(), node_map["states"]["Normal"],
                        role("channels").read_bytes(), index["asset"])
        node_map = resolve(index, source)
        (output / "game-node-map.json").write_text(json.dumps(node_map, sort_keys=True), encoding="utf8")
    with Writer(output) as writer:
        manifest["mesh"] = pack_motion(role, source, writer, timeline, model, node_map)
        print("Validated inventory, projection, moving geometry and lights", flush=True)
        row = view["layers"]["Normal"]
        shell = decode(source(row["shell"]), size)
        require(int(np.count_nonzero(shell["Coverage"])) == frozen["coverage"]["0/Normal"],
                "R0 silhouette")
        manifest["lamps"] = pack_shell(writer, shell, manifest["shellChannels"], model["objects"],
                                       len(model["materials"]))
        del shell
        print("Built three stationary material levels", flush=True)
        # Keep the Cycles glossy pass as an independent comparison, not a second specular term.
        for h, name in enumerate(TIMES):
            ray = decode(source(f"Master/Materials/Cycles/Normal-0-{h}.exr"), 2048)
            pack_straight(writer, "glossy/"+name,
                          {k: ray[k] for k in ("Coverage", "Glossy.R", "Glossy.G", "Glossy.B")}, True)
            del ray
        manifest["controls"] = pack_lighting(writer, role("localLightTests").parents[1],
                                               doc(role("localLightTests")), decode, size)
        from integration import returns
        returns(writer,index,role)
        writer.finish(manifest)
        print("Stored solar terms, separate fixture contributions and controls", flush=True)
    require(digest(review_page(root, [item["ver"]]*4)) == review_hash, "review changed during conversion")
    require(digest(source("Master/SHA256SUMS.txt")) == frozen["inventory"], "inventory changed")
    # Reject an in-place source edit even when the producer did not rebuild its checksum list.
    from audit_masters import checksums
    require(checksums(folder) == frozen["verifiedFiles"], "source changed")
    return dict(rawBytes=writer.source_bytes, uniqueBytes=sum(writer.sizes.values()),
                arrays=len(writer.arrays), blobs=len(writer.sizes))


def convert(root, lock, dest):
    root, lock, dest = root.resolve(), lock.resolve(), dest.absolute()
    require(not dest.exists() and not dest.is_symlink(), "select a new output directory")
    require(not dest.resolve().is_relative_to(root) and not dest.resolve().is_relative_to(lock.parent),
            "cannot write to master or R0 evidence")
    dest.parent.mkdir(exist_ok=True, parents=True)
    start = time.perf_counter()
    with tempfile.TemporaryDirectory(prefix=".r1a-", dir=dest.parent) as temp:
        output = Path(temp)/"bundle"
        output.mkdir()
        metrics = build(root, lock, output)
        built = time.perf_counter()
        report = inspect(output, lock)
        report["conversion"] = dict(**metrics, seconds=round(built-start, 3),
                                    readbackSeconds=round(time.perf_counter()-built, 3))
        (output/"report.json").write_text(json.dumps(report, indent=2), encoding="utf8")
        # Publication occurs only after independent readback, never into the live game.
        require(not dest.exists(), "output appeared during conversion")
        output.rename(dest)
    print(json.dumps(report["conversion"]))


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("structures", type=Path)
    ap.add_argument("r0_lock", type=Path)
    ap.add_argument("destination", type=Path)
    args = ap.parse_args()
    convert(args.structures, args.r0_lock, args.destination)
