// The GM's changes to the Rules: any card, rule, intro or creature can be edited or removed, and new ones added. They are kept in
// changes.yaml of the GM's own pack (parsing/changes.cpp says its format and lays it over the content), so Core is never written and any
// change can be taken back. Only the GM's API reaches this.
#pragma once

#include <string>

#include "parsing/content.h"
#include "web/web_homebrew.h"

namespace gm {

// An item as the editor takes it: {key, what: "card" | "creature" | "rule" | "intro", title, subtitle, fields, body, sections, tables,
// props, lists, added, edited}. Null when there is no such item.
json changeItem(const ContentStore& cs, const std::string& key);

// What was removed, to bring back: {"removed": [{key, title}]}
json changeList(const ContentStore& cs);

// Writes over an item with what the editor sends (the same shape; what is missing stays as it was).
HomebrewResult saveChange(const std::string& prefsDir, const ContentStore& cs, const std::string& key, const json& body);
// A new one: the item, with "kind" (a card's, "creature" or "rule"), and for a rule "parent" (the key of the rule it hangs from; none makes
// a new category) and "tab". Answers {"key": ...}.
HomebrewResult addItem(const std::string& prefsDir, const ContentStore& cs, const json& body);
HomebrewResult removeItem(const std::string& prefsDir, const ContentStore& cs, const std::string& key);
// Back to how it was: an edit is undone, a removed item returns.
HomebrewResult restoreItem(const std::string& prefsDir, const std::string& key);

}  // namespace gm
