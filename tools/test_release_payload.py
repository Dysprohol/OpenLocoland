r"""Setup's build stops on what an install would miss (changes.md 598), without building Setup:

    python tools\test_release_payload.py

1. release.untracked_files / untracked_rule in a temporary git repository: a file under game\ that git does
   not track is listed and stops the build (SystemExit naming it); an ignored one and one of tools\ that Setup
   does not carry are not listed; --allow-untracked goes on with the version marked +untracked.
2. release.check_maps on a payload of three of the repository's new maps (a map of its own, a map made from
   the game's, a campaign's map whose ground takes part of the game's picture): nothing missing; then with
   a picture of each ground deleted, the problem names the map and the file.
"""
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import release  # noqa: E402

REPO = os.path.dirname(HERE)
failed = []


def check(name, ok, detail=""):
    print(f"{'ok  ' if ok else 'FAIL'} {name}" + (f": {detail}" if detail else ""))
    if not ok:
        failed.append(name)


def write(path, text="x\n"):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)


def git(repo, *args):
    subprocess.run(["git", "-c", "user.name=test", "-c", "user.email=test@example.invalid", *args], cwd=repo,
                   check=True, capture_output=True)


with tempfile.TemporaryDirectory() as tmp:
    # ---- 1. untracked files ----
    repo = os.path.join(tmp, "repo")
    write(os.path.join(repo, "game", "maps.new", "m", "map.json"), "{}\n")
    write(os.path.join(repo, "lang", "en", "language.ini"))
    write(os.path.join(repo, ".gitignore"), "*.log\n")
    git(repo, "init", "-q")
    git(repo, "add", ".")
    git(repo, "commit", "-q", "-m", "base")
    write(os.path.join(repo, "game", "maps.new", "m", "vid", "ground.png"))   # never added
    write(os.path.join(repo, "game", "test-output.log"))                       # ignored
    write(os.path.join(repo, "tools", "test_something.py"))                    # tools\ Setup does not carry
    write(os.path.join(repo, "tools", "installer.py"))                         # tools\ Setup carries
    found = release.untracked_files(repo)
    check("the untracked files Setup carries are listed", found == ["game/maps.new/m/vid/ground.png", "tools/installer.py"],
          repr(found))
    try:
        release.untracked_rule(found, False)
        check("untracked files stop the build", False, "no stop")
    except SystemExit as e:
        text = str(e.code)
        check("untracked files stop the build, naming them",
              "game/maps.new/m/vid/ground.png" in text and "tools/installer.py" in text and "--allow-untracked" in text,
              text.splitlines()[0])
    check("--allow-untracked goes on, the version marked", release.untracked_rule(found, True) == "+untracked")
    check("no untracked files: no mark, no stop", release.untracked_rule([], False) == "")

    # ---- 2. the payload's new maps ----
    payload = os.path.join(tmp, "payload")
    maps = os.path.join(payload, "game", "maps.new")
    source = os.path.join(REPO, "game", "maps.new")
    own, made, campaign = "SANDBOX", "CLIFFWOOD", os.path.join("custom_story", "alternative_story")
    for rel in (own, made, campaign):
        shutil.copytree(os.path.join(source, rel), os.path.join(maps, rel))
    base_map = next(d for d in os.listdir(os.path.join(maps, campaign)) if os.path.isdir(os.path.join(maps, campaign, d)))
    problems = release.check_maps(payload)
    check("a whole payload: every map read", problems == [], "; ".join(problems))

    os.remove(os.path.join(maps, own, "vid", "ground.png"))
    problems = release.check_maps(payload)
    check("a map's own ground without ground.png: named",
          problems == [f"game/maps.new/{own}/vid: ground.png: missing"],
          "; ".join(problems))

    os.remove(os.path.join(maps, campaign, base_map, "vid", "height.png"))
    problems = release.check_maps(payload)
    check("a ground on the game's picture without height.png: named",
          any(p == f"game/maps.new/custom_story/alternative_story/{base_map}/vid: height.png: missing" for p in problems),
          "; ".join(problems))

    os.remove(os.path.join(maps, own, "map.json"))
    problems = release.check_maps(payload)
    check("a map folder without map.json: named", f"game/maps.new/{own}: no map.json" in problems, "; ".join(problems))

print("all passed" if not failed else f"{len(failed)} failed: {', '.join(failed)}")
sys.exit(1 if failed else 0)
