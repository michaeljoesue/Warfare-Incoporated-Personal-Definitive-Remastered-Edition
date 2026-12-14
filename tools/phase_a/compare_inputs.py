"""Read-only provenance checks for Phase A. No code from the ZIPs is run."""
import argparse
from hashlib import sha256
from pathlib import Path
import struct
import sys
from zipfile import BadZipFile, ZipFile

from check_data import check, inspect
from legacy_smoke import REVISION

REFERENCE = "b2c0208c63bb4ca3ebdc7d461674f93601dad513"
SYMBOLS = {
    "CMakeLists.txt": ["add_library(d2k_core STATIC", "add_library(d2k_frontend OBJECT"],
    "src/game/world.cpp": ["World::tick()", "checkEvents();", "modelUpdate();"],
    "src/platform/session.cpp": ["Session::update()", "tickAccumulator_", "Session::handleEvent("],
    "src/game/pathfind.cpp": ["PathFinder::findPath(", "PathFinder::dualTrace("],
    "src/game/modern_move.cpp": ["World::modernPlan(", "World::modernLineClear("],
    "src/game/economy.cpp": ["World::getRefineryIndex(", "World::updateHarvesting("],
    "src/game/production.cpp": ["World::updateProduction("],
    "src/game/mission.cpp": ["World::checkEvents("],
    "src/game/ai_modern.cpp": ["World::modernAiUpdate("],
    "src/game/sound_system.cpp": ["SoundSystem::positionalMix("],
    "src/game/shroud.cpp": ["World::revealUnitsSlice()"],
    "src/game/save_check.cpp": ["saveRoundTrip(", "worldStateHash("],
    "src/render/map_renderer.cpp": ["MapRenderer::draw(", "MapRenderer::drawShroud("],
}


def check_revision(archive, commit):
    check(archive.comment == commit.encode("ascii"), "ZIP revision mismatch")
    check(archive.testzip() is None, "ZIP checksum error")
    roots = [n[:-len("CMakeLists.txt")] for n in archive.namelist()
             if n.count("/") == 1 and n.endswith("/CMakeLists.txt")]
    check(len(roots) == 1, "Expected a GitHub source ZIP")
    return roots[0]


def compare(legacy, reference, installed):
    with ZipFile(legacy) as z:
        root = check_revision(z, REVISION)
        print("Legacy:", REVISION)
        inspect(lambda name: z.read(root + name))
        if installed:
            # Only data beside the executable, no profiles or save folders.
            names = [n for n in z.namelist() if n.startswith(root + "data/hd/")
                     and n.endswith((".hdp", "/manifest.txt"))]
            names += [root + "game/" + n for n in ("htdata832.pdb", "htsfx.pdb")]
            check(len(names) == 26, "Unexpected data inventory for the pinned build")
            for n in names:
                local = installed / ("hd" if "/hd/" in n else "") / Path(n).name
                check(local.read_bytes() == z.read(n), "Different data: " + local.name)
            exe = (installed / "HostileTakeover.exe").read_bytes()
            offset = struct.unpack_from("<I", exe, 60)[0]
            check(exe[:2] == b"MZ" and exe[offset:offset+6] == b"PE\0\0\x64\x86", "Expected PE x64")
            print("Matching deployed data:", len(names), "files. Local EXE x64 SHA256:", sha256(exe).hexdigest())
            print("Binary revision and runtime are not established by matching data.")
    with ZipFile(reference) as z:
        root = check_revision(z, REFERENCE)
        print("OpenD2K:", REFERENCE)
        for name, anchors in SYMBOLS.items():
            source = z.read(root + name).decode("utf-8-sig").splitlines()
            for anchor in anchors:
                line = next((i for i, s in enumerate(source, 1) if anchor in s), None)
                check(line is not None, f"Missing {anchor} in {name}")
                print(f"  {name}:{line} {anchor}")
        print("PASS reference navigation anchors only. No gameplay equivalence asserted.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("legacy", type=Path, help="GitHub legacy source ZIP at cc5a995")
    parser.add_argument("reference", type=Path, help="OpenD2K v0.0.6 source ZIP, not the Windows distribution")
    parser.add_argument("--installed", type=Path, help="Optional folder containing the legacy binary")
    args = parser.parse_args()
    try:
        compare(args.legacy, args.reference, args.installed)
    except (BadZipFile, OSError, KeyError, ValueError, IndexError, struct.error) as exc:
        print("FAIL:", exc, file=sys.stderr)
        sys.exit(1)
