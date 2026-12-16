#include "systems/dragonbane/web_sheet.h"

#include <algorithm>
#include <cstdlib>

#include "systems/dragonbane/conditions.h"
#include "game/sheet_edit.h"
#include "parsing/fts.h"
#include "parsing/i18n.h"
#include "systems/dragonbane/creation.h"
#include "systems/dragonbane/rules.h"
#include "systems/dragonbane/web_names.h"
#include "web/web_views.h"

namespace gm {
namespace {

std::string tr(const ContentStore& shown, const std::string& english) { return i18n::tr(shown.language(), english); }

const Entry* resolve(const ContentStore& cs, Kind kind, const Ref& r) {
    if (!r.key.empty())
        if (const Entry* e = cs.entry(kind, cs.idByKey(kind, r.key))) return e;
    return r.name.empty() ? nullptr : cs.findByName(kind, r.name);
}

// The raw parts of the sheet a player may change: what the editor works on and sends back as a set.
json editableDoc(const Character& c, bool asGm) {
    json all, mine = json::object();
    jsonParse(c.toJson(), all, nullptr);
    const Ruleset& rules = dragonbaneRuleset();
    for (auto it = all.begin(); it != all.end(); ++it)
        if (sheet::playerMayEdit(it.key(), &rules) || (asGm && rules.gmMayEdit(it.key()))) mine[it.key()] = it.value();
    return mine;
}

// What is against the rules on this sheet and has not been approved: the player sees it in red until it is fixed or the GM approves it.
json issuesView(const Character& c, const ShownNames& names) {
    json out = json::array();
    const auto name = [&](const std::string& n) { return names.showAny(n); };
    const sheet::AttributeName english = [&](const std::string& id) { return names.en.attributeName(id); };        // the messages are English, then shown
    for (const sheet::OpenIssue& i : sheet::openIssues(c, english))
        out.push_back({{"key", i.key}, {"message", i18n::tr(names.shown.language(), i.message, name)}, {"status", i.status}});
    return out;
}

json fieldList(const std::vector<Field>& fields) {
    json out = json::array();
    for (const Field& f : fields) out.push_back({{"label", f.label}, {"value", f.value}});
    return out;
}

// An ability or spell: the full card if the content is loaded, otherwise just the name it was saved with.
json refView(const ContentStore& shown, Kind kind, const Ref& r) {
    if (const Entry* e = resolve(shown, kind, r)) {
        json card = publicCard(shown, *e);
        card["found"] = true;
        return card;
    }
    return {{"key", r.key}, {"kind", kindKey(kind)}, {"name", r.name.empty() ? r.key : r.name}, {"found", false}};
}

json itemView(const ShownNames& names, const Item& it) {
    const ContentStore& cs = names.en;
    const Entry* card = nullptr;
    if (!it.key.empty())
        for (Kind k : {Kind::Weapon, Kind::Armor, Kind::Gear})
            if (!card) card = cs.entry(k, cs.idByKey(k, it.key));
    const Entry* shownCard = card ? sameEntry(names.shown, *card) : nullptr;
    // what it weighs: its own weight, else the one in the book (by its key, or by its name when it was written by hand), else the usual
    double weight = itemWeight(it);
    if (it.weight < 0) {
        const Entry* book = card ? card : (it.key.empty() && !it.name.empty() ? cs.findByName(Kind::Gear, it.name) : nullptr);
        if (book && catalogWeight(*book) >= 0) weight = catalogWeight(*book);
    }
    // the numbers of a weapon or armor: "id" is the field's English label (what the page looks them up by), "label" as shown
    json stats = json::array();
    if (shownCard)
        for (const Field& f : shownCard->fields)
            for (const char* id : {"Damage", "Grip", "Range", "Durability", "Features", "Armor rating"})
                if (f.label == tr(names.shown, id)) stats.push_back({{"id", id}, {"label", f.label}, {"value", f.value}});
    // what wearing or wielding it does by itself: the skills that get a bane (armor, helmet) and whether a weapon is a ranged one
    const Entry* effect = card;                       // an item written by name only ("Chainmail") still has its effects
    for (Kind k : {Kind::Armor, Kind::Weapon})
        if (!effect && !it.name.empty()) effect = cs.findByName(k, it.name);
    const std::vector<std::string> banes = effect ? effect->list("banes") : std::vector<std::string>();
    json baneLabels = json::object();                 // the banes (English, like the skills' "id") as shown
    for (const std::string& b : banes) {
        const std::string skill = names.show({Kind::Skill}, "", b);
        baneLabels[b] = skill != b ? skill : tr(names.shown, b);
    }
    const bool ranged = effect && effect->kind == Kind::Weapon && effect->prop("kind") == "ranged";
    return {{"name", names.show({Kind::Weapon, Kind::Armor, Kind::Gear}, it.key, it.name)}, {"count", it.count}, {"note", it.note}, {"weight", weight},
            {"stats", stats}, {"banes", banes}, {"baneLabels", baneLabels}, {"ranged", ranged},
            {"description", shownCard ? shownCard->body : std::string()}};
}

json skillRows(const Character& c, const ShownNames& names) {
    const ContentStore& cs = names.en;
    struct Row {
        std::string name, attribute, category;
        const SkillEntry* entry = nullptr;
        std::string key;                                 // the content key, so the editor can send it back
    };
    auto entryFor = [&](const std::string& key, const std::string& name) -> const SkillEntry* {
        for (const SkillEntry& s : c.skills)
            if ((!key.empty() && s.ref.key == key) || lowerCopy(s.ref.name) == lowerCopy(name)) return &s;
        return nullptr;
    };
    std::vector<Row> rows;
    std::vector<const SkillEntry*> used;
    for (const Entry& e : cs.entries(Kind::Skill)) {
        const std::string attribute = e.prop("attribute"), category = e.prop("category");
        if (cs.attributes().indexOf(attribute) < 0 || category == "magic") continue;              // schools come with the profession
        const SkillEntry* entry = entryFor(e.key, e.title);
        if (entry) used.push_back(entry);
        rows.push_back({e.title, attribute, category, entry, e.key});
    }
    for (const SkillEntry& s : c.skills)                                            // a school of magic, or a skill of a removed pack
        if (!std::ranges::contains(used, &s)) rows.push_back({s.ref.name, s.attribute, "other", &s, s.ref.key});
    auto rank = [](const std::string& cat) { return cat == "core" ? 0 : cat == "weapon" ? 1 : 2; };
    std::ranges::stable_sort(rows, [&](const Row& a, const Row& b) {
        return rank(a.category) != rank(b.category) ? rank(a.category) < rank(b.category) : lowerCopy(a.name) < lowerCopy(b.name);
    });
    json out = json::array();
    for (const Row& r : rows) {
        const std::string attributeId = cs.attributes().idOf(r.attribute);          // an old sheet may still hold the code ("STR")
        const bool known = !attributeId.empty();
        if (!known && !r.entry) continue;
        // "id": the English name (what the sheet's rule checks and an armor's banes name it by); "name" as shown
        out.push_back({{"id", r.name},
                       {"name", names.show({Kind::Skill}, r.key, r.name)},
                       {"key", r.key},
                       {"attribute", known ? attributeId : r.attribute},
                       {"attributeLabel", known ? names.shown.attributeAbbr(attributeId) : r.attribute},
                       {"category", r.category},
                       {"level", skillLevel(cs.attributes(), c, r.entry, r.attribute)},
                       {"base", known ? baseChance(cs.attributes(), c.attr.get(attributeId)) : 0},
                       {"trained", r.entry && r.entry->trained},
                       {"marked", r.entry && r.entry->marked}});
    }
    return out;
}

}  // namespace

json characterView(const Character& c, const ContentStore& cs, const ContentStore& shown, bool asGm) {
    const ShownNames names{cs, shown};
    const Entry* kin = resolve(cs, Kind::Kin, c.kin);
    const Entry* profession = resolve(cs, Kind::Profession, c.profession);
    const Entry* kinShown = kin ? sameEntry(shown, *kin) : nullptr;
    const Entry* professionShown = profession ? sameEntry(shown, *profession) : nullptr;
    const int kinMovement = kin ? std::atoi(kin->prop("movement").c_str()) : 0;
    const AgeDef& age = cs.age(c.age);
    Character weighed = c;                            // items never weighed by hand weigh what their card says
    fillWeights(weighed, cs);

    // "key" is the attribute's id (what the sheet keeps them by), "short" and "name" as shown
    const AttributeSet& rules = cs.attributes();
    json attributes = json::array();
    for (const AttributeDef& a : rules.attributes())
        attributes.push_back({{"key", a.id}, {"short", shown.text(a.abbrKey)}, {"name", shown.text(a.nameKey)}, {"description", shown.text(a.descriptionKey)},
                              {"value", c.attr.get(a.id)}, {"baseChance", baseChance(rules, c.attr.get(a.id))}});
    // the damage bonus of each attribute the table is for, as {key, short, value}
    json damageBonuses = json::array();
    if (const Lookup* bonus = rules.lookup("damage-bonus"))
        for (const std::string& id : bonus->attributes)
            damageBonuses.push_back({{"key", id}, {"short", shown.attributeAbbr(id)}, {"value", damageBonus(rules, c.attr.get(id))}});
    json conditions = json::array();
    for (int i = 0; i < 6; ++i)
        conditions.push_back({{"id", kConditions[i].name}, {"name", tr(shown, kConditions[i].name)}, {"attribute", kConditions[i].attribute},
                              {"attributeShort", shown.attributeAbbr(kConditions[i].attribute)}, {"active", (c.conditions & (1u << i)) != 0}});

    json abilities = json::array(), spells = json::array(), weapons = json::array(), inventory = json::array(), tiny = json::array();
    for (const Ref& r : c.abilities) abilities.push_back(refView(shown, Kind::Ability, r));
    for (const Ref& r : c.spells) spells.push_back(refView(shown, Kind::Spell, r));
    for (const Item& it : c.weapons) weapons.push_back(itemView(names, it));
    for (const Item& it : c.inventory) inventory.push_back(itemView(names, it));
    for (const std::string& t : c.tinyItems) tiny.push_back(names.showTiny(t));

    return {{"name", c.name},
            {"nickname", c.nickname},
            {"player", c.player},
            {"age", {{"id", age.id}, {"label", shown.age(c.age).name}}},
            {"kin", {{"name", names.show({Kind::Kin}, c.kin.key, c.kin.name)}, {"description", kinShown ? kinShown->prop("description") : std::string()}}},
            {"profession", {{"name", names.show({Kind::Profession}, c.profession.key, c.profession.name)}, {"description", professionShown ? professionShown->body : std::string()}}},
            {"school", names.show({Kind::Skill}, "", c.school)},
            {"attributes", attributes},
            {"hp", {{"current", c.hp}, {"max", maxHp(c)}, {"bonus", c.hpBonus}}},
            {"death", {{"successes", c.deathSuccesses}, {"failures", c.deathFailures}}},
            {"rest", {{"round", c.roundRest}, {"stretch", c.stretchRest}}},
            {"wp", {{"current", c.wp}, {"max", maxWp(c)}, {"bonus", c.wpBonus}}},
            {"conditions", conditions},
            {"derived",
             {{"movement", kinMovement > 0 ? json(kinMovement + movementModifier(rules, c.attr.get(kAgility))) : json(nullptr)},
              {"damageBonus", damageBonuses},
              {"encumbrance", {{"carried", carriedItems(weighed)}, {"limit", encumbranceLimit(c)}}},
              {"trainedSkills", age.trainedSkills()}}},
            {"skills", skillRows(c, names)},
            {"abilities", abilities},
            {"spells", spells},
            {"equipment",
             {{"weapons", weapons},
              {"armor", c.armor.name.empty() ? json(nullptr) : itemView(names, c.armor)},
              {"helmet", c.helmet.name.empty() ? json(nullptr) : itemView(names, c.helmet)},
              {"inventory", inventory},
              {"tinyItems", tiny},
              {"coins", {{"gold", c.gold}, {"silver", c.silver}, {"copper", c.copper}}}}},
            {"about", {{"weakness", c.weakness}, {"memento", c.memento}, {"appearance", c.appearance}, {"notes", c.notes}}},
            {"updatedAt", c.updatedAt},
            {"revision", c.revision},
            {"locked", c.locked},
            {"issues", issuesView(c, names)},
            {"doc", names.showDoc(editableDoc(c, asGm))}};
}

json characterSummary(const Character& c, const ContentStore& content, const ContentStore& shown, const std::string& link) {
    const ShownNames names{content, shown};
    json conditions = json::array();
    for (int i = 0; i < 6; ++i)
        if (c.conditions & (1u << i)) conditions.push_back(tr(shown, kConditions[i].name));
    const AgeDef& age = shown.age(c.age);
    return {{"id", c.id},
            {"name", c.name.empty() ? c.id : c.name},
            {"player", c.player},
            {"kin", names.show({Kind::Kin}, c.kin.key, c.kin.name)},
            {"profession", names.show({Kind::Profession}, c.profession.key, c.profession.name)},
            {"age", shown.age(c.age).name},
            {"hp", {{"current", c.hp}, {"max", maxHp(c)}}},
            {"wp", {{"current", c.wp}, {"max", maxWp(c)}}},
            {"conditions", conditions},
            {"link", link}};
}

}  // namespace gm
