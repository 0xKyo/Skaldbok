#include "systems/dragonbane/web_module.h"

#include "parsing/i18n.h"
#include "systems/dragonbane/character.h"
#include "systems/dragonbane/creation.h"
#include "systems/dragonbane/web_creation.h"
#include "systems/dragonbane/web_sheet.h"
#include "systems/dragonbane/web_names.h"

namespace gm {
namespace {

// The typed sheet of a file (what it does not say has the book's defaults).
Character sheetOf(const CharacterFile& file) {
    Character c;
    Character::fromJson(file.doc.dump(), c, nullptr);
    c.id = file.id;
    return c;
}

class DragonbaneModule final : public SheetModule {
public:
    std::string_view id() const override { return "dragonbane"; }

    json sheetView(const CharacterFile& c, const ContentStore& content, const ContentStore& shown, bool asGm) const override {
        return characterView(sheetOf(c), content, shown, asGm);
    }

    json summary(const CharacterFile& c, const ContentStore& content, const ContentStore& shown) const override {
        return characterSummary(sheetOf(c), content, shown, std::string());
    }

    json keepSet(const json& set, const ContentStore& content, const ContentStore& shown) const override {
        return ShownNames{content, shown}.keepSet(set);              // a page in another language sends the names as it shows them
    }

    // Items that weigh nothing live in the tiny items, not in the inventory: moves the ones that are not there yet.
    json upkeep(const CharacterFile& c, const ContentStore& content) const override {
        Character copy = sheetOf(c);
        if (!moveTinyItems(copy, content)) return json::object();
        json doc;
        if (!jsonParse(copy.toJson(), doc, nullptr)) return json::object();
        return {{"inventory", doc["inventory"]}, {"tiny_items", doc["tiny_items"]}};
    }

    bool hasCreator() const override { return true; }

    json creationCatalog(const ContentStore& content, const ContentStore& shown) const override { return gm::creationCatalog(content, shown); }

    json creationRandom(const ContentStore& content, const ContentStore& shown, Dice& dice) const override {
        Creation c = randomCreation(content, dice);
        localizeCreation(c, content, shown);
        return creationToJson(c);
    }

    json creationPreview(const json& choices, const ContentStore& content, const ContentStore& shown, Dice& dice) const override {
        return gm::creationPreview(creationFromJson(choices, content), content, shown, dice);
    }

    bool create(const json& choices, const ContentStore& content, const ContentStore& shown, Dice& dice, json& doc, std::string& error) const override {
        const Creation wanted = creationFromJson(choices, content);       // the creator's choices: built by the book's rules
        const std::vector<std::string> problems = validateCreation(wanted, content);
        if (!problems.empty()) {
            const ShownNames names{content, shown};
            error = i18n::tr(i18n::current(), problems.front(), [&](const std::string& n) { return names.showAny(n); });
            return false;
        }
        return jsonParse(buildCharacter(wanted, content, dice).toJson(), doc, nullptr);
    }
};

}  // namespace

const SheetModule& dragonbaneSheetModule() {
    static const DragonbaneModule module;
    return module;
}

}  // namespace gm
