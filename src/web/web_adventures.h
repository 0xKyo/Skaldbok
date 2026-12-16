// The adventures the GM can read: a folder with an adventure.yaml (docs/ADVENTURES.md). An adventure is of no game system: the books' are in
// <data>/adventures/<id>, the user's in <prefs>/packs/<id> (one of the user's wins over a book's of the same id), and a game system may still
// bring one of its own in <data>/systems/<system>/packs/<id> (`systemDir` below is the running system's folder). Nothing here is part of the
// content store: the adventure is a document that is read. Its NPCs and monsters are its cast (cast.yaml): who they are, and the stat block
// each system gives them; the one that runs shows its own, or the profile alone when it has none.
#pragma once

#include <string>

#include "parsing/content.h"
#include "parsing/jsonutil.h"

namespace gm {

// {"adventures": [{id, name, title, chapters}]}, by name.
json adventureList(const std::string& systemDir, const std::string& prefsDir);

// {"id", "name", "title", "chapters": [...nodes...], "tables": {name: {title, dice, columns, rows}}, "creatures": {ref: creature}, "notes"}; null when
// there is no such adventure. A node names a creature by its id in the cast ("hardy"), or by the key of a creature of the content (an adventure
// written before there was a cast). Each creature: {name, kind, key (of the running system's stat block, or null), match ("cast": the cast
// says which; "name": a creature of the system with its name), profile ({name, kind, category, description, image}: when the cast has it)}.
json adventureDetail(const std::string& systemDir, const std::string& prefsDir, const std::string& id, const ContentStore& content);

// The file of a picture of an adventure ("images/maps/outskirt.jpg", inside the pack's images folder); "" when the path is not one of those or
// the file is not there. The path comes from the request, so only a plain relative path to a picture under images/ is accepted.
std::string adventureImagePath(const std::string& systemDir, const std::string& prefsDir, const std::string& id, const std::string& relative);

// The GM's own notes on an adventure's nodes (an NPC...), kept in the GM's folder, never in the pack: {node id: text}.
json adventureNotes(const std::string& prefsDir, const std::string& id);

struct NoteResult {
    int status = 200;
    std::string error;
};

// Sets the note of a node (an empty text removes it). `id` must be an adventure that exists.
NoteResult saveAdventureNote(const std::string& systemDir, const std::string& prefsDir, const std::string& id, const std::string& node, const std::string& text);

}  // namespace gm
