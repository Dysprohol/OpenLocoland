// Map exchange (editor_exchange.cpp): a map's folder packed into one .zip, and unpacked again.
#pragma once
#include <string>
#include <vector>

struct PackageFile {
    std::string name, data;
};

// A map package as read: the folder's name in it, the map's title (the script's "// title:", else
// the name in capitals), the map's ground image as packed, the files of the map's folder.
struct Package {
    std::string name, title, ground;
    std::vector<PackageFile> files;
};

struct MapModsUse;   // mods.h

// Packs the saved map `map` (maps\<name>\<name>.map) and its folder - not the high scores, not the map's own picture
// (<name>.png of SAVE A MAP PICTURE) - into `zip`, with exactly the mods it uses; `mods` (when given) gets those and the
// mods of its folder left out, `preview` (when given) the bytes of the map's picture left out (0: none there).
bool exchange_export(const std::string& map, const std::string& zip, std::string& error, int& files, MapModsUse* mods = nullptr,
                     unsigned long long* preview = nullptr);
// Reads a package; false (with `error`) when it is not a map's.
bool exchange_read(const std::string& zip, Package& p, std::string& error);
// The same, of the package's files already read (names as in the zip); `label` names it in the log.
bool exchange_read_entries(const std::vector<PackageFile>& entries, const std::string& label, Package& p, std::string& error);
// The folder's name a package of that name is imported as: its own, or what of it the custom maps page's rules allow
// (custom_maps.cpp map_name_problem) - before any folder already there is looked at.
std::string exchange_import_name(const std::string& package_name);
// A map of a zip lying in mods\ or maps\ as the game starts (mods_zips.h, docs/dev/mods.md "Mods as zips"): its files
// named as in its folder ("x.map", "mods\<id>\mod.ini"), taken into maps\<name>\ as File > Import map takes a
// package - but nothing asked and nothing overwritten. `line` says what became of it.
enum class ZipMap { Taken, Same, Waits };
ZipMap exchange_take_map(const std::vector<PackageFile>& files, std::string& line);
// Unpacks it into maps\<name>\ (renamed from its own name when they differ; `overwrite`: the old
// files there go first). The map's path, or empty with `error`.
std::string exchange_install(const Package& p, const std::string& name, bool overwrite, std::string& error);
// The package's files renamed for maps\<name>\ (what exchange_install writes there).
std::vector<PackageFile> exchange_renamed(const Package& p, const std::string& name);
// Every file of a map folder (a game path) as a package whose files and paths carry `name`; the mods
// it brings along (maps\<map>\mods\...) come as "mods\<id>\..." files.
bool exchange_read_folder(const std::string& folder, const std::string& name, Package& p, std::string& error);
// Its ground is a campaign terrain of the game (or none): nothing of the picture is in it.
bool exchange_campaign_ground(const Package& p);
// Writes one of a package's files into the map folder `folder`: a mod's file ("mods\<id>\...") with
// its folders made first, every part of its path a plain name (nothing outside `folder`). False when
// it cannot be written.
bool exchange_write(const std::string& folder, const PackageFile& f);
