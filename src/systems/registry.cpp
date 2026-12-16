// The rulesets this program has (game/ruleset.h): one per folder of src/systems. A new one is a line here, and its web half a line in
// src/systems/web_registry.cpp.
#include "game/ruleset.h"
#include "parsing/systems.h"
#include "systems/dc20/rules.h"
#include "systems/dragonbane/rules.h"

namespace gm {

const Ruleset* rulesetById(std::string_view id) {
    if (id == dragonbaneRuleset().id()) return &dragonbaneRuleset();
    if (id == dc20Ruleset().id()) return &dc20Ruleset();
    return nullptr;
}

const Ruleset* rulesetForSystem(const std::string& systemId) { return rulesetById(rulesetOf(systemId)); }

}  // namespace gm
