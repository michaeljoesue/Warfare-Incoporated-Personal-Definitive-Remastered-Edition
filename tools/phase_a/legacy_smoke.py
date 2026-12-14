"""Build a pinned temporary legacy export with MSVC fixes, then probe a second build.

No application or personal data are copied back. Requires Git, CMake and a
Windows x64 Visual Studio toolchain. Run only with the trusted legacy repository.
"""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import zipfile

from check_data import run as check_data

REVISION = "cc5a9952d9c0f41738d921b34b1ab94aaa70210f"
ARCHIVE_URL = "https://github.com/michaeljoesue/hostile-takeover-remake-ver..git"


def export(root, repo):
    if repo is None:
        repo = root / "git"
        subprocess.run(["git", "init", "--quiet", str(repo)], check=True)
        subprocess.run(["git", "-C", str(repo), "fetch", "--depth=1", "--no-tags",
                        ARCHIVE_URL, REVISION], check=True)
    archive = root / "snapshot.zip"
    subprocess.run(["git", "-C", str(repo.resolve()), "archive", "--format=zip",
                    "--output", str(archive), REVISION], check=True)
    src = root / "legacy"
    with zipfile.ZipFile(archive) as z:
        if z.comment != REVISION.encode("ascii"):
            raise RuntimeError("Wrong Git revision")
        z.extractall(src)
    print("Legacy revision", REVISION, flush=True)
    check_data(src)
    return src


def patch_once(path, anchor, replacement):
    source = path.read_bytes()
    if source.count(anchor) != 1:
        raise RuntimeError(f"Unexpected probe anchor in {path}")
    path.write_bytes(source.replace(anchor, replacement))


def adapt_msvc(src):
    # Block-scope extern produced global LNK2019 references, but the definitions
    # in SimUI.cpp are in namespace wi. Move declarations, never add storage.
    for name, declaration in (("StateMachine.cpp", b"extern int gcMessagesPerUpdate;"),
                              ("game.cpp", b"extern short gcPaint;")):
        path = src / "game" / name
        patch_once(path, declaration, b"")
        patch_once(path, b"namespace wi {", b"namespace wi {\n" + declaration)


def instrument(src):
    # Let SDL use the temporary executable folder, never the player's profile.
    game = src / "game" / "game.cpp"
    patch_once(src / "game/sdl/hosthelpers.cpp",
               b'SDL_GetPrefPath("Spiffcode", "HostileTakeover")', b'SDL_strdup(pszBase)')
    patch_once(game, b'#include "game/ht.h"', b'#include <stdio.h>\n#include "game/ht.h"')
    patch_once(game, b'bool fSuccess = InitSimulation(pstm, pszLevel);',
               b'const bool probeLoad = pstm != NULL;\n\tbool fSuccess = InitSimulation(pstm, pszLevel);')
    # Report only after successful loading and stream validation. The original
    # InitSimulation invokes OnTimer once, including on resume.
    anchor = b'// Clear fog if asked'
    patch_once(game, anchor, br'''
    {
        const int arrived = gsim.GetUpdateCount();
        for (int i = 0; i < 3; ++i)
            m_pfrmSimUI->OnTimer(0);
        const int advanced = gsim.GetUpdateCount();
        if (!probeLoad && !SaveReinitializeGame())
            return knGoInitFailure;
        FILE *probe = fopen("wi-probe.txt", "a");
        if (probe != NULL) {
            fprintf(probe, "%s %s %d %d\n", probeLoad ? "loaded" : "saved",
                    m_miid.szLvlFilename, arrived, advanced);
            fclose(probe);
        }
        ExitSimulation();
        return knGoAppStop;
    }
    ''' + anchor)


def configure_and_build(src, build):
    subprocess.run(["cmake", "-S", str(src), "-B", str(build), "-A", "x64",
                    "-DHT_BUILD_TOOLS=OFF",
                    f"-DCMAKE_PROJECT_HostileTakeover_INCLUDE={Path(__file__).resolve().with_name('legacy-msvc.cmake').as_posix()}"],
                   check=True)
    compile_cmd = ["cmake", "--build", str(build), "--config", "Release", "--parallel", "3"]
    subprocess.run(compile_cmd, check=True)
    out = build / "bin/Release"
    exe = out / "HostileTakeover.exe"
    for file in (exe, out / "inicrunch.exe"):
        if not file.is_file() or not file.stat().st_size:
            raise RuntimeError(f"Missing executable {file.name}")
    for file in [src / "game/htdata832.pdb", src / "game/htsfx.pdb",
                 src / "data/hd/manifest.txt", *(src / "data/hd").glob("*.hdp")]:
        installed = out / ("hd" if file.parent.name == "hd" else "") / file.name
        if installed.read_bytes() != file.read_bytes():
            raise RuntimeError(f"Post-build mismatch {file.name}")
    binary = exe.read_bytes()
    if not all(token in binary for token in [b"PerMonitorV2", b"longPathAware", b"asInvoker"]):
        raise RuntimeError("Application manifest missing from linked game")
    print("PASS x64 Release (MSVC manifest + namespace adjustments), data and HD copies. EXE SHA256:",
          hashlib.sha256(binary).hexdigest(), flush=True)
    instrument(src)
    subprocess.run(compile_cmd + ["--target", "HostileTakeover"], check=True)
    return exe


def probe(exe):
    out = exe.parent
    trace = out / "wi-probe.txt"
    env = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
               SDL_RENDER_DRIVER="software")
    for count, args in enumerate([["-l", "S_00.lvl"], []], 1):
        subprocess.run([str(exe), *args], cwd=out, env=env, timeout=45, check=True)
        lines = trace.read_text(encoding="ascii").lower().splitlines()
        if len(lines) != count:
            raise RuntimeError(f"Unexpected number of records: {lines}")
        print(lines[-1], flush=True)
        if count == 1:
            saves = list((out / "SaveGames").glob("htsave-3_*.bin"))
            if len(saves) != 1 or not saves[0].stat().st_size:
                raise RuntimeError("Missing isolated restart save")
    saved, loaded = (line.split() for line in lines)
    if saved[:2] != ["saved", "s_00.lvl"] or loaded[:2] != ["loaded", "s_00.lvl"]:
        raise RuntimeError(f"Unexpected level or load path: {lines}")
    a, b, c, d = map(int, saved[2:] + loaded[2:])
    if a != 0 or b != a + 3 or c != b + 1 or d != c + 3:
        raise RuntimeError(f"Unexpected update counts: {lines}")
    print("PASS instrumented restart and update continuity (headless, no UI assertions).")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, help="local Git checkout containing the pinned revision")
    parser.add_argument("--prepare-only", action="store_true", help="validate export and probe anchors only")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="wi-a02-") as folder:
        root = Path(folder)
        src = export(root, args.repo)
        adapt_msvc(src)
        if args.prepare_only:
            instrument(src)
            print("PASS probe preparation only. No compiler or runtime tested.")
            return
        probe(configure_and_build(src, root / "build"))


if __name__ == "__main__":
    main()
