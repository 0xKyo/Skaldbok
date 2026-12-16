#include "systems/dc20/web_module.h"

#include <algorithm>

#include "game/sheet_edit.h"
#include "parsing/i18n.h"
#include "systems/dc20/creation.h"
#include "systems/dc20/rules.h"
#include "systems/dc20/sheet.h"

namespace gm {
namespace dc20 {
namespace {

int intOf(const json& doc, const char* key, int fallback = 0) {
    const json* v = jsonFind(doc, key);
    return v && v->is_number() ? static_cast<int>(v->get<double>()) : fallback;
}

std::string capital(std::string s) {
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A');
    return s;
}

const char* shortOf(const std::string& id) {
    if (id == "might") return "MIG";
    if (id == "agility") return "AGI";
    if (id == "charisma") return "CHA";
    if (id == "intelligence") return "INT";
    if (id == "prime") return "PRM";
    return "";
}

json fieldsOf(const Entry& e) {
    json out = json::array();
    for (const Field& f : e.fields) out.push_back({{"label", f.label}, {"value", f.value}});
    return out;
}

// a card the sheet names, as the page lists it: its name (as the file has it when it is not loaded), its key, what it is
json cardView(const ContentStore& content, const char* category, const json& ref, bool withFields = false) {
    const Entry* e = cardOf(content, category, ref);
    json out = {{"name", e ? e->title : jsonStr(ref, "name")}, {"key", e ? e->key : jsonStr(ref, "key")}, {"subtitle", e ? e->subtitle : ""}, {"found", e != nullptr}};
    if (withFields) out["fields"] = e ? fieldsOf(*e) : json::array();
    return out;
}

json cards(const ContentStore& content, const json& doc, const char* key, const char* category, bool withFields = false) {
    json out = json::array();
    if (const json* l = jsonFind(doc, key); l && l->is_array())
        for (const json& r : *l) out.push_back(cardView(content, category, r, withFields));
    return out;
}

const std::vector<Entry>& all(const ContentStore& content, const char* category) {
    static const std::vector<Entry> none;
    Kind k;
    return kindFromKey(category, k) && kindActive(k) ? content.entries(k) : none;
}

json editableDoc(const json& doc, bool asGm) {
    json mine = json::object();
    const Ruleset& rules = dc20Ruleset();
    for (auto it = doc.begin(); it != doc.end(); ++it)
        if (sheet::playerMayEdit(it.key(), &rules) || (asGm && rules.gmMayEdit(it.key()))) mine[it.key()] = it.value();
    // what a blank sheet has and this file does not say yet
    const json blank = rules.blankSheet();
    for (auto it = blank.begin(); it != blank.end(); ++it)
        if (!mine.contains(it.key()) && (rules.playerMayEdit(it.key()) || (asGm && rules.gmMayEdit(it.key())))) mine[it.key()] = it.value();
    return mine;
}

}  // namespace

json sheetView(const json& doc, const ContentStore& content, bool asGm) {
    const Numbers n = numbersOf(doc, content);
    const json attrs = jsonFind(doc, "attributes") ? doc["attributes"] : json::object();

    json attributes = json::array();
    for (const char* id : kAttributes)
        attributes.push_back({{"key", id}, {"name", capital(id)}, {"short", shortOf(id)}, {"value", n.attribute(id)}, {"save", n.save(id)},
                              {"prime", std::ranges::find(n.primeAttributes, id) != n.primeAttributes.end()}});

    // skills: every skill of the book, with its mastery; trades and languages: the ones the character has
    const json* skillDoc = jsonFind(doc, "skills");
    int level = n.level;
    std::map<std::string, int> expertSkills, expertTrades;
    if (const json* t = jsonFind(doc, "traits"); t && t->is_array())
        for (const json& r : *t) {
            if (jsonStr(r, "expertise") == "skill") ++expertSkills[jsonStr(r, "choice")];
            if (jsonStr(r, "expertise") == "trade") ++expertTrades[jsonStr(r, "choice")];
        }
    json skills = json::array();
    for (const Entry& s : all(content, "skill")) {
        const int mastery = skillDoc ? intOf(*skillDoc, s.canon.c_str()) : 0;
        const std::string attribute = s.prop("attribute");
        skills.push_back({{"name", s.title},
                          {"id", s.canon},
                          {"key", s.key},
                          {"attribute", attribute},
                          {"attributeShort", shortOf(attribute)},
                          {"mastery", mastery},
                          {"masteryName", masteryName(mastery)},
                          {"bonus", n.attribute(attribute) + 2 * mastery},
                          {"limit", masteryLimit(level) + (expertSkills.contains(s.canon) ? 1 : 0)},
                          {"disadvantage", n.agilityDisadvantage && attribute == "agility"}});
    }
    json trades = json::array();
    if (const json* t = jsonFind(doc, "trades"); t && t->is_object())
        for (auto it = t->begin(); it != t->end(); ++it) {
            const int mastery = it.value().is_number() ? it.value().get<int>() : 0;
            if (mastery <= 0) continue;
            Kind k;
            const Entry* e = kindFromKey("trade", k) && kindActive(k) ? content.findByName(k, it.key()) : nullptr;
            trades.push_back({{"name", e ? e->title : it.key()},
                              {"id", it.key()},
                              {"key", e ? e->key : ""},
                              {"category", e ? e->prop("category") : ""},
                              {"mastery", mastery},
                              {"masteryName", masteryName(mastery)},
                              {"bonus", 2 * mastery},
                              {"limit", masteryLimit(level) + (expertTrades.contains(it.key()) ? 1 : 0)}});
        }
    json languages = json::array();
    if (const json* l = jsonFind(doc, "languages"); l && l->is_object())
        for (auto it = l->begin(); it != l->end(); ++it) {
            const int v = it.value().is_number() ? it.value().get<int>() : 0;
            if (v <= 0) continue;
            Kind k;
            const Entry* e = kindFromKey("language", k) && kindActive(k) ? content.findByName(k, it.key()) : nullptr;
            languages.push_back({{"name", e ? e->title : it.key()}, {"id", it.key()}, {"key", e ? e->key : ""}, {"level", v}, {"fluency", v >= 2 ? "Fluent" : "Limited"}});
        }

    // the class's features up to the level (its subclass's from level 3)
    const json* clsRef = jsonFind(doc, "class");
    const Entry* cls = clsRef ? cardOf(content, "class", *clsRef) : nullptr;
    const std::string subclass = jsonStr(doc, "subclass");
    json features = json::array();
    json subclasses = json::array();
    if (cls) {
        for (const Entry& f : all(content, "feature")) {
            if (f.prop("class") != cls->canon) continue;
            const int at = std::atoi(f.prop("level").c_str());
            const std::string sub = f.prop("subclass");
            if (!sub.empty() && std::ranges::find(subclasses, json(sub)) == subclasses.end()) subclasses.push_back(sub);
            if (at > level || (!sub.empty() && sub != subclass)) continue;
            features.push_back({{"name", f.title}, {"key", f.key}, {"subtitle", f.subtitle}, {"level", at}, {"subclass", sub}, {"flavor", f.prop("flavor") == "true"}});
        }
    }

    json traits = json::array();
    if (const json* t = jsonFind(doc, "traits"); t && t->is_array())
        for (const json& r : *t) {
            json v = cardView(content, "trait", r);
            v["cost"] = intOf(r, "cost");
            v["choice"] = jsonStr(r, "choice");
            traits.push_back(v);
        }

    json conditions = json::array();
    const json* condDoc = jsonFind(doc, "conditions");
    for (const Entry& c : all(content, "condition")) {
        const bool stacks = c.canon.ends_with(" X");
        conditions.push_back({{"id", c.canon},
                              {"name", stacks ? c.title.substr(0, c.title.size() - 2) : c.title},
                              {"key", c.key},
                              {"stacks", stacks},
                              {"value", condDoc && condDoc->is_object() ? intOf(*condDoc, c.canon.c_str()) : 0}});
    }

    const json* armorRef = jsonFind(doc, "armor");
    const json* shieldRef = jsonFind(doc, "shield");
    json inventory = jsonFind(doc, "inventory") && doc["inventory"].is_array() ? doc["inventory"] : json::array();
    json coins = jsonFind(doc, "coins") && doc["coins"].is_object() ? doc["coins"] : json::object();
    const Points p = pointsOf(doc);
    const int hpMax = n.hpMax;
    json ancestries = cards(content, doc, "ancestries", "ancestry");

    // what is against the rules, and nobody approved
    json issues = json::array();
    json withSystem = doc;                                  // (the creator's preview is a sheet that has no system written yet)
    if (!withSystem.contains("system")) withSystem["system"] = "dc20";
    for (const sheet::OpenIssue& i : sheet::openIssues(withSystem)) issues.push_back({{"key", i.key}, {"message", i.message}, {"status", i.status}});

    return {{"name", jsonStr(doc, "name")},
            {"nickname", jsonStr(doc, "nickname")},
            {"player", jsonStr(doc, "player")},
            {"level", level},
            {"ancestries", ancestries},
            {"class", cls ? json{{"name", cls->title}, {"key", cls->key}, {"subtitle", cls->subtitle}, {"kind", n.classKind}, {"combatTraining", n.combatTraining}}
                          : (clsRef && clsRef->is_object() ? json{{"name", jsonStr(*clsRef, "name")}, {"key", ""}} : json(nullptr))},
            {"subclass", subclass},
            {"subclasses", subclasses},
            {"combatMastery", n.combatMastery},
            {"prime", {{"value", n.prime}, {"attributes", n.primeAttributes}}},
            {"attributes", attributes},
            {"hp",
             {{"current", intOf(doc, "hp")},
              {"max", hpMax},
              {"temp", intOf(doc, "temp_hp")},
              {"bonus", intOf(doc, "hp_bonus")},
              {"bloodied", hpMax / 2},
              {"wellBloodied", hpMax / 4},
              {"deathThreshold", n.deathThreshold}}},
            {"sp", {{"current", intOf(doc, "sp")}, {"max", n.spMax}, {"bonus", intOf(doc, "sp_bonus")}}},
            {"mp", {{"current", intOf(doc, "mp")}, {"max", n.mpMax}, {"bonus", intOf(doc, "mp_bonus")}}},
            {"rest", {{"current", intOf(doc, "rest_points")}, {"max", n.restMax}}},
            {"grit", {{"current", intOf(doc, "grit")}, {"max", n.gritMax}}},
            {"defenses",
             {{"pd", {{"value", n.pd}, {"heavy", n.pd + 5}, {"brutal", n.pd + 10}, {"bonus", intOf(doc, "pd_bonus")}}},
              {"ad", {{"value", n.ad}, {"heavy", n.ad + 5}, {"brutal", n.ad + 10}, {"bonus", intOf(doc, "ad_bonus")}}},
              {"pdr", n.pdr},
              {"edr", n.edr},
              {"mdr", n.mdr}}},
            {"checks", {{"attack", n.attack}, {"spell", n.attack}, {"martial", n.attack}, {"saveDc", n.saveDc}, {"initiative", n.initiative}}},
            {"movement", {{"speed", n.speed}, {"jump", n.jump}, {"agilityDisadvantage", n.agilityDisadvantage}}},
            {"skills", skills},
            {"trades", trades},
            {"languages", languages},
            {"features", features},
            {"traits", traits},
            {"maneuvers", cards(content, doc, "maneuvers", "maneuver")},
            {"spells", cards(content, doc, "spells", "spell")},
            {"talents", cards(content, doc, "talents", "talent")},
            {"known", {{"maneuvers", n.maneuversKnown}, {"spells", n.spellsKnown}, {"cantrips", n.cantripsKnown}}},
            {"equipment",
             {{"weapons", cards(content, doc, "weapons", "weapon", true)},
              {"armor", armorRef && armorRef->is_object() ? cardView(content, "armor", *armorRef, true) : json(nullptr)},
              {"shield", shieldRef && shieldRef->is_object() ? cardView(content, "shield", *shieldRef, true) : json(nullptr)},
              {"inventory", inventory},
              {"coins", coins}}},
            {"conditions", conditions},
            {"points",
             {{"skills", {{"spent", p.skillsWithConversions}, {"total", p.skills}}},
              {"trades", {{"spent", p.tradesSpent}, {"total", p.trades}}},
              {"languages", {{"spent", p.languagesSpent}, {"total", p.languages}}},
              {"ancestry", {{"spent", p.ancestrySpent}, {"total", p.ancestry}}},
              {"attributes", {{"total", attributePoints(level)}}}}},
            {"limits", {{"attribute", attributeLimit(level)}, {"mastery", masteryLimit(level)}, {"level", kMaxLevel}}},
            {"about", {{"appearance", jsonStr(doc, "appearance")}, {"notes", jsonStr(doc, "notes")}}},
            {"issues", issues},
            {"doc", editableDoc(doc, asGm)}};
}

namespace {

class Dc20Module final : public SheetModule {
public:
    std::string_view id() const override { return "dc20"; }

