"""Compare isolated R1-B or R1-C screenshots and logs from Review-R1B.ps1."""
import argparse
import hashlib
import json
from pathlib import Path
import re

import numpy as np
from PIL import Image


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def pixels(path):
    with Image.open(path) as im:
        require(im.size == (1440, 900), path)
        return np.asarray(im.convert("RGB"))


def fields(line):
    return dict(re.findall(r"(\w+)=([^\s]+)", line))


def white(img):
    # The clipping indicator is not a physical light meter. Both boxes
    # are in the unchanged double-yard camera at 300 percent.
    return [int((img[546:661, x:x+126].min(2) >= 248).sum()) for x in (174, 654)]


def arc_candidates(frame, idle, after, index):
    """Keep the absolute threshold. Only a pixel identical in both idle
    controls at this location and in all three channels can be stationary."""
    x = (174, 654)[index]
    region = np.s_[546:661, x:x+126]
    rgb = frame[region]
    hot = rgb.min(2) >= 248
    steady = np.all(rgb == idle[region], 2) & np.all(rgb == after[region], 2)
    return hot & ~steady, hot & steady


def check(folder, expected):
    run = json.loads((folder / "run.json").read_text("utf-8-sig"))
    require(run["exit"] == 0 and run["exe"].lower() == expected, folder)
    log = (folder / "result.txt").read_text("utf-8-sig").splitlines()
    versions = [v for v in ("T69", "T71", "T01") if any("loaded ConstructionYard-"+v+" " in line for line in log)]
    require(len(versions) == 1, "wrong study")
    version = versions[0]
    continuous = run["option"].startswith("--r1c-")
    root, = folder.glob("R1C-*" if continuous else "R1B-*")
    if continuous:
        require(any("R1-C loaded ConstructionYard-"+version+" " in line for line in log), "wrong executable path")
        for tick in range(378, 385):
            pixels(root / "hybrid" / f"motion-{tick}.png")
    result = {}
    for mode in (("hybrid",) if continuous else ("realtime", "hybrid")):
        path = root / mode
        frames = {line.split()[2]: fields(line) for line in log if line.startswith(version+" "+mode+" ")}
        require(len(frames) == 103, "incomplete samples")
        for key, row in frames.items():
            require(int(row["vents"]) == 6, (key, "exhaust"))
            if key.startswith("motion-"):
                i = int(key[7:])
                count = 2 if 362 <= i <= 409 or 428 <= i <= 475 else 0
                require(int(row["work"]) == i and int(row["rotor"]) == i % 60, key)
                require(int(row["explicit"]) == count, (key, "arc count"))
        for a, b in (("work", "resumed"), ("no-funds", "no-funds-repeat")):
            require(np.array_equal(pixels(path / (a+".png")), pixels(path / (b+".png"))), (a, b))
        held, moved = frames["no-funds"], frames["no-funds-fans"]
        require(held["work"] == moved["work"] and held["rotor"] != moved["rotor"], "fan frozen")
        require(int(held["explicit"]) == 1 and int(frames["outage"]["explicit"]) == 2, "supply")
        require(int(frames["idle-again"]["work"]) == 0 and int(frames["loop"]["work"]) == 300, "return")
        fog = pixels(path / "fog-edge.png")
        # Actor counters alone can pass when a later shroud hides both yards.
        left, right = fog[400:650, 150:425], fog[400:650, 630:905]
        require(float(left.std()) > 10 and int(left.max()) > 180, "fog hid the friendly yard")
        require(np.all(right == right[0, 0]), "enemy light or geometry inside the shroud")
        heat = {key: white(pixels(path / (key+".png"))) for key in
                ("work", "no-funds", "outage", "motion-475", "motion-476", "motion-477", "fog-edge")}
        require(heat["fog-edge"][1] == 0, "right side remained bright in fog")
        # Night grade can put the fixed base lamp above the clipping
        # threshold. Reject even one non-stationary hot pixel. Confirm the
        # source with isolated circuits where the continuous study has them.
        idle = pixels(path / "night.png")
        after = pixels(path / "idle-again.png")
        stationary = {}
        for key, indices in (("no-funds", (1,)), ("no-funds-fans", (1,)),
                             ("motion-476", (0, 1)), ("motion-477", (0, 1))):
            frame = pixels(path / (key+".png"))
            stationary[key] = []
            for index in indices:
                residual, fixed = arc_candidates(frame, idle, after, index)
                require(not residual.any(), (key, index, "arc persisted"))
                stationary[key].append(int(fixed.sum()))
                if continuous and fixed.any():
                    x = (174, 654)[index]
                    region = np.s_[546:661, x:x+126]
                    group = pixels(root / "checks/lamp-384-2.png")[region]
                    torch = pixels(root / "checks/lamp-384-16.png")[region]
                    require(np.array_equal(frame[region][fixed], group[fixed]) and
                            (torch[fixed].min(1) < 248).all(), "unverified steady source")
        # A live torch in either box must fail the same detector.
        live = pixels(path / "motion-475.png")
        for index in (0, 1):
            require(arc_candidates(live, idle, after, index)[0].any(), "missing positive control")
        result[mode] = dict(frames=len(frames), nearWhite=heat, stationary=stationary,
                            friendlyStd=float(left.std()))
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("runs", nargs="+", type=Path)
    args = parser.parse_args()
    exe = digest(args.game / "wi_front.exe")
    details = {str(folder): check(folder, exe) for folder in args.runs}
    print(json.dumps(dict(exe=exe, details=details), indent=2))
