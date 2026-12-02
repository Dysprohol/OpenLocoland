// OpenLocoland's version as a player reads it (the launcher's and the game window's titles, the launcher's
// version line, the main menu's corner): "OpenLocoland v0.2.14-beta.2", the release first. A build after
// a tag - git describe's "v0.2.14-beta.2-32-gc0f81e9b" (tools/release.py) - keeps its tail, which tells us
// the exact build, but in brackets after the release: "OpenLocoland v0.2.14-beta.2 (32-gc0f81e9b)", so the
// release reads at a glance. The titles used to be the original exe's "Locoland v 1.02" with ours after
// it, and a player asked for their version answered "1.02" (and the file version of Locoland.exe,
// 2.5.0.1, is the original game's, the same for everyone): the game's own number is shown nowhere now.
// The launcher's Copy puts the whole string as it is, LOCOFIX_VERSION, on the clipboard.
#pragma once
#include "patch.h"
#include <cctype>
#include <string>

// "v0.2.14-beta.2 (32-gc0f81e9b)" for "v0.2.14-beta.2-32-gc0f81e9b" (and "-dirty" after it kept in the
// brackets); a version without such a tail as it is ("v0.2.14", "dev", a bare hash).
inline std::string shown_version(const std::string& v = LOCOFIX_VERSION) {
    std::string rest = v, dirty;
    if (rest.size() > 6 && rest.compare(rest.size() - 6, 6, "-dirty") == 0) {
        dirty = "-dirty";
        rest.erase(rest.size() - 6);
    }
    // -<commits>-g<hash> at the end
    const size_t g = rest.rfind("-g");
    if (g == std::string::npos || g + 2 >= rest.size()) return v;
    for (size_t i = g + 2; i < rest.size(); ++i)
        if (!std::isxdigit(static_cast<unsigned char>(rest[i]))) return v;
    size_t n = g;
    while (n > 0 && std::isdigit(static_cast<unsigned char>(rest[n - 1]))) --n;
    if (n == g || n == 0 || rest[n - 1] != '-') return v;
    return rest.substr(0, n - 1) + " (" + rest.substr(n) + dirty + ")";
}

// "OpenLocoland v0.2.14-beta.2 (32-gc0f81e9b)": the windows' titles and the menu's corner.
inline std::string openlocoland_title() { return "OpenLocoland " + shown_version(); }