    json sheetView(const CharacterFile& c, const ContentStore& content, const ContentStore& /*shown*/, bool asGm) const override {
        json view = dc20::sheetView(c.doc, content, asGm);
        view["name"] = c.name;
        view["nickname"] = c.nickname;
        view["player"] = c.player;
        view["updatedAt"] = c.updatedAt;
        view["revision"] = c.revision;
        view["locked"] = c.locked;
        return view;
    }

    // "Dwarf Barbarian 1"
    json summary(const CharacterFile& c, const ContentStore& content, const ContentStore& /*shown*/) const override {
        std::string ancestry;
        if (const json* a = jsonFind(c.doc, "ancestries"); a && a->is_array())
            for (const json& r : *a) ancestry += (ancestry.empty() ? "" : "/") + jsonStr(r, "name");
        const json* cls = jsonFind(c.doc, "class");
        const Numbers n = numbersOf(c.doc, content);
        return {{"ancestry", ancestry},
                {"class", cls && cls->is_object() ? jsonStr(*cls, "name") : ""},
                {"level", n.level},
                {"hp", {{"current", intOf(c.doc, "hp")}, {"max", n.hpMax}}}};
    }

    bool hasCreator() const override { return true; }
    json creationCatalog(const ContentStore& content, const ContentStore& /*shown*/) const override { return dc20::creationCatalog(content); }
    json creationRandom(const ContentStore& content, const ContentStore& /*shown*/, Dice& dice) const override { return randomChoices(content, dice); }

    // the review step: the sheet the choices make, as the sheet shows it, and what is still missing or not allowed
    json creationPreview(const json& choices, const ContentStore& content, const ContentStore& /*shown*/, Dice& /*dice*/) const override {
        json doc;
        const std::vector<std::string> problems = buildSheet(choices, content, doc);
        json view = dc20::sheetView(doc, content, true);
        view["name"] = jsonStr(choices, "name");
        view["player"] = jsonStr(choices, "player");
        return {{"problems", problems}, {"sheet", view}};
    }

    bool create(const json& choices, const ContentStore& content, const ContentStore& /*shown*/, Dice& /*dice*/, json& doc, std::string& error) const override {
        const std::vector<std::string> problems = buildSheet(choices, content, doc);
        if (!problems.empty()) {
            error = i18n::tr(i18n::current(), problems.front());
            return false;
        }
        return true;
    }
};

}  // namespace
}  // namespace dc20

const SheetModule& dc20SheetModule() {
    static const dc20::Dc20Module module;
    return module;
}

}  // namespace gm
