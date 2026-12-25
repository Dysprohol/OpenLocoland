// The launcher's update decisions (src/LocoFix/update_flow.h) without the game: what the launcher does as it
// opens and after a check's answer, for each combination of the boxes, UpdateLastCheck and UpdateAsked
// (changes.md 567). Built and run by tools\test_update_flow.py.
#include <cstdio>
#include <string>

#include "../src/LocoFix/update_flow.h"

using update_flow::After;
using update_flow::Open;

static int g_failed = 0;

static void expect(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failed;
}

int main() {
    const std::string today = "2026-12-20", mine = "v0.2.15-beta.2";
    const std::string old_day = "2026-12-19 v0.2.15-beta.3", today_newer = "2026-12-20 v0.2.15-beta.3",
                      today_same = "2026-12-20 v0.2.15-beta.2", today_older = "2026-12-20 v0.2.14";

    // ---- as the launcher opens ----
    expect(update_flow::at_open(true, "", "", today, mine) == Open::check, "on, never checked: a check");
    expect(update_flow::at_open(true, old_day, "", today, mine) == Open::check, "on, checked another day: a check");
    expect(update_flow::at_open(true, old_day, "v0.2.15-beta.3", today, mine) == Open::check,
           "on, another day, the version asked about: a check (it may have changed)");
    expect(update_flow::at_open(true, today_same, "", today, mine) == Open::idle_line, "on, checked today, up to date: the line");
    expect(update_flow::at_open(true, today_older, "", today, mine) == Open::idle_line, "on, checked today, an older one: the line");
    // the tester's case: checked today (a late answer, or Play during the check), nobody asked
    expect(update_flow::at_open(true, today_newer, "", today, mine) == Open::check,
           "on, checked today, a newer one never asked about: a check again");
    expect(update_flow::at_open(true, today_newer, "v0.2.15-beta.1", today, mine) == Open::check,
           "on, checked today, a newer one, an older one asked about: a check again");
    expect(update_flow::at_open(true, today_newer, "v0.2.15-beta.3", today, mine) == Open::newer_line,
           "on, checked today, the newer one asked about: the line with Download");
    expect(update_flow::at_open(false, today_newer, "", today, mine) == Open::newer_line,
           "off, a newer one kept, never asked: the line with Download, no check");
    expect(update_flow::at_open(false, old_day, "", today, mine) == Open::newer_line,
           "off, a newer one kept from another day: the line with Download");
    expect(update_flow::at_open(false, today_same, "", today, mine) == Open::idle_line, "off, up to date: the line");
    expect(update_flow::at_open(false, "", "", today, mine) == Open::idle_line, "off, never checked: nothing");
    expect(update_flow::at_open(true, today_newer, "", today, "dev") == Open::idle_line,
           "a dev build, checked today: never a Download");
    expect(update_flow::at_open(false, today_newer, "", today, "v0.2.15-beta.3") == Open::idle_line,
           "the kept version is this build's own (updated since): the line");
    expect(update_flow::at_open(false, today_newer, "", today, "v0.2.15-beta.3-12-gabcdef12") == Open::idle_line,
           "a build after the kept tag: the line");

    // ---- after an answer ----
    const std::string found = "v0.2.15-beta.3";
    update_flow::Check start, button, download, closing;
    start.automatic = true;
    download.for_download = true;
    download.wanted = found;
    closing.automatic = true;
    closing.closing = true;
    expect(update_flow::after_check(start, true, found, true, "", false) == After::ask_download, "at start, newer, never asked: the question");
    expect(update_flow::after_check(start, true, found, true, "v0.2.15-beta.1", false) == After::ask_download,
           "at start, newer, an older one asked: the question");
    expect(update_flow::after_check(start, true, found, true, found, false) == After::nothing, "at start, asked before: the line");
    expect(update_flow::after_check(start, true, found, true, "", true) == After::auto_download, "at start, automatic download: downloaded");
    expect(update_flow::after_check(start, true, found, true, found, true) == After::nothing,
           "at start, automatic download, asked before: the line");
    expect(update_flow::after_check(start, true, found, false, "", false) == After::nothing, "at start, no Setup in the release: the line");
    expect(update_flow::after_check(start, false, found, true, "", false) == After::nothing, "at start, up to date: the line");
    expect(update_flow::after_check(button, true, found, true, found, false) == After::ask_download,
           "the button, asked before: the question all the same");
    expect(update_flow::after_check(button, false, found, true, "", false) == After::result_box, "the button, up to date: a box");
    expect(update_flow::after_check(button, true, found, false, "", false) == After::result_box, "the button, no Setup: a box");
    expect(update_flow::after_check(download, true, found, true, found, false) == After::download,
           "the line's Download, confirmed: downloaded");
    expect(update_flow::after_check(download, true, "v0.2.15-beta.4", true, found, false) == After::ask_download,
           "the line's Download, a newer one than the line said: the question");
    expect(update_flow::after_check(download, false, "v0.2.14", true, found, false) == After::result_box,
           "the line's Download, nothing newer now: a box");
    // a late answer as Play starts the game
    expect(update_flow::after_check(closing, true, found, true, "", false) == After::nothing, "closing: nothing shown");
    expect(update_flow::after_check(closing, true, found, true, "", true) == After::nothing, "closing: nothing downloaded");
    button.closing = true;
    expect(update_flow::after_check(button, true, found, true, "", false) == After::nothing, "closing, the button's: nothing shown");
    // ... and the next start asks: the date saved today, nothing asked
    expect(update_flow::at_open(true, today_newer, "", today, mine) == Open::check, "the start after: a check again");

    expect(!update_flow::counts_as_asked(0), "a box that could not be shown: not asked");
    expect(update_flow::counts_as_asked(6) && update_flow::counts_as_asked(7), "Yes or Later: asked");

    // ---- which releases a build is offered (changes.md 573) ----
    expect(update_flow::test_build("v0.2.15-beta.3") && update_flow::test_build("v0.2.15-beta.4-139-gb1203d41"),
           "a beta and a build after a beta's tag are test builds");
    expect(!update_flow::test_build("v0.2.14") && !update_flow::test_build("v0.2.14-12-gabcdef12") &&
               !update_flow::test_build("dev"),
           "a release, a build after it and dev are not");
    expect(update_flow::list_of_releases(false, "v0.2.15-beta.3"), "a test build, the box off: the list (test versions offered)");
    expect(!update_flow::list_of_releases(false, "v0.2.14"), "a stable build, the box off: the latest release only");
    expect(update_flow::list_of_releases(true, "v0.2.14"), "a stable build, the box on: the list");
    expect(!update_flow::list_of_releases(false, "dev"), "dev, the box off: the latest release");
    // a test build is never left behind its stable release, and a newer beta is newer
    expect(update_flow::newer("v0.2.15-beta.3", "v0.2.15"), "v0.2.15 is newer than v0.2.15-beta.3");
    expect(update_flow::newer("v0.2.15-beta.3", "v0.2.15-beta.4"), "beta.4 is newer than beta.3");
    expect(!update_flow::newer("v0.2.15-beta.3", "v0.2.14"), "v0.2.14 is not newer than v0.2.15-beta.3");
    expect(!update_flow::newer("v0.2.15", "v0.2.15-beta.9"), "a beta is not newer than its release");

    std::printf("%d failed\n", g_failed);
    return g_failed ? 1 : 0;
}
