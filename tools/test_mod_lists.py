"""The game's lists that a mod's new types go into (578): src/LocoFix/mod_lists.h holds the numbers of constants.lgc's
ARMY0_NVID_ARRAY, ARMY1_NVID_ARRAY, SCORE_NVID_ARRAY and DIFF_NVID_ARRAY to say in logs\\mods.txt which new types do
not fit (armies.lgc ModLists stops at the room's end). Checked: the game's patch and every pack's real patch (one with
a hunk) give each list, in its #ifdef MOD_BASES room of 96, the same numbers as mod_lists.h, the room
is 96 and mod_lists.h's ROOM is 95 (the last stays 0), and ModLists' MOD_LIST_LAST is 95. The hit points by
difficulty (608): tools\\test_mod_lists.cpp (built with MSVC into build\\LocoFix, as the LocoFix build finds it) gives
mod_lists.h's answers - the largest maxHp the game's rescale takes (8191 with the game's 200 / 100: at the limit, one
past it, 99999), which types are left out and their lines -, checked against armies.lgc's ModHpRescaleFits worked out
here in the script's 32-bit numbers, and armies.lgc must hold that function as it is here. Exits with 1 when a check
fails.
"""
import glob
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
OUT_DIR = os.path.join(REPO, "build", "LocoFix")
EXE = os.path.join(OUT_DIR, "test_mod_lists.exe")
HOST = os.path.join(HERE, "test_mod_lists.cpp")
HEADER = os.path.join(REPO, "src", "LocoFix", "mod_lists.h")
LISTS = {"ARMY0_NVID_ARRAY": "ARMY0", "ARMY1_NVID_ARRAY": "ARMY1", "SCORE_NVID_ARRAY": "SCORE", "DIFF_NVID_ARRAY": "DIFF"}


def numbers(text):
    return [int(n) for n in re.findall(r"\d+", text) if int(n) != 0]


# armies.lgc's ModHpRescaleFits as it must read, and the same in Python with the script's numbers (signed 32 bits, a
# division cut towards 0)
SCRIPT_FITS = """ModHpRescaleFits(int m,int before,int after)
{
  int a,b;
  if( m<=0 || before<=0 || after<=0 )
    return 1;
  if( m>2147483647/before || m>2147483647/after )
    return 0;
  a=m*before/100;
  b=m*after/100;
  if( a<=0 || b<=0 )
    return 1;
  return a<=134217727/b;
}"""
SCRIPT_CALL = "if( !ModHpRescaleFits(GetVid(v,VID_MAXHP),100,most) || !ModHpRescaleFits(GetVid(v,VID_MAXHP),most,hard) )"


def tdiv(a, b):
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b > 0) else -q


def script_fits(m, before, after):
    if m <= 0 or before <= 0 or after <= 0:
        return True
    if m > tdiv(2147483647, before) or m > tdiv(2147483647, after):
        return False
    a, b = tdiv(m * before, 100), tdiv(m * after, 100)
    assert -2**31 <= m * before < 2**31 and -2**31 <= m * after < 2**31
    if a <= 0 or b <= 0:
        return True
    return a <= tdiv(134217727, b)


