// What a game system's rules say about its character sheets: the part of a ruleset that needs no screen (the web's half is
// web/web_systems.h). Everything that is the same in every system (who the character is, editing a sheet from two places at once,
// rulings, the change log) is the program's (game/sheet_edit.h); it asks the ruleset of the sheet's system about the rest.
//
// A ruleset lives in src/systems/<id>/ and is listed in src/systems/registry.cpp. A game system names the one it uses in its
// system.yaml ("ruleset:"), so a variant of a game can reuse its rules.
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "parsing/jsonutil.h"

namespace gm {

namespace sheet {

// Something on a sheet that is against the rules. The player may do it anyway; the sheet says so until the GM approves it.
struct Issue {
    std::string key;                      // "hp", "attr:strength", "skill:Axes", "encumbrance", "hpmax"...
    std::string message;                  // in English (the page translates it)
    std::string value;                    // what is wrong, so a ruling applies to exactly this and not to a worse case later
};
struct OpenIssue : Issue {
    std::string status;                   // pending | rejected
};

// What an attribute is called in the messages (English, id -> "Strength"); without it, the id with a capital letter.
using AttributeName = std::function<std::string(const std::string&)>;

}  // namespace sheet

class Ruleset {
public:
    virtual ~Ruleset() = default;

    virtual std::string_view id() const = 0;

    // ---- the system's own keys of a character file (the core's are game/character_file.h's)

    // An old file, or a set of changes meant for one, brought up to date (keys renamed, old spellings).
    virtual void migrate(json& /*doc*/) const {}
    // Its keys a player may change from the web.
    virtual bool playerMayEdit(std::string_view key) const = 0;
    // Its keys only the GM may change (who the character is in this game: Dragonbane's kin, profession, school).
    virtual bool gmMayEdit(std::string_view key) const = 0;
    // What is wrong with a value of one of its keys, in English ("hp must be a whole number"); "" if it is fine. A key that is not its
    // own: "unknown field <key>".
    virtual std::string validate(const std::string& key, const json& value) const = 0;
    // Its keys whose value is an object changed key by key (a set names only the parts that changed: "attributes", "coins").
    virtual bool mergedObject(std::string_view /*key*/) const { return false; }
    // A change of one of its keys in words, for the change log ("HP 10 → 7", "+Rope"); "" to let the program say it its own way.
    virtual std::string describe(const std::string& /*key*/, const json& /*before*/, const json& /*after*/) const { return {}; }
    // A sheet with nothing chosen yet, as a document (its own keys, and the "format" of its shape): what "New character" starts from.
    virtual json blankSheet() const { return json::object(); }

    // ---- the rules

    // What is against the rules on this sheet (the whole file), approved or not.
    virtual std::vector<sheet::Issue> issues(const json& /*doc*/, const sheet::AttributeName& /*attributeName*/) const { return {}; }
    // What changes on a character's sheet when a new shift of play begins (Dragonbane: the rests can be taken again), as a set; empty for none.
    virtual json newShift() const { return json::object(); }
};

// The ruleset a game system's sheets are read with (parsing/systems.h, rulesetOf), or null when this program has none for it.
const Ruleset* rulesetForSystem(const std::string& systemId);
// The ruleset with that id (src/systems/registry.cpp), or null.
const Ruleset* rulesetById(std::string_view id);

}  // namespace gm
