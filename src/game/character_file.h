// A character file as the parts of the program that do not know the game's rules see it (the web server's lists and links, the
// campaigns, the editing of a sheet from two places, backups): whatever game system it is for.
//
// A character is one YAML file, characters/<id>.yaml (docs/CHARACTERS.md). Some of its keys are the same in every system: who the
// character is and the bookkeeping (isCoreKey). Every other key is the system's own sheet, which only its ruleset reads and writes
// (game/ruleset.h; Dragonbane's: src/systems/dragonbane). `system` says which; a file that does not say is the default system's.
#pragma once

#include <string>
#include <string_view>

#include "parsing/jsonutil.h"

namespace gm {

struct CharacterFile {
    std::string id;                  // the file name without .yaml: the identity
    std::string system;              // the game system it is for ("dragonbane")
    std::string name, nickname, player;
    int revision = 0;                // +1 on every save, by whichever program saves
    bool locked = false;             // the GM switched the player's editing off
    std::string createdAt, updatedAt;
    json doc = json::object();       // the whole file, the system's own keys included

    std::string displayName() const;             // "Aria "Silvervoice""
    // Reads the core and keeps the whole document. Fails only when the text is not a YAML/JSON mapping.
    static bool fromJson(const std::string& text, CharacterFile& out, std::string* error);
    // The same, from a document already parsed.
    static CharacterFile fromDoc(json doc, const std::string& id = {});
};

// The keys every system's sheet has: who the character is (name, nickname, player, appearance, notes, system) and the bookkeeping (format,
// id, revision, lock, rulings, dates).
bool isCoreKey(std::string_view key);
// The core keys a player may change from the web (the rest of the core is the GM's or the program's).
bool corePlayerKey(std::string_view key);

}  // namespace gm
