r"""The try-out map SANDBOX (game/maps.new/SANDBOX) is kept as its generator made it: every file the generator wrote
- the map, its script and texts, its ground picture and heights, its texts in the packs - has the SHA-256 that
tools/tryout_map.sha256 lists, and the generator has not changed since (tools/tryout_map.py verify). Without the game.

    python tools\test_tryout_map.py
    python tools\test_tryout_map.py <game folder> <scratch folder>   (also builds the map again and compares the bytes)
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tryout_map  # noqa: E402

if __name__ == "__main__":
    code = tryout_map.verify(*sys.argv[1:3]) if len(sys.argv) >= 3 else tryout_map.verify()
    print("ok" if code == 0 else "FAILED: the try-out map's files are not the generator's (see above)")
    sys.exit(code)
