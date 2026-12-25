"""Check the game documentation and the two files distributed with Windows."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import posixpath
import re
import subprocess
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[1]
GUIDES = ("docs/sandbox.txt", "docs/skirmish.txt")
PAGES = ("README.md", "docs/README.md", "docs/devlog.md", "docs/roadmap.md",
         "docs/player-guide.md", "docs/sandbox.md", *GUIDES)
LINK = re.compile(r"!?\[[^\]\n]*\]\((<[^>\n]+>|[^)\n]+)\)")
PRIVATE = re.compile(r"(?i)(?:file://|(?<![a-z0-9])[a-z]:[\\/](?!/)|"
                     r"(?:^|[\s(`])(?:\.\./)*(?:dist|local-data)/|/Users/[^/ ]+/|\\\\[^\\ ]+\\)")


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT).decode("utf-8")


def names(*args):
    return set(git(*args).rstrip("\0").split("\0")) - {""}


def anchors(text):
    out = set(re.findall(r'<a\s+(?:name|id)="([^"]+)"', text))
    for heading in re.findall(r"^#{1,6}\s+(.+)$", text, re.M):
        # Common GitHub heading slugs used here. Prefer explicit named anchors.
        slug = re.sub(r"[^\w -]", "", heading.lower()).replace(" ", "-")
        out.add(slug)
    return out


def changes_base(ci, base):
    if not ci:
        return base
    event = os.environ.get("GITHUB_EVENT_NAME")
    if event not in {"pull_request", "push"}:
        raise ValueError(f"Unexpected CI event {event}")
    data = json.loads(Path(os.environ["GITHUB_EVENT_PATH"]).read_text("utf-8"))
    sha = data["pull_request"]["base"]["sha"] if event == "pull_request" else data["before"]
    if not re.fullmatch("[0-9a-f]{40}", sha):
        raise ValueError("Invalid comparison commit")
    if sha == "0" * 40:
        return None
    if subprocess.run(["git", "cat-file", "-e", sha + "^{commit}"], cwd=ROOT,
                      stderr=subprocess.DEVNULL).returncode:
        subprocess.run(["git", "fetch", "--no-tags", "--depth=1", "origin", sha],
                       cwd=ROOT, check=True)
    return sha


def validate(files, docs, changed, untracked, package):
    errors = []
    dirs = {str(parent.as_posix()) for f in files for parent in Path(f).parents}
    ids = {f: anchors(s) for f, s in docs.items() if f.endswith(".md")}
    for f in sorted(untracked):
        errors.append(f"Review untracked documentation: {f}")
    for f in sorted(set(PAGES) - docs.keys()):
        errors.append(f"Missing entry point: {f}")
    for f, text in docs.items():
        for number, line in enumerate(text.splitlines(), 1):
            label = f"{f}:{number}"
            if PRIVATE.search(line):
                errors.append(f"{label} contains a local path")
            if not f.endswith(".md"):
                continue
            for link in LINK.findall(line):
                link = link.strip().strip("<>")
                if link.startswith(("https://", "http://", "mailto:")):
                    continue
                path, _, fragment = link.partition("#")
                rel = unquote(path).replace("\\", "/")
                target = posixpath.normpath(posixpath.join(posixpath.dirname(f), rel)) if rel else f
                if target not in files and target not in dirs:
                    errors.append(f"{label} missing target: {target}")
                elif fragment and target in ids and unquote(fragment) not in ids[target]:
                    errors.append(f"{label} missing anchor: {target}#{fragment}")
    match = re.search(r"\bT\d{2}(?:\.\d+)?\b", docs.get("docs/roadmap.md", ""))
    if not match:
        errors.append("No leading stage in docs/roadmap.md")
    else:
        stage = match.group()
        for f in PAGES:
            if not re.search(r"\b" + re.escape(stage) + r"(?![\d.])", docs.get(f, "")):
                errors.append(f"{f} missing current stage {stage}")
    for key in ("滚轮", "旋转", "Shift + F8", "F3", "F8"):
        for f in (*GUIDES, "docs/player-guide.md"):
            line = docs.get(f, "")
            if key == "F8":
                line = line.replace("Shift + F8", "")
            if key not in line:
                errors.append(f"{f} missing control {key}")
    for i in range(1, 13):
        key = f"A05.{i:02}"
        if docs.get("docs/roadmap.md", "").count(f"| {key} |") != 1:
            errors.append(f"Expected one progress row for {key}")
    if any(f.startswith(("src/", "include/", "maps/", "tools/Pack-", "tools/Prepare-"))
           or f in {"CMakeLists.txt", "tools/StructureSpace.py", "tools/RigidMotion.py"}
           for f in changed) and "docs/devlog.md" not in changed:
        errors.append("Game changes need a docs/devlog.md entry")
    if package:
        for f in GUIDES:
            shipped = package / Path(f).name
            if not shipped.is_file() or shipped.read_bytes() != (ROOT / f).read_bytes():
                errors.append(f"Package guide differs: {shipped.name}")
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", help="Compare working tree against this commit or ref")
    parser.add_argument("--ci", action="store_true", help="Check committed CI event changes")
    parser.add_argument("--package", type=Path, help="Directory containing staged game files")
    args = parser.parse_args()
    base = changes_base(args.ci, args.base)
    files = names("ls-files", "-z") - names("ls-files", "--deleted", "-z")
    untracked = names("ls-files", "--others", "--exclude-standard", "-z", "--", "docs")
    changed = set()
    if base:
        ref = git("rev-parse", "--verify", "--end-of-options", base + "^{commit}").strip()
        changed = names("diff", "--name-only", "--no-renames", "-z", ref,
                        *(["HEAD"] if args.ci else []), "--")
    docs = {f: (ROOT / f).read_text("utf-8-sig") for f in sorted(files)
            if f == "README.md" or (f.startswith("docs/") and f.endswith((".md", ".txt")))}
    errors = validate(files, docs, changed, untracked, args.package)
    if errors:
        for message in errors:
            print(message)
        return 1
    print(f"Docs OK: {len(docs)} text files, {len(changed)} changed paths, "
          f"package={'checked' if args.package else 'not supplied'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
