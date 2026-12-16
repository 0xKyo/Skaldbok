// The game systems the program can run (docs/SYSTEMS.md): Dragonbane, and whatever else data/systems/ holds.
//
// A system is a folder, data/systems/<id>/, with a system.yaml (its id, its name, which of the program's rulesets it uses and the
// categories of cards its packs hold), the system's own text (rules.yaml, the "intro" of each data file, attributes.yaml...) and packs/:
// its Core pack (packs/core) and the packs that come with it. One system runs at a time (Settings::system): its Core opens first, and
// the user's imported packs made for another system are not loaded.
#pragma once

#include <string>
#include <vector>

namespace gm {

// What a file that names no system was made for: everything written before there was more than one.
inline constexpr const char* kDefaultSystem = "dragonbane";
// What a pack of no game system says it is for (`system: any`): an adventure, whose NPCs each system plays with stat blocks of its own.
// It loads whichever runs.
inline constexpr const char* kAnySystem = "any";

// One category of cards of a system (system.yaml's "categories"; see game/model.h, Kind).
struct CategoryDef {
    std::string key;              // "spell": saved files, content keys ("<pack>/spell/<id>")
    std::string file;             // "spells": its data file in a pack, and the word a "see" uses for the whole category
    std::string title;            // "Spells", in English
    std::string loader;           // how it is read: "spell", "kin"... or "card" (a generic card)
    std::string intro;            // the title of the Rules page that shows only its intro ("Magic"); empty if none
    bool reference = true;        // a page of the Reference
    int menu = -1;                // its place in the Reference's index (system.yaml's "reference" list), -1 when it is no page of it
};

struct GameSystem {
    std::string id;               // "dragonbane"
    std::string name;             // "Dragonbane"
    std::string ruleset;          // the program's sheet, creator and rules it uses (src/systems/<ruleset>/); the id when not given
    std::string dir;              // data/systems/<id>
    std::vector<CategoryDef> categories;    // in load order; empty = the program's own (Dragonbane's)
    std::string error;            // why system.yaml could not be read ("" when it was)

    std::string coreDir() const { return dir + "/packs/core"; }
    std::string packsDir() const { return dir + "/packs"; }     // the packs that come with the system, Core among them
    bool valid() const { return !id.empty() && error.empty(); }
};

// Reads <dir>/system.yaml. A damaged one is a system with an `error`. A folder without one is the default system when it has a Core
// (packs/core), else no system at all (false).
bool readSystem(const std::string& dir, GameSystem& out);
// Every system under <dataDir>/systems that has a Core pack, sorted by id.
std::vector<GameSystem> listSystems(const std::string& dataDir);
// The system `id` of <dataDir>; when there is no such system, the default one, else the first there is. False when there is none at all.
bool findSystem(const std::string& dataDir, const std::string& id, GameSystem& out);
// A folder is a data folder when it holds at least one system with a Core pack.
bool looksLikeDataDir(const std::string& dataDir);
// The system the content was last loaded for (ContentStore::load sets it; one system runs at a time): what a pack the program writes says
// it is made for. kDefaultSystem until something is loaded.
const std::string& activeSystem();
void setActiveSystem(const std::string& id, const std::string& ruleset = {});
// Which of the program's rulesets a system's sheets are read with: the running system's says it in its system.yaml (a system may reuse
// another's: "ruleset: dragonbane"); any other system's is its own id.
std::string rulesetOf(const std::string& systemId);

// What a pack says it is for (`system:` in its manifest, or in the header of its first data file); kDefaultSystem when it says nothing.
std::string packSystem(const std::string& packDir);

}  // namespace gm
