"""Read-only WI project snapshot checks. Python 3.9+, no third-party dependencies.
Run: python check_data.py <source directory or GitHub ZIP>
Validates the local package directory and HD references, not the game runtime.
"""
import argparse
import json
import math
import re
import struct
import sys
from pathlib import Path
from zipfile import ZipFile, BadZipFile

def check(condition, issue):
    if not condition:
        raise ValueError(issue)

def pdb_names(data, label):
    # Record 0 is a 32-byte-entry directory. See data/update_text.py.
    count = struct.unpack_from(">H", data, 76)[0]
    offsets = [struct.unpack_from(">I", data, 78+8*i)[0] for i in range(count)] + [len(data)]
    check(count > 1 and offsets[0] >= 78+8*count, label+" header")
    for i, (start, end) in enumerate(zip(offsets, offsets[1:])):
        check(6 <= end-start and end <= len(data), f"{label}: record {i} range")
        mode, raw, stored = struct.unpack_from(">HHH", data, start)
        check(stored == end-start-6, f"{label}: record {i} length")
        if i == 0:
            check(not mode and raw == stored and stored % 32 == 0, label+" directory length")
    names = []
    for pos in range(offsets[0]+6, offsets[1], 32):
        name, length, first = struct.unpack_from(">29sBH", data, pos)
        name = name.split(b"\0")[0].decode("latin-1")
        check(name and first > 0 and length > 0 and first+length <= count, label+" entry "+name)
        names.append(name)
    check(names == sorted(set(names)), label+" duplicate or unsorted entries")
    return set(names)

def hdp_names(data, label):
    # Layout follows game/sdl/hdsprites.cpp LoadPack. Do not decode pixel payloads.
    sig, count = struct.unpack_from("<4sI", data)
    check(sig == b"HDP1" and count > 0, label+" HDP header")
    pos = 8
    found = set()
    for _ in range(count):
        size = data[pos]
        pos += 1
        key = data[pos:pos+size].decode("ascii")
        pos += size
        check(key and key not in found, label+" invalid or duplicate picture "+key)
        found.add(key)
        x, y, scale = struct.unpack_from("<fff", data, pos)
        pos += 12
        check(all(math.isfinite(v) for v in (x,y,scale)) and scale > 0, label+" geometry "+key)
        for layer in ("picture", "team"):
            length = struct.unpack_from("<I", data, pos)[0]
            pos += 4
            if layer == "team" and length == 0:
                continue
            check(length >= 14 and pos+length <= len(data), f"{label}: {key} {layer} length")
            tag, width, height = struct.unpack_from(">4sII", data, pos)
            check(tag == b"qoif" and width and height, f"{label}: {key} {layer} header")
            pos += length
    check(pos == len(data), label+" unexpected trailing bytes")
    return found

def inspect(read):
    presets = json.loads(read("CMakePresets.json").decode("utf-8-sig"))
    print("CMake configure:", [k["name"] for k in presets["configurePresets"]])
    print("CMake build:", [k["name"] for k in presets["buildPresets"]])
    data = pdb_names(read("game/htdata832.pdb"), "htdata832")
    sound = pdb_names(read("game/htsfx.pdb"), "htsfx")
    print(f"PDB directory entries: game={len(data)}, sound={len(sound)}")
    levels = {s.lower()[:-4] for s in data if re.fullmatch(r"[scm]_\d+\.lvl",s,re.I)}
    build = read("data/build.py").decode("utf-8-sig")
    lists = re.findall(r"(?:GRASSY|DESERT)_LEVELS\s*=\s*'''(.*?)'''\.split\(\)", build, re.S)
    check(len(lists) == 2, "Expected two level lists in data/build.py. Check the new format.")
    target = {item.lower() for group in lists for item in group.split()}
    check(target == levels, "Level list mismatch: "+repr(sorted(target ^ levels)))
    for key in sorted(levels):
        check(read("data/"+key.upper()+".ld"), "Missing level source "+key)
        for ext in (".tmap",".trmap"):
            check(key+ext in data, "Missing terrain data "+key+ext)
    print("Level sources and PDB match:", {k:sum(s.startswith(k+"_") for s in levels) for k in "scm"})
    print("M maps:", " ".join(sorted(s for s in levels if s.startswith("m_"))))
    manifest = read("data/hd/manifest.txt").decode("utf-8-sig")
    refs = {}
    strips = 0
    for no, row in enumerate(manifest.splitlines(),1):
        if not row.strip() or row.startswith("#"):
            continue
        fields = row.split("\t")
        check(fields[0]=="strip" and len(fields)>=4, f"Manifest row {no}")
        params = dict(field.split("=",1) for field in fields[3:] if "=" in field)
        if "pics" not in params and params.get("none") == "1":
            continue
        pack, prefix = params["pics"].split("/",1)
        check(re.fullmatch(r"[A-Za-z0-9_-]+",pack), f"Invalid pack on row {no}")
        size = int(params["n"])
        check(0 < size <= 100000, f"Manifest frame count on row {no}")
        strips += 1
        for variant in (("h","d") if "{V}" in prefix else ("",)):
            for i in range(size):
                refs.setdefault(pack,set()).add(prefix.replace("{V}",variant)+f"{i:03d}")
    check(refs, "Empty manifest")
    total = 0
    for pack in sorted(refs):
        pictures = hdp_names(read("data/hd/"+pack+".hdp"),pack)
        total += len(pictures)
        missing = refs[pack]-pictures
        check(not missing, pack+" missing pictures: "+repr(sorted(missing)[:8]))
        if pack in ("trooper","guard"):
            print(f"  {pack}: {len(refs[pack])} unique references, {len(pictures)} pictures")
    print(f"HD: {len(refs)} packs, {strips} strips with pictures, {total} pictures, "
          f"{sum(map(len, refs.values()))} unique referenced pictures")
    print("PASS: static data checks only. No compilation, runtime or visual verification in this step.")

def run(path):
    if path.is_dir():
        inspect(lambda name: (path/name).read_bytes())
        return
    with ZipFile(path) as z:
        anchor = "game/htdata832.pdb"
        roots = [n[:-len(anchor)] for n in z.namelist() if n==anchor or n.endswith("/"+anchor)]
        check(len(roots)==1,"Expected exactly one repository in the ZIP.")
        if re.fullmatch(rb"[0-9a-f]{40}",z.comment):
            print("ZIP revision:",z.comment.decode())
        inspect(lambda name:z.read(roots[0]+name))

if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", nargs="?", default=".", type=Path)
    try:
        run(parser.parse_args().source)
    except (BadZipFile, OSError, KeyError, ValueError, IndexError, struct.error) as exc:
        print("FAIL:",exc, file=sys.stderr)
        sys.exit(1)
