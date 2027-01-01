"""Optional site measurements. A normal, correctly bound yard needs no exception."""
import json
import math
import os
from pathlib import Path
import re

from bank import require


def section(key):
    default = Path(__file__).resolve().parents[2] / "quality" / "relight.local.json"
    path = Path(os.environ.get("WI_RELIGHT_PROFILE", default))
    if not path.is_file():
        raise ValueError(f"Missing local calibration for {key}. See docs/relight-tools.md")
    data = json.loads(path.read_text(encoding="utf-8-sig"))
    require(isinstance(data, dict) and data.get("format") == 1
            and isinstance(data.get(key), dict), f"Invalid calibration section {key}")
    return data[key]


def digest(value):
    require(isinstance(value, str) and re.fullmatch(r"[0-9a-f]{64}", value), "Invalid local digest")
    return value


def yard_release(value):
    versions = section("yardBundles")
    matches = [name for name, expected in versions.items() if digest(expected) == value]
    require(len(matches) == 1 and matches[0] in ("ConstructionYard-T69", "ConstructionYard-T71", "ConstructionYard-T01", "ConstructionYard-T04", "ConstructionYard-T06", "ConstructionYard-T10"),
            "wrong specimen")
    return matches[0]


def proxy_size(version, table, previous, mesh):
    # The current study has its own explicit approval. Never fall back to an older pin.
    config = section("yardProxyT04" if version=="ConstructionYard-T04" else "yardProxyT01" if version == "ConstructionYard-T01" else "yardProxy")
    require(version in ("ConstructionYard-T71", "ConstructionYard-T01", "ConstructionYard-T04") and config.get("version") == version
            and all(digest(config.get(k)) == v for k, v in
                    (("table", table), ("previous", previous), ("mesh", mesh))),
            "unknown occlusion binding")
    count = config.get("count")
    require(type(count) is int and count > 0, "invalid proxy count")
    return count


def openings(asset, inventory, count):
    item = section("openings").get(asset)
    require(isinstance(item, dict) and digest(item.get("inventory")) == inventory,
            "wrong site measurement version")
    for field in (("thresholds", "dorm") if count == 2 else ("thresholds",)):
        samples = item.get(field)
        require(isinstance(samples, list) and len(samples) == count
                and all(isinstance(p, list) and len(p) == 3
                        and all(type(n) in (float, int) and math.isfinite(n) for n in p)
                        for p in samples), "invalid site coordinates")
        require(len({tuple(p) for p in samples}) == count, "duplicate site coordinates")
    return item
