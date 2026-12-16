// Editing a character sheet from more than one place at once: the player on the web, the GM in the app.
//
// Everything is field by field. A change is a "set": the parts of the character file that differ, in the file's own shape (arrays and
// scalars replace; `reviews`, and the objects the system's ruleset says so of, such as Dragonbane's `attributes` and `coins`, merge key
// by key). Applying a set to the file as it is on disk, instead of writing a whole copy back, is what lets two people edit the same sheet
// without one erasing the other's change.
//
// The rules are not enforced by refusing: a player may do what the book does not allow, and the sheet says so (issues). The GM then
// approves it (it becomes normal) or rejects it (it stays flagged until the player fixes it by hand).
//
// Nothing here knows a game's rules: the keys every sheet has are game/character_file.h's, and the ruleset of the sheet's system
// (game/ruleset.h) says what its other keys may hold and what is against its rules.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "game/changelog.h"
#include "game/character_file.h"
#include "game/ruleset.h"
#include "parsing/jsonutil.h"

namespace gm::sheet {

// The ruleset of a character file's system (its "system", or the default one); null when this program has none for it.
const Ruleset* rulesFor(const json& doc);

// What a player may change from the web: the core's name, nickname, appearance and notes, and the keys the system's ruleset allows
// (never who the character is in the game, nor the bookkeeping: id, revision, lock, reviews, dates). Without a ruleset, the default
// system's.
bool playerMayEdit(std::string_view key, const Ruleset* rules = nullptr);

struct Applied {
    bool ok = true;
    std::string error;                    // what was wrong, for the player ("hp must be a whole number")
    std::vector<std::string> keys;        // the top-level keys whose value actually changed
};
// Checks the set's types and sizes and applies it to `doc`. With asPlayer, only playerMayEdit keys are accepted. A sheet of a system
// this program has no ruleset for cannot be edited.
Applied applySet(json& doc, const json& set, bool asPlayer);
// The set that turns `before` into `after` (dates, ids and the revision are left out).
json diff(const json& before, const json& after);
// Applies a set without checking it (the GM's own edits, undo). A null inside `reviews` removes that review.
void merge(json& doc, const json& set);
// "HP 10 → 7; +Rope" for the parts named in the two sets (as stored in ChangeEntry), the system's keys in its ruleset's words.
std::string describe(const json& before, const json& after, const Ruleset* rules = nullptr);

// ---- rules: what the sheet's ruleset finds against them, and the GM's rulings on it (the file's "reviews")

std::vector<Issue> rulesIssues(const json& doc, const AttributeName& attributeName = nullptr);
std::vector<OpenIssue> openIssues(const json& doc, const AttributeName& attributeName = nullptr);      // the issues nobody approved
void prune(json& doc);                                       // rulings that no longer apply are forgotten
bool review(json& doc, const std::string& key, bool approve);

// ---- editing a character file

struct EditResult {
    bool ok = false;
    int status = 200;                     // HTTP-like: 400 invalid, 404 no such character, 423 locked
    std::string error;
    CharacterFile character;              // the sheet after the edit
    std::vector<std::string> keys;
};
// Applies `set` to the character file at `path` and writes it back atomically (revision + 1). The change is logged with `by` when
// there is a log. A locked sheet refuses a player.
EditResult editFile(const std::string& path, const std::string& characterId, const json& set, bool asPlayer, ChangeLog* log);

}  // namespace gm::sheet
