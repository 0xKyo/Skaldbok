// What the web pages show of a game system's characters: the web's half of a ruleset (game/ruleset.h is the other). The server's
// routes, the lists, the links, the campaigns and the editing of a sheet are the same for every system; for what a sheet looks like,
// what the GM's list says of it and how a character is made, they ask the module of the sheet's system.
//
// A module lives in src/systems/<id>/ (Dragonbane's: web_module.cpp) and is listed in src/systems/web_registry.cpp. The browser has the
// same split: web/client/src/systems/<id>/ holds the sheet and the creator, web/client/src/systems/index.js lists them.
#pragma once

#include <string>
#include <string_view>

#include "game/character_file.h"
#include "game/dice.h"
#include "parsing/content.h"
#include "parsing/jsonutil.h"

namespace gm {

class SheetModule {
public:
    virtual ~SheetModule() = default;

    virtual std::string_view id() const = 0;               // the ruleset's id ("dragonbane")

    // The sheet as the page shows it, complete, its numbers derived. `content` is the content in English (what the numbers are worked
    // out with), `shown` the same in the language of the page (the same store for English). `asGm`: the editable document also carries
    // what only the GM may change. The program adds "system".
    virtual json sheetView(const CharacterFile& c, const ContentStore& content, const ContentStore& shown, bool asGm) const = 0;
    // What the GM's list of characters says of one, besides what the program adds (id, name, player, link, system).
    virtual json summary(const CharacterFile& c, const ContentStore& content, const ContentStore& shown) const = 0;
    // A set of changes a page sent, with the names of the content back in English (what the files keep).
    virtual json keepSet(const json& set, const ContentStore& /*content*/, const ContentStore& /*shown*/) const { return set; }
    // Upkeep of a sheet that was just read (Dragonbane: what weighs nothing goes to the tiny items): a set to apply to its file; empty for none.
    virtual json upkeep(const CharacterFile& /*c*/, const ContentStore& /*content*/) const { return json::object(); }

    // ---- making a character (the GM's creator)

    virtual bool hasCreator() const { return false; }
    // Everything the creator offers.
    virtual json creationCatalog(const ContentStore& /*content*/, const ContentStore& /*shown*/) const { return json::object(); }
    // A complete random set of choices, in the shape the creator sends them.
    virtual json creationRandom(const ContentStore& /*content*/, const ContentStore& /*shown*/, Dice& /*dice*/) const { return json::object(); }
    // What the review step shows for the choices so far.
    virtual json creationPreview(const json& /*choices*/, const ContentStore& /*content*/, const ContentStore& /*shown*/, Dice& /*dice*/) const { return json::object(); }
    // The sheet the choices make, as a document (the program gives it its id and dates); false with `error` (as shown) when they are not complete.
    virtual bool create(const json& /*choices*/, const ContentStore& /*content*/, const ContentStore& /*shown*/, Dice& /*dice*/, json& /*doc*/, std::string& error) const {
        error = "This game system has no character creator.";
        return false;
    }
};

// The module for a game system's sheets (by its ruleset), or null when this program has none.
const SheetModule* sheetModuleFor(const std::string& systemId);

// A sheet of a system this program has no module for: who the character is, and that the rest cannot be shown.
json unsupportedSheetView(const CharacterFile& c, const ContentStore& shown);

}  // namespace gm
