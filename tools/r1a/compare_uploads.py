"""Check receptor, door, unit zoom and working-arm frames from one binary.

Run Review-Sites.ps1 -Cases Film and Review-R1B.ps1 -R1C -Cases GPU
twice, the second time with WI_R2_STANDARD_UPLOAD=1. Supply the four
individual run folders in normal/reference order, sites first. No writes.
"""
import argparse
import hashlib
import json
from pathlib import Path


def pictures(root, prefix, film):
    meta = json.loads((root / "run.json").read_text(encoding="utf-8-sig"))
    if meta["exit"] or not meta["exe"]:
        raise ValueError("incomplete run")
    directory, = root.glob(prefix + "-*")
    files = {p.relative_to(directory).as_posix(): p for p in directory.rglob("*.png")}
    if film:
        if not all(f"film/{i}.png" in files for i in range(240)) or len(files) < 285:
            raise ValueError("include the entire zoom, both doors and static states")
    elif not all(f"hybrid/motion-{i}.png" in files for i in (*range(354, 475, 2), 361, 367, 409, 427, 447, 475)):
        raise ValueError("missing working-arm frames")
    return meta["exe"].lower(), files


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").digest()


def compare(first, second, prefix, film):
    program, a = pictures(first, prefix, film)
    other, b = pictures(second, prefix, film)
    if program != other or a.keys() != b.keys():
        raise ValueError("mismatched capture set or executable")
    differences = []
    for key in sorted(a):
        if digest(a[key]) == digest(b[key]):
            continue
        from PIL import Image
        with Image.open(a[key]) as x, Image.open(b[key]) as y:
            if x.size != y.size or x.convert("RGB").tobytes() != y.convert("RGB").tobytes():
                differences.append(key)
    if differences:
        raise ValueError(f"{len(differences)} changed frames: {differences[:10]}")
    print(f"{prefix} {len(a)} identical frames")
    return program


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("film", "film_control", "yard", "yard_control"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    result = compare(args.film, args.film_control, "Stations", True)
    if compare(args.yard, args.yard_control, "R1C", False) != result:
        raise ValueError("different executable in the second pair")
