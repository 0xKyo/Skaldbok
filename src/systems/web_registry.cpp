// The web modules this program has (web/web_systems.h): one per folder of src/systems, next to its ruleset (src/systems/registry.cpp).
#include "parsing/i18n.h"
#include "parsing/systems.h"
#include "systems/dc20/web_module.h"
#include "systems/dragonbane/web_module.h"
#include "web/web_systems.h"

namespace gm {

const SheetModule* sheetModuleFor(const std::string& systemId) {
    const std::string ruleset = rulesetOf(systemId);
    if (ruleset == dragonbaneSheetModule().id()) return &dragonbaneSheetModule();
    if (ruleset == dc20SheetModule().id()) return &dc20SheetModule();
    return nullptr;
}

json unsupportedSheetView(const CharacterFile& c, const ContentStore& shown) {
    json doc = json::object();
    for (const char* key : {"name", "nickname", "appearance", "notes"})
        if (c.doc.contains(key)) doc[key] = c.doc[key];
    return {{"name", c.name},
            {"nickname", c.nickname},
            {"player", c.player},
            {"unsupported", true},                       // the page shows who the character is, and says the rest cannot be shown
            {"message", i18n::tr(shown.language(), "This program has no character sheet for this game system.")},
            {"updatedAt", c.updatedAt},
            {"revision", c.revision},
            {"locked", c.locked},
            {"issues", json::array()},
            {"doc", doc}};
}

}  // namespace gm
