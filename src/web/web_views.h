// What the browser is shown. Everything a player may see is built here, field by field, from the GM app's own data:
// nothing is passed through wholesale, so a new field in a character file stays private until it is added on purpose.
// Creatures are the GM's and are never offered to players. The tables of the rules, cards and intros travel with their text.
#pragma once

#include <functional>
#include <string>

#include "parsing/content.h"
#include "parsing/jsonutil.h"
#include "game/messages.h"

namespace gm {

// (A character's sheet is its game system's: web/web_systems.h.)

// The Reference: everything under it is the same for the GM and for the players (types, rule chapters, creatures, the NPC lists), and
// which game system it is.
json contentSummary(const ContentStore& content);

// Where a link of a text leads ("[[player characters|player character]]": a keyword, an entry, a category, a rule, a section of an intro): what the page needs to
// open it. {"type": "none"} when it leads nowhere.
//   category -> {page}; entry -> {page, key}; rule -> {chapter, key}; section -> {page, title}
json linkTarget(const ContentStore& content, const std::string& ref);
bool contentList(const ContentStore& content, const std::string& typeId, const std::string& query, json& out);
bool rulesChapter(const ContentStore& content, const std::string& key, json& out);
json npcLists(const ContentStore& content);   // the random NPC generator's lists
json monsterList(const ContentStore& content, const std::string& query);
// `prefix` is where the picture is served from: "/gm" for the GM's routes, "" for the players'.
json monsterDetail(const ContentStore& content, const Monster& m, const std::string& prefix);

json publicCard(const ContentStore& content, const Entry& e);

}  // namespace gm
