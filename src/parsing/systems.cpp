#include "parsing/systems.h"

#include <algorithm>

#include "parsing/content.h"
#include "parsing/fsutil.h"
#include "parsing/fts.h"
#include "parsing/jsonutil.h"

namespace gm {

namespace {

std::string norm(std::string p) {
    for (char& c : p)
        if (c == '\\') c = '/';
    return fs::withoutTrailingSlash(p);
}

}  // namespace

bool readSystem(const std::string& rawDir, GameSystem& out) {
    const std::string dir = norm(rawDir);
    out = GameSystem{};
    out.dir = dir;
    if (!fs::isFile(dir + "/system.yaml")) {
        // a folder with a Core and no system.yaml (written before there were systems, or by hand) is the default system, with the
        // program's own categories
        if (!looksLikePack(out.coreDir())) return false;
        out.id = kDefaultSystem;
        out.name = kDefaultSystem;
        out.ruleset = kDefaultSystem;
        return true;
    }
    const std::string folder = dir.substr(dir.find_last_of('/') + 1);
    const auto root = jsonLoad(dir + "/system.yaml");
    if (!root || !root->is_object()) {
        out.id = folder;
        out.name = folder;
        out.error = "system.yaml could not be read";
        return true;
    }
    out.id = jsonStr(*root, "id", folder);
    out.name = jsonStr(*root, "name", out.id);
    out.ruleset = jsonStr(*root, "ruleset", out.id);
    if (const json* list = jsonFind(*root, "categories"); list && list->is_array()) {
        for (const json& c : *list) {
            CategoryDef d;
            d.key = trimmed(jsonStr(c, "key"));
            d.file = trimmed(jsonStr(c, "file"));
            d.title = trimmed(jsonStr(c, "title"));
            d.loader = trimmed(jsonStr(c, "loader", "card"));
            d.intro = trimmed(jsonStr(c, "intro"));
            if (d.key.empty() || d.file.empty()) {
                out.error = "system.yaml: every category needs a \"key\" and a \"file\"";
                return true;
            }
            if (d.title.empty()) d.title = d.file;
            out.categories.push_back(std::move(d));
        }
    }
    // the pages of the Reference: the "reference" list, in its order; without one, every category but the tables and the creatures
    const std::vector<std::string> pages = jsonStrings(*root, "reference");
    int n = 0;
    for (CategoryDef& d : out.categories) {
        const auto at = std::ranges::find(pages, d.file);
        if (root->contains("reference")) d.menu = at == pages.end() ? -1 : static_cast<int>(at - pages.begin());
        else d.menu = d.loader == "table" || d.loader == "creature" ? -1 : n++;
        d.reference = d.menu >= 0;
    }
    return true;
}

std::vector<GameSystem> listSystems(const std::string& dataDir) {
    std::vector<GameSystem> out;
    const std::string root = norm(dataDir) + "/systems";
    for (const std::string& name : fs::listDir(root)) {
        if (name.empty() || name[0] == '.') continue;
        GameSystem s;
        if (readSystem(root + "/" + name, s) && looksLikePack(s.coreDir())) out.push_back(std::move(s));
    }
    std::ranges::sort(out, [](const GameSystem& a, const GameSystem& b) { return a.id < b.id; });
    return out;
}

bool findSystem(const std::string& dataDir, const std::string& id, GameSystem& out) {
    const std::vector<GameSystem> all = listSystems(dataDir);
    if (all.empty()) return false;
    for (const std::string& want : {id, std::string(kDefaultSystem)})
        for (const GameSystem& s : all)
            if (s.id == want) {
                out = s;
                return true;
            }
    out = all.front();
    return true;
}

bool looksLikeDataDir(const std::string& dataDir) { return !listSystems(dataDir).empty(); }

namespace {
std::string& activeSlot() {
    static std::string id = kDefaultSystem;
    return id;
}
std::string& activeRulesetSlot() {
    static std::string id = kDefaultSystem;
    return id;
}
}  // namespace

const std::string& activeSystem() { return activeSlot(); }
void setActiveSystem(const std::string& id, const std::string& ruleset) {
    if (id.empty()) return;
    if (id != activeSlot()) activeSlot() = id;
    const std::string& r = ruleset.empty() ? id : ruleset;
    if (r != activeRulesetSlot()) activeRulesetSlot() = r;
}

std::string rulesetOf(const std::string& systemId) {
    const std::string& id = systemId.empty() ? std::string(kDefaultSystem) : systemId;
    return id == activeSlot() ? activeRulesetSlot() : id;
}

std::string packSystem(const std::string& packDir) {
    PackInfo info;
    readManifest(packDir, info);
    return info.system.empty() ? std::string(kDefaultSystem) : info.system;
}

}  // namespace gm
