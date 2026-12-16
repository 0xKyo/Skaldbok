// Dragonbane's ruleset (game/ruleset.h): what the keys of its character sheet may hold, what the book does not allow on one, and the
// change log's words for its keys. The sheet itself is character.h; making one, creation.h.
#pragma once

#include <vector>

#include "game/ruleset.h"
#include "systems/dragonbane/character.h"

namespace gm {

const Ruleset& dragonbaneRuleset();

}  // namespace gm

namespace gm::sheet {

// The book's rules on a Dragonbane sheet (what Ruleset::issues finds on its file), and the GM's rulings on them, on the typed sheet.
std::vector<Issue> rulesIssues(const Character& c, const AttributeName& attributeName = nullptr);
std::vector<OpenIssue> openIssues(const Character& c, const AttributeName& attributeName = nullptr);      // the issues nobody approved
void prune(Character& c);                                    // rulings that no longer apply are forgotten
bool review(Character& c, const std::string& key, bool approve);

}  // namespace gm::sheet
