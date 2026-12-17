// The map's script compiled before the editor runs or plays the map (script_check.cpp).
#pragma once
#include <string>

struct ScriptCheck {
    bool ok = true;           // it compiles (or could not be checked)
    bool missing = false;     // the file is not there
    std::string file;         // the .lgc checked
    std::string line;         // the compiler's first error, as error.log has it (without the time)
    std::string near_text;    // the 60 characters of source around it, as error.log shows them
    int code_size = -1;       // the bytes of code it compiled to (-1: it did not compile)
};

// Compiles `lgc` with the engine's compiler as Level_Load would, apart from the level: whether the
// level's load would get its script or end the game.
ScriptCheck script_check(const std::string& lgc);
// The same as a network match compiles it (PVP defined): a match map's script, whose match branch is compiled
// only then. Nothing of it runs and nothing of the level held changes.
ScriptCheck script_check_match(const std::string& lgc);
// True on the check's own thread while script_check_match compiles (options.cpp: pvp.lgc opens as pvp_on.lgc).
bool script_check_as_match();

// After a level's load in the editor: true, with why, when it is held without its script, which
// does not compile (the editor's load of such a map closed the game before). Once a load.
bool script_check_held(ScriptCheck& check);

// A custom map's script that failed outside the editor (DEVELOPERS.md "A script that does not
// compile"): 'c' it does not compile - the main menu was loaded instead of the map -, 'r' it stopped
// the interpreter while the level ran - the game started again at the main menu. `line` is the
// error as error.log has it. Kept until the menu (or the editor of a map played from it) shows it,
// and handed to the next game when the game starts again (restart.cpp, --script-error).
void script_error_pending(char kind, const std::string& line);
// " --script-error \"...\"" for the command line of the next game, or "" when nothing is pending.
std::string script_error_switch();
// The pending error, once.
bool script_error_take(char& kind, std::string& line);