def build_host():
    if os.path.isfile(EXE) and all(os.path.getmtime(EXE) >= os.path.getmtime(p) for p in (HOST, HEADER)):
        return None
    sys.path.insert(0, HERE)
    from build_locofix import vcvars32  # noqa: E402
    bat = vcvars32()
    if not bat:
        return "no MSVC compiler with the C++ tools"
    os.makedirs(OUT_DIR, exist_ok=True)
    script = os.path.join(OUT_DIR, "test_mod_lists.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{HOST}" /Fe:test_mod_lists.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    return None if result.returncode == 0 else "test host build failed:\n" + result.stdout + result.stderr


def hp_checks():
    """608: the difficulty's hit points - the number of failures."""
    bad = 0
    with open(os.path.join(REPO, "game", "maps", "script", "armies.lgc"), "rb") as f:
        lgc = f.read().decode("cp1251").replace("\r\n", "\n")
    for want in (SCRIPT_FITS, SCRIPT_CALL):
        if want not in lgc:
            print("armies.lgc: not as test_mod_lists.py has it:\n" + want)
            bad += 1
    err = build_host()
    if err:
        print(err)
        return bad + 1
    out = subprocess.run([EXE], capture_output=True, text=True, errors="replace")
    if out.returncode:
        print("test_mod_lists.exe: exit code %d" % out.returncode)
        return bad + 1
    cases = 0
    lines = []
    game = []
    for line in out.stdout.splitlines():
        c = line.split()
        if c[0] == "last":
            most, hard, last = int(c[1]), int(c[2]), int(c[3])
            fits = lambda m: script_fits(m, 100, most) and script_fits(m, most, hard)  # noqa: E731
            if not fits(last) or fits(last + 1):
                print("mod_lists.h hp_last(%d, %d) = %d, the script's last is otherwise" % (most, hard, last))
                bad += 1
            if (most, hard) == (200, 100) and last != 8191:
                print("hp_last(200, 100) = %d, not 8191" % last)
                bad += 1
            cases += 1
        elif c[0] == "fits":
            m, most, hard, got = int(c[1]), int(c[2]), int(c[3]), c[4] == "1"
            if got != (script_fits(m, 100, most) and script_fits(m, most, hard)):
                print("maxHp %d at %d / %d: mod_lists.h says %s, the script otherwise" % (m, most, hard, got))
                bad += 1
            if (most, hard) == (200, 100) and m in (8191, 8192, 99999) and got != (m == 8191):
                print("maxHp %d at 200 / 100: %s" % (m, got))
                bad += 1
            cases += 1
        elif c[0] == "out":
            if c[1:] != ["1301", "1302", "1303", "1305"]:
                print("left out of the difficulty's list: %s, want 1301 1302 1303 1305" % " ".join(c[1:]))
                bad += 1
            cases += 1
        elif c[0] == "lines":
            lines.append(line[6:])
        elif c[0] == "game":
            game.append(line[5:])
        elif c[0] == "percents":
            if c[1:] != ["1", "200", "120"]:
                print("constants.lgc's percents read as %s, want 1 200 120 (a #define in a comment left out)" % " ".join(c[1:]))
                bad += 1
            cases += 1
        elif c[0] == "percents_missing":
            if c[1] != "0":
                print("constants.lgc with one DIFF_* only read as whole")
                bad += 1
            cases += 1
    if len(lines) != 4 or not all("keeps its maxHp" in l and "above 8191" in l for l in lines):
        print("the lines of logs\\mods.txt:\n" + "\n".join(lines))
        bad += 1
    # a game's type a mod raised: 20 at 9000 said, 21 at 8191 and 613 (not in the list) not
    if len(game) != 1 or not game[0].startswith("VID 20, ") or "has maxHp 9000" not in game[0] or "keep maxHp at 8191 or less" not in game[0]:
        print("the lines of a game's type past the limit:\n" + "\n".join(game))
        bad += 1
    cases += 2
    print("hit points by difficulty (608): %d cases, %s" % (cases, "FAILED" if bad else "mod_lists.h and the script agree, 8191 the last at 200 / 100"))
    return bad


def main():
    with open(os.path.join(REPO, "src", "LocoFix", "mod_lists.h"), encoding="utf-8") as f:
        header = f.read()
    want = {}
    for c_name in LISTS.values():
        m = re.search(r"constexpr int " + c_name + r"\[\]\s*=\s*\{([^}]*)\}", header)
        want[c_name] = numbers(m.group(1)) if m else None
    bad = 0
    room = re.search(r"constexpr int ROOM = (\d+);", header)
    if not room or int(room.group(1)) != 95:
        print("mod_lists.h: ROOM is not 95")
        bad += 1
    with open(os.path.join(REPO, "game", "maps", "script", "armies.lgc"), "rb") as f:
        if not re.search(rb"#define MOD_LIST_LAST 95\b", f.read()):
            print("armies.lgc: MOD_LIST_LAST is not 95")
            bad += 1
    patches = [os.path.join(REPO, "game", "maps", "script", "constants.lgc.patch")]
    patches += sorted(glob.glob(os.path.join(REPO, "lang", "*", "game", "scripts", "constants.lgc.patch")))
    seen = 0
    for p in patches:
        with open(p, "rb") as f:
            text = f.read().decode("latin-1")
        rel = os.path.relpath(p, REPO)
        if p != patches[0] and "@@" not in text:
            continue   # the template's placeholder: the game's own file
        seen += 1
        added = "\n".join(l[1:] for l in text.split("\n") if l.startswith("+"))
        for s_name, c_name in LISTS.items():
            sized = re.search(r"int " + s_name + r"\[(\d+)\]=[^\n]*\n\s*\{([^}]*)\}", added)
            if not sized or sized.group(1) != "96":
                print("%s: %s has no room of 96 under MOD_BASES" % (rel, s_name))
                bad += 1
                continue
            if numbers(sized.group(2)) != want[c_name]:
                print("%s: %s %s, mod_lists.h %s" % (rel, s_name, numbers(sized.group(2)), want[c_name]))
                bad += 1
    # the enemy's plans (578 C): a pack's own trainstactfunctions.lgc has the game's #ifdef MOD_BASES blocks too
    game_tsf = os.path.join(REPO, "game", "maps", "script", "trainstactfunctions.lgc.patch")
    with open(game_tsf, "rb") as f:
        want_blocks = [l for l in f.read().split(b"\n") if l.startswith(b"+#ifdef MOD_BASES")]
    for p in sorted(glob.glob(os.path.join(REPO, "lang", "*", "game", "scripts", "trainstactfunctions.lgc.patch"))):
        with open(p, "rb") as f:
            text = f.read()
        if b"@@" not in text:
            continue
        got = [l for l in text.split(b"\n") if l.startswith(b"+#ifdef MOD_BASES")]
        if got != want_blocks:
            print("%s: %d #ifdef MOD_BASES block(s), the game's patch %d" % (os.path.relpath(p, REPO), len(got), len(want_blocks)))
            bad += 1
    print("%d patch(es): %s" % (seen, "FAILED" if bad else "the lists are mod_lists.h's, room 96; the packs' plans have the game's %d block(s)" % len(want_blocks)))
    bad += hp_checks()
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
