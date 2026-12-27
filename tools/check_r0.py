"""Validate the two frozen R0 packages' review logs and build a local image index."""
import argparse
from decimal import Decimal
import hashlib
import json
from pathlib import Path
import re
import struct


def require(condition, what):
    if not condition:
        raise ValueError(str(what))


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def fields(line):
    return dict(re.findall(r"(\w+)=([^\s]+)", line))


def shot(path):
    with path.open("rb") as f:
        header = f.read(24)
        require(header[:16] == b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR", path)
        f.seek(-12, 2)
        require(f.read() == b"\0\0\0\0IEND\xaeB\x60\x82", path)
    return struct.unpack(">II", header[16:])


def check_order(data, key):
    # front_light.inc prints TIMING p99 at 0.001 ms but the adjacent summary at
    # 0.01 ms. Only compare overlapping rounding intervals on those mixed rows.
    # Keep original numeric strings for performance limits and display.
    values = [Decimal(data[k]) for k in ("median_ms", "p95_ms", "p99_ms", "max_ms") if k in data]
    require(all(x.is_finite() and x > 0 for x in values), key)
    for i, x in enumerate(values):
        for y in values[i+1:]:
            if x <= y:
                continue
            mixed = key.startswith(("DUO/", "MORNING/", "CAST/")) and {x.as_tuple().exponent, y.as_tuple().exponent} == {-2, -3}
            require(mixed and x - y < Decimal("0.0055"), key)


def timings(log, prefix):
    results = {}
    p99 = None
    for line in log.splitlines():
        data = fields(line)
        if line.startswith("TIMING "):
            p99 = data["p99_ms"]
        if "p95_ms" not in data:
            continue
        if line.startswith("NIGHT LOAD "):
            key = line.split()[2] + "/" + data["vehicles"]
        elif line.startswith(("DUO ", "MORNING ", "CAST ")):
            key = line.split()[0] + "/" + data["zoom"]
            require(p99 is not None, key)
            data["p99_ms"], p99 = p99, None
        elif line.startswith("STAGGERED "):
            key = "STAGGERED/150"
        elif line.startswith("T07 scene="):
            key = data["scene"] + "/" + data["mode"]
        else:
            continue
        require(key not in results, "duplicate " + key)
        check_order(data, key)
        results[key] = data
    if prefix == "GPU":
        for n in (0, 100, 200, 500):
            require(f"1440x900/{n}" in results, f"missing load {n}")
    if prefix == "LightsGPU":
        required = {"DUO/1", "DUO/2", "DUO/3", "MORNING/3", "CAST/3", "STAGGERED/150",
                    "yards4/1", "yards4/2", "convoy500/1", "convoy500/2"}
        require(required <= results.keys(), required - results.keys())
    return results


def check_arcs(log, names):
    pairs = {}
    for line in log.splitlines():
        if line.startswith("PAIR "):
            tag = line.split()[1]
            data = fields(line)
            require(tag not in pairs and tag in names, tag)
            require(data["rejected"] == "0" and data["surfaces"] == "2", tag)
            pairs[tag] = data
    for angle in (0, 90, 180, 270):
        for state in ("day", "night", "weld", "stalled", "resumed", "damaged"):
            tag = f"pair-{angle}-{state}"
            require(tag in pairs, tag)
            if state in ("weld", "stalled", "resumed"):
                data = pairs[tag]
                require(data["stalled"] == str(int(state == "stalled")), tag)
                require(data["arcs"] == data["weld"] == str(int(state != "stalled")), tag)
    # The shipped fixture only forces a power cut on the front view.
    cut = pairs["pair-0-weld-outage"]
    require(cut["arcs"] == cut["shortage"] == cut["weld"] == "1", "outage")
    return len(pairs)


def review(root, builds, version, folder, kind, number):
    directory = root / folder / f"{kind}-{number}"
    record = read(directory / "run.json")
    expected = {"GPU": "--review-gpu", "LightsGPU": "--t07-gpu", "Library": "--check-library",
                "Field": "--review-library", "Smoke": "--smoke", "LightsCPU": "--t07-software",
                "TerrainGPU": "--terrain-gpu", "TerrainCPU": "--terrain-software"}
    require(record["exit"] == 0 and record["command"] == expected[kind] and record["round"] == number, directory)
    for key in ("exe", "inventory"):
        require(record[key].lower() == builds[version][key].lower(), f"{directory} {key}")
    output = (directory / "result.txt").read_bytes()
    require(hashlib.sha256(output).hexdigest() == record["logSha256"].lower(), directory)
    log = output.decode("utf-8-sig")
    if kind in ("Field", "Library"):
        require("missing=0 rejected=0 failed=0" in log and "hdBroken=0" in log, directory)
    if kind == "Field":
        for msg in ("fog=hidden", "FIELD replay=ok unchanged=ok", "SLOTS backup=ok damaged=refused",
                    "FIELD dock=unloading", "LIBRARY review="):
            require(msg in log, f"{directory} {msg}")
    if kind == "GPU":
        require("RENDER complete" in log and "REPLAY library=ok seek=ok" in log, directory)
    if kind == "Smoke":
        for msg in ("REPLAY V1 campaign+queue+vision=verified seek=ok mismatch=refused future=refused",
                    "BATTLE skirmish=ok saves=ok replay=ok"):
            require(msg in log, msg)
    images = {}
    for file in sorted(directory.rglob("*.png")):
        key = file.stem
        require(key not in images and file.resolve().is_relative_to(root), file)
        width, height = shot(file)
        require(width and height, file)
        images[key] = [file.relative_to(root).as_posix(), width, height]
    require(len(images) == record["screens"], directory)
    if kind == "Field":
        for tag in ("light-fog-modern", "light-generator-night", "light-yard-work",
                    "light-yard-no-funds", "light-yard-resumed", "light-yard-outage"):
            require(images[tag][1:] == [1440, 900], tag)
        for i in range(360):
            tag = "yard-frame-" + str(i)
            require(images[tag][1:] == [432, 432], tag)
    if kind in ("LightsGPU", "LightsCPU"):
        record["pairCount"] = check_arcs(log, images)
    if kind in ("TerrainGPU", "TerrainCPU"):
        driver = int(kind == "TerrainGPU")
        surfaces = ("GRASSLAND", "SNOW", "DESERT")
        perf = {}
        cold = {}
        for row in log.splitlines():
            if row.startswith("GROUND PERF "):
                args = fields(row)
                key = row.split()[2] + "/" + args["zoom"]
                values = [float(args[k]) for k in ("p50", "p95", "p99", "max")]
                require(key not in perf and 0 < values[0] <= values[1] <= values[2] <= values[3], key)
                perf[key] = args
            elif row.startswith("GROUND "):
                surface = row.split()[1]
                args = fields(row)
                require(surface not in cold and int(args["gpu"]) == driver, row)
                cold[surface] = float(args["ms"])
        require(set(cold) == set(surfaces) and all(x > 0 for x in cold.values()), "ground loads")
        require(set(perf) == {s + "/" + z for s in surfaces for z in ("100", "150", "300")}, "ground perf")
        require(all(any(name.startswith(s + "-") for name in images) for s in surfaces), "ground images")
        record["ground"] = perf
        record["firstMs"] = cold
    record["timings"] = timings(log, kind)
    return record, images


def collect(root, repeat, extras=False):
    builds = read(root / "builds.json")
    runs, scenes, first = {}, {}, {}
    for version, folder, kind, repeats in (
            ("T06", "T06-evidence", "Library", 1), ("T07", "T07-evidence", "Library", 1),
            ("T06", "T06-evidence", "Field", 1), ("T07", "T07-evidence", "Field", 1),
            ("T06", "T06-evidence", "GPU", 1), ("T07", "T07-timing", "GPU", repeat),
            ("T07", "T07-timing", "LightsGPU", repeat)):
        for n in range(1, repeats + 1):
            record, images = review(root, builds, version, folder, kind, n)
            runs[f"{version}/{kind}-{n}"] = record
            signature = {name: info[1:] for name, info in images.items()}
            if n > 1:
                require(signature == first[kind] and record["timings"].keys() == runs[f"{version}/{kind}-1"]["timings"].keys(),
                        f"{kind} round {n} differs from round 1")
                continue
            first[kind] = signature
            for name, info in images.items():
                scenes.setdefault(f"{kind}/{name}", {})[version] = info
    if extras:
        for kind in ("Smoke", "LightsCPU"):
            record, images = review(root, builds, "T07", "T07-extra", kind, 1)
            runs[f"T07/{kind}-1"] = record
            if kind == "LightsCPU":
                expected = {k for k in first["LightsGPU"] if k.startswith("pair-")}
                require({k for k in images if k.startswith("pair-")} == expected, "CPU/GPU state mismatch")
    paired = sum(len(s) == 2 for s in scenes.values())
    require(all(s["T06"][1:] == s["T07"][1:] for s in scenes.values() if len(s) == 2), "different image sizes")
    return {"paired": paired, "runs": runs, "scenes": scenes}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="private folder with builds.json and R0 review output")
    parser.add_argument("--rounds", type=int, choices=range(1, 11), default=3)
    parser.add_argument("--extras", action="store_true", help="also require Smoke and LightsCPU checks")
    options = parser.parse_args()
    root = options.directory.resolve(strict=True)
    report = collect(root, options.rounds, options.extras)
    encoded = json.dumps(report, ensure_ascii=False, indent=2)
    viewer = Path(__file__).with_name("r0-viewer.html").read_text(encoding="utf-8")
    require(viewer.count("/*SCENES*/{}") == 1, "viewer template")
    payload = json.dumps(report["scenes"], ensure_ascii=False).replace("<", r"\u003c")
    (root / "review.json").write_text(encoded + "\n", encoding="utf-8")
    (root / "index.html").write_text(viewer.replace("/*SCENES*/{}", payload), encoding="utf-8")
    print(f"R0: {len(report['runs'])} checks, {len(report['scenes'])} scenes, {report['paired']} pairs")


if __name__ == "__main__":
    main()
