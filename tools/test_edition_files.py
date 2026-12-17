r"""Test that two clean copies of one version agree in every file a network match compares, whatever edition of
the game each was built from.

    python tools\test_edition_files.py [--depots <steamapps\content\app_352130>] [--built <game> <game> ...]

A network match refuses two games whose exe, objects.res, scripts (maps\script\*.lgc, the map's own, the script's
logic), maps or pictures (*.vid) differ (src/LocoFix/mp.cpp make_hello). The editions of the game do not all have
the same such files: the Russian Steam depot's six scripts are of an earlier build, and two clean copies of
v0.2.15-beta.2, one of the Russian depot, refused each other. build.py makes an edition's own version the one of
every other edition (EDITION_FIXES, game/editions/<edition>/); this test keeps it so:

  - from the editions' lists (tools/editions/*.tsv) alone: every edition built with our changes (its Steam.exe is
    the one LocoFix is made for) has each compared file as build.COMMON_EDITION has it, or a fix of game/editions/
    that turns its file into that one; and every fix is of a file the lists have different;
  - with --depots (the Steam depots downloaded next to the game, languages.py): each fix applied to its edition's
    own file gives COMMON_EDITION's, byte for byte (by SHA-256);
  - with --built: the built games (tools\build.py --target, one per edition) have the same compared files,
    lang\<code>\ too (the language may be switched in the launcher), the high score tables left out.

Language files (strings.ini, fonts, texts: languages.LANGUAGE_FILES) are not compared by a match and stay each
edition's. A file an edition keeps as its own on purpose (game/editions/<edition>/kept.txt, build.edition_kept) is
said as such - and fails when it has a fix too or no longer differs. Without --depots the fixes themselves are only checked by the build (common_file). Exits with 1 when a
check fails.
"""
import argparse
import hashlib
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build  # noqa: E402
import edition_id  # noqa: E402
import languages  # noqa: E402
import patch_text  # noqa: E402

EDITION_DEPOTS = {"en-steam": 352131, "de-steam": 352132, "hu-steam": 352133, "pl-steam": 352134,
                  "pt-steam": 352135, "ru-steam": 352136}


def compared(path):
    """Whether a match compares the file at `path` (relative to the game folder) - or reads it into the world."""
    p = path.lower().replace("/", "\\")
    if languages.is_language_file(p) or os.path.basename(p) in ("hiscores", "hiscores.txt"):
        return False
    return p in ("steam.exe", "locoland.exe", "locofix.dll", "objects.res") or p.endswith((".lgc", ".map", ".vid"))


def built_editions(known):
    """The editions built with our changes: their Steam.exe is the one LocoFix is made for (the others are
    installed as they are, with no LocoFix and no network match)."""
    out = {}
    for code, (_, files) in known.items():
        exe = {p.lower(): sha for p, (_, sha) in files.items()}.get("steam.exe")
        if exe == build.STEAM_EXE_SHA256:
            out[code] = {p.lower(): sha for p, (_, sha) in files.items() if compared(p)}
    return out


def check_lists(failed):
    known = edition_id.manifests()
    editions = built_editions(known)
    common = editions.get(build.COMMON_EDITION)
    if not common:
        failed.append(f"tools/editions/{build.COMMON_EDITION}.tsv: missing, or not the Steam exe")
        return editions
    fixes = build.edition_fixes()
    kept = build.edition_kept()
    for (code, path), why in sorted(kept.items()):
        if code not in editions:
            failed.append(f"game/editions/{code}/{build.EDITION_KEPT}: {code} is not an edition built with our changes")
        elif editions[code].get(path) == common.get(path):
            failed.append(f"game/editions/{code}/{build.EDITION_KEPT}: {path} does not differ from {build.COMMON_EDITION}'s")
        elif any(c == code for _, c, _, _ in fixes.get(path, [])):
            failed.append(f"game/editions/{code}/{build.EDITION_KEPT}: {path} has a fix too - one or the other")
        else:
            print(f"kept on purpose: {code} {path} - {why} (a match on that very map refuses the other editions)")
    for code, files in sorted(editions.items()):
        for path in sorted(set(files) | set(common)):
            mine, theirs = files.get(path), common.get(path)
            if mine == theirs or (code, os.path.normcase(path)) in kept:
                continue
            fixed = any(c == code and before == mine and after == theirs
                        for _, c, before, after in fixes.get(os.path.normcase(path), []))
            if not fixed:
                what = "missing" if mine is None else "not in " + build.COMMON_EDITION if theirs is None else "different"
                failed.append(f"{code}: {path} {what} against {build.COMMON_EDITION} - two clean copies of one version "
                              f"would differ (make it the same: game/editions/{code}/{path.replace(os.sep, '/')}.patch)")
    for path, entries in sorted(fixes.items()):
        for fix, code, before, after in entries:
            if code not in editions:
                failed.append(f"{os.path.relpath(fix, build.REPO)}: {code} is not an edition built with our changes")
    return editions


def check_depots(depots, failed):
    """Each fix on its edition's own file, from the depot downloaded next to the game."""
    checked = 0
    for path, entries in sorted(build.edition_fixes().items()):
        for fix, code, before, after in entries:
            depot = EDITION_DEPOTS.get(code)
            original = os.path.join(depots, f"depot_{depot}", path) if depot else None
            if not original or not os.path.isfile(original):
                print(f"skipped: {code} {path} (no depot_{depot} in {depots})")
                continue
            data = patch_text.read(original)
            if hashlib.sha256(data).hexdigest() != before:
                failed.append(f"{original}: not the file tools/editions/{code}.tsv lists")
                continue
            made = patch_text.apply_patch(data, patch_text.read(fix), path)
            if hashlib.sha256(made).hexdigest() != after:
                failed.append(f"{os.path.relpath(fix, build.REPO)}: does not make {path} the file of {build.COMMON_EDITION}")
            checked += 1
    return checked


def tree(game):
    out = {}
    for directory, _, files in os.walk(game):
        for f in files:
            rel = os.path.relpath(os.path.join(directory, f), game).lower()
            inner = rel.split("\\", 2)[2] if rel.startswith("lang\\") and rel.count("\\") >= 2 else rel
            if rel.split("\\")[0] != "logs" and compared(inner):
                with open(os.path.join(directory, f), "rb") as fh:
                    out[rel] = hashlib.sha256(fh.read()).hexdigest()
    return out


def check_built(games, failed):
    first = tree(games[0])
    kept = {path for _, path in build.edition_kept()}   # an edition's own on purpose: said by check_lists
    for game in games[1:]:
        other = tree(game)
        for path in sorted(set(first) | set(other)):
            if first.get(path) != other.get(path) and os.path.normcase(path) in kept:
                print(f"built games: {path} differs - kept on purpose")
            elif first.get(path) != other.get(path):
                where = "only in " + games[0] if path not in other else "only in " + game if path not in first else "different"
                failed.append(f"built games: {path} {where}")
    return len(first)


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--depots", help="steamapps\\content\\app_352130 (the depots downloaded next to the game)")
    p.add_argument("--built", nargs="+", help="built games, one per edition")
    a = p.parse_args()
    failed = []
    editions = check_lists(failed)
    line = f"{len(editions)} editions built with our changes, {sum(len(v) for v in build.edition_fixes().values())} fixes"
    if a.depots:
        line += f", {check_depots(a.depots, failed)} fixes applied to the depots' files"
    if a.built:
        line += f", {check_built(a.built, failed)} compared files of {len(a.built)} built games"
    for f in failed:
        print("FAIL", f)
    print(f"{line}: {'FAILED' if failed else 'the same'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
