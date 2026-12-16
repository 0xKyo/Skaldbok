#include "game/character_file.h"

#include <set>

#include "parsing/fts.h"
#include "parsing/i18n.h"
#include "parsing/systems.h"

namespace gm {

namespace {
const std::set<std::string, std::less<>> kCore = {"format", "revision", "id", "system", "name", "nickname", "player", "appearance", "notes",
                                                  "locked", "reviews", "created_at", "updated_at"};
const std::set<std::string, std::less<>> kCorePlayer = {"name", "nickname", "appearance", "notes"};
}  // namespace

bool isCoreKey(std::string_view key) { return kCore.contains(key); }
bool corePlayerKey(std::string_view key) { return kCorePlayer.contains(key); }

std::string CharacterFile::displayName() const {
    std::string out = name.empty() ? i18n::tr("(unnamed)") : name;
    if (!nickname.empty()) out += " \"" + nickname + "\"";
    return out;
}

CharacterFile CharacterFile::fromDoc(json doc, const std::string& id) {
    CharacterFile c;
    if (!doc.is_object()) doc = json::object();
    c.id = id.empty() ? jsonStr(doc, "id") : id;
    c.system = trimmed(jsonStr(doc, "system"));
    if (c.system.empty()) c.system = kDefaultSystem;
    c.name = jsonStr(doc, "name");
    c.nickname = jsonStr(doc, "nickname");
    c.player = jsonStr(doc, "player");
    c.revision = jsonInt(doc, "revision");
    c.locked = jsonBool(doc, "locked");
    c.createdAt = jsonStr(doc, "created_at");
    c.updatedAt = jsonStr(doc, "updated_at");
    c.doc = std::move(doc);
    return c;
}

bool CharacterFile::fromJson(const std::string& text, CharacterFile& out, std::string* error) {
    json j;
    if (!jsonParse(text, j, error)) return false;
    if (!j.is_object()) {
        if (error) *error = "a character file must be a mapping";
        return false;
    }
    out = fromDoc(std::move(j));
    return true;
}

}  // namespace gm
