// The launcher's update decisions, without Windows (update_check.cpp acts on them; tools\test_update_flow.py
// tests them). The rule they keep (changes.md 567): a player is never left with only a passive line for a
// newer version nobody asked about - the check at start, or with it off the line with its Download button;
// a version counts as asked only after the question was really shown and answered; a late answer asks
// as one in time, unless the launcher is closing (Play pressed), and then nothing is shown or saved.
#pragma once
#include "update_version.h"
#include <string>

namespace update_flow {

// UpdateLastCheck is "<date> <tag>": its tag, or an empty string.
inline std::string last_tag(const std::string& last) { return last.size() > 11 ? last.substr(11) : std::string(); }

// The tag a check found is a version newer than this build (a build that is no version, "dev", never
// is offered one).
inline bool newer(const std::string& mine, const std::string& tag) {
    const update_version::Version m = update_version::parse(mine), t = update_version::parse(tag);
    return m.valid && t.valid && update_version::compare(t, m) > 0;
}

// This build is itself a test version (a pre-release, or a build after one's tag): it is offered newer
// test versions whatever the box "Include pre-releases" says, and the box shows that ticked and greyed,
// the player's own choice kept in the registry for a stable version (changes.md 573). A stable build and
// "dev" go by the box.
inline bool test_build(const std::string& mine) {
    const update_version::Version m = update_version::parse(mine);
    return m.valid && !m.pre.empty();
}

// The check asks for GitHub's list of releases (pre-releases in it; the highest version is offered, a
// stable one too: v0.2.15 is above v0.2.15-beta.N) rather than the latest release (never a pre-release).
inline bool list_of_releases(bool box, const std::string& mine) { return box || test_build(mine); }

// What the launcher does as it opens.
enum class Open {
    check,        // a check at start (it may ask)
    newer_line,   // no check: the line "New version X is available" with its Download button
    idle_line,    // no check: "You have A. Latest: B (checked ...)" or nothing
};

// `at_start` the box "Check for updates at start", `last` UpdateLastCheck, `asked` UpdateAsked, `today`
// as UpdateLastCheck writes a date, `mine` this build's version.
inline Open at_open(bool at_start, const std::string& last, const std::string& asked, const std::string& today,
                    const std::string& mine) {
    const std::string tag = last_tag(last);
    const bool pending = newer(mine, tag);
    if (at_start) {
        if (last.compare(0, 10, today) != 0) return Open::check;   // once a day
        if (pending && asked != tag) return Open::check;           // checked today, but nobody was asked
    }
    return pending ? Open::newer_line : Open::idle_line;
}

// What follows a check's answer.
enum class After {
    nothing,         // the line alone
    ask_download,    // "New version X is out ... Download and install it now?"
    auto_download,   // "Download updates automatically": downloaded, then "Install it now?"
    download,        // the line's Download asked for it: downloaded, then "Install it now?"
    result_box,      // the button: what the line says, in a box
};

struct Check {
    bool automatic = false;      // the check at start (not the button, not the line's Download)
    bool for_download = false;   // started by the line's Download (a version kept from an earlier check)
    std::string wanted;          // that Download's version
    bool closing = false;        // the launcher is closing: Play, Cancel, Setup started
};

// `found_newer` the answer names a version newer than this build, `found` its tag, `downloadable` it has
// a Setup, `asked` UpdateAsked, `auto_download` the box "Download updates automatically".
inline After after_check(const Check& c, bool found_newer, const std::string& found, bool downloadable,
                         const std::string& asked, bool auto_download) {
    if (c.closing) return After::nothing;   // never a box over a game that is starting
    const bool offer = found_newer && downloadable;
    if (c.for_download) {
        if (offer && found == c.wanted) return After::download;
        return offer ? After::ask_download : After::result_box;   // something else than the line said
    }
    if (!c.automatic) return offer ? After::ask_download : After::result_box;
    if (!offer || asked == found) return After::nothing;
    return auto_download ? After::auto_download : After::ask_download;
}

// A question shown (MessageBox's answer: 0 when the box could not be shown) makes its version asked.
inline bool counts_as_asked(int answer) { return answer != 0; }

}  // namespace update_flow
