r"""Test of build.py's copy(): a file already in the target is kept only when its content is the same.

    python tools\test_build_copy.py

A file of another build with the same size and the same date as the one in the target (a folder filled again from a
copy that kept the dates) must be copied; a file of the same content is kept, whatever its date. Exits with 1 when a
check fails.
"""
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build  # noqa: E402


def write(path, data, when):
    with open(path, "wb") as f:
        f.write(data)
    os.utime(path, (when, when))


def main():
    failed = 0
    when = 1766400000   # one date for every file
    with tempfile.TemporaryDirectory() as tmp:
        src, dst = os.path.join(tmp, "src.lgc"), os.path.join(tmp, "dst.lgc")
        cases = [
            ("same size and date, other content", b"AAAA-new-content", b"BBBB-old-content", when, True),
            ("same content, other date", b"same-content-here", b"same-content-here", when + 3600, False),
            ("same content and date", b"same-content-here", b"same-content-here", when, False),
            ("other size", b"longer new content", b"short", when, True),
        ]
        for name, new, old, dst_when, copied in cases:
            write(src, new, when)
            write(dst, old, dst_when)
            counter = [0]
            build.copy(src, dst, counter)
            with open(dst, "rb") as f:
                now = f.read()
            ok = now == new and counter[0] == (1 if copied else 0)
            print(f"{'ok  ' if ok else 'FAIL'} {name}: {'copied' if counter[0] else 'kept'}")
            failed += not ok
    print("all good" if not failed else f"{failed} check(s) failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
