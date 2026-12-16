#include "systems/dc20/rules.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "game/character_file.h"

namespace gm {

// ------------------------------------------------------------------------------------------------ the progression table
namespace dc20 {

int combatMastery(int level) { return (std::clamp(level, 1, kMaxLevel) + 1) / 2; }
int attributeLimit(int level) { return 3 + std::clamp(level, 1, kMaxLevel) / 5; }
int masteryLimit(int level) { return 1 + std::clamp(level, 1, kMaxLevel) / 5; }

namespace {
// what levels 2..10 give (the table's columns): attribute, skill and trade points
struct LevelGain {
    int level, attribute, skill, trade;
};
constexpr LevelGain kGains[] = {{3, 1, 1, 1}, {5, 1, 2, 1}, {6, 0, 1, 0}, {8, 1, 1, 1}, {10, 1, 2, 1}};

int gained(int level, int LevelGain::*what) {
    int n = 0;
    for (const LevelGain& g : kGains)
        if (g.level <= level) n += g.*what;
    return n;
}
}  // namespace

int attributePoints(int level) { return gained(level, &LevelGain::attribute); }
int skillPoints(int level) { return 5 + gained(level, &LevelGain::skill); }
int tradePoints(int level) { return 3 + gained(level, &LevelGain::trade); }
int languagePoints(int /*level*/) { return 2; }
int ancestryPoints(int level) { return 5 + (level >= 4 ? 2 : 0) + (level >= 7 ? 2 : 0); }

const char* masteryName(int mastery) {
    static const char* names[] = {"Untrained", "Novice", "Adept", "Expert", "Master", "Grandmaster"};
    return names[std::clamp(mastery, 0, 5)];
}

}  // namespace dc20

namespace {

using namespace dc20;

const std::set<std::string, std::less<>> kPlayerKeys = {"level", "attributes", "skills", "trades", "languages", "maneuvers", "spells", "talents", "traits",
                                                        "weapons", "armor", "shield", "inventory", "coins", "hp", "temp_hp", "sp", "mp", "rest_points",
                                                        "grit", "conditions", "hp_bonus", "sp_bonus", "mp_bonus", "pd_bonus", "ad_bonus", "speed_bonus", "pdr", "edr", "mdr", "subclass"};
const std::set<std::string, std::less<>> kGmKeys = {"ancestries", "class"};
const std::set<std::string, std::less<>> kMergedObjects = {"attributes", "coins", "skills", "trades", "languages"};

bool isInt(const json& v, long long lo, long long hi) {
    if (!v.is_number()) return false;
    const double d = v.get<double>();
    return d == std::floor(d) && d >= static_cast<double>(lo) && d <= static_cast<double>(hi);
}
bool isText(const json& v, size_t max) { return v.is_string() && v.get_ref<const std::string&>().size() <= max; }
bool isRef(const json& v) {
    return v.is_object() && v.contains("name") && isText(v["name"], 80) && !v["name"].get_ref<const std::string&>().empty() &&
           (!v.contains("key") || isText(v["key"], 120));
}

std::string refs(const std::string& key, const json& v, size_t most) {
    if (!v.is_array() || v.size() > most) return key + " must be a list of at most " + std::to_string(most);
    for (const json& r : v)
        if (!isRef(r)) return key + " has an entry without a name";
    return {};
}

std::string levels(const std::string& key, const json& v, int most) {
    if (!v.is_object() || v.size() > 200) return key + " must be names with their mastery";
    for (auto it = v.begin(); it != v.end(); ++it)
        if (it.key().empty() || it.key().size() > 60 || !isInt(it.value(), 0, most)) return key + " has a bad value for " + it.key();
    return {};
}

std::string validateKey(const std::string& key, const json& v) {
    if (key == "level") return isInt(v, 1, kMaxLevel) ? "" : "level must be 1 to " + std::to_string(kMaxLevel);
    if (key == "hp" || key == "temp_hp" || key == "sp" || key == "mp" || key == "rest_points" || key == "grit")
        return isInt(v, -99, 999) ? "" : key + " must be a whole number";
    if (key == "hp_bonus" || key == "sp_bonus" || key == "mp_bonus" || key == "pd_bonus" || key == "ad_bonus" || key == "speed_bonus" || key == "pdr" || key == "edr" || key == "mdr")
        return isInt(v, -99, 99) ? "" : key + " must be a whole number";
    if (key == "attributes") {
        if (!v.is_object()) return "attributes must be an object";
        for (auto it = v.begin(); it != v.end(); ++it)
            if (std::ranges::none_of(kAttributes, [&](const char* a) { return it.key() == a; }) || !isInt(it.value(), -5, 10))
                return "attributes has a bad value for " + it.key();
        return {};
    }
    if (key == "skills" || key == "trades") return levels(key, v, 5);
    if (key == "languages") return levels(key, v, 2);
    if (key == "ancestries") return refs(key, v, 2);
    if (key == "maneuvers" || key == "spells" || key == "talents" || key == "weapons") return refs(key, v, 100);
    if (key == "traits") {
        if (const std::string e = refs(key, v, 60); !e.empty()) return e;
        for (const json& t : v)
            if ((t.contains("cost") && !isInt(t["cost"], -5, 10)) || (t.contains("choice") && !isText(t["choice"], 60))) return "traits has a bad entry";
        return {};
    }
    if (key == "class") return isRef(v) ? "" : "class must be a card with a name";
    if (key == "armor" || key == "shield") return v.is_null() || isRef(v) ? "" : key + " must be a card with a name";
    if (key == "subclass") return isText(v, 80) ? "" : "subclass must be text";
    if (key == "inventory") {
        if (!v.is_array() || v.size() > 100) return "inventory must be a list of at most 100";
        for (const json& it : v)
            if (!it.is_object() || !it.contains("name") || !isText(it["name"], 80) || (it.contains("count") && !isInt(it["count"], 1, 9999)) ||
                (it.contains("note") && !isText(it["note"], 200)))
                return "inventory has a bad item";
        return {};
    }
    if (key == "coins") {
        if (!v.is_object()) return "coins must be an object";
        for (auto it = v.begin(); it != v.end(); ++it)
            if ((it.key() != "platinum" && it.key() != "gold" && it.key() != "silver" && it.key() != "copper") || !isInt(it.value(), 0, 999999))
                return "coins has a bad value for " + it.key();
        return {};
    }
    if (key == "conditions") {
        if (!v.is_object() || v.size() > 40) return "conditions must be names with their stacks";
        for (auto it = v.begin(); it != v.end(); ++it)
            if (it.key().empty() || it.key().size() > 60 || !isInt(it.value(), 0, 20)) return "conditions has a bad value for " + it.key();
        return {};
    }
    return "unknown field " + key;
}

std::string labelOf(const std::string& key) {
    static const std::map<std::string, std::string, std::less<>> labels = {
        {"hp", "HP"}, {"temp_hp", "temporary HP"}, {"sp", "SP"}, {"mp", "MP"}, {"rest_points", "Rest Points"}, {"grit", "Grit Points"},
        {"hp_bonus", "max HP bonus"}, {"sp_bonus", "max SP bonus"}, {"mp_bonus", "max MP bonus"}, {"pd_bonus", "PD bonus"}, {"ad_bonus", "AD bonus"}, {"speed_bonus", "Speed bonus"}, {"pdr", "PDR"},
        {"edr", "EDR"}, {"mdr", "MDR"}, {"level", "level"}, {"armor", "armor"}, {"shield", "shield"}, {"class", "class"}, {"subclass", "subclass"}};
    const auto it = labels.find(key);
    return it == labels.end() ? key : it->second;
}

std::string text(const json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_null()) return "none";
    if (v.is_object() && v.contains("name") && v["name"].is_string()) return v["name"].get<std::string>();
    return v.dump();
}

// a change in words: "HP 10 → 7", "+Fire Bolt", "Athletics Novice → Adept"
std::string describeKey(const std::string& key, const json& before, const json& after) {
    if (key == "skills" || key == "trades" || key == "languages" || key == "attributes" || key == "conditions" || key == "coins") {
        std::string out;
        const json b = before.is_object() ? before : json::object(), a = after.is_object() ? after : json::object();
        std::set<std::string> names;
        for (auto it = b.begin(); it != b.end(); ++it) names.insert(it.key());
        for (auto it = a.begin(); it != a.end(); ++it) names.insert(it.key());
        for (const std::string& n : names) {
            const int x = b.contains(n) && b[n].is_number() ? b[n].get<int>() : 0, y = a.contains(n) && a[n].is_number() ? a[n].get<int>() : 0;
            if (x == y) continue;
            if (!out.empty()) out += ", ";
            if (key == "skills" || key == "trades") out += n + " " + masteryName(x) + " → " + masteryName(y);
            else if (key == "conditions") out += (y == 0 ? "-" : "+") + n + (y > 1 ? " " + std::to_string(y) : "");
            else out += n + " " + std::to_string(x) + " → " + std::to_string(y);
        }
        return out;
    }
    if (key == "maneuvers" || key == "spells" || key == "talents" || key == "weapons" || key == "traits" || key == "ancestries" || key == "inventory") {
        std::map<std::string, int> count;
        if (before.is_array())
            for (const json& r : before) --count[text(r)];
        if (after.is_array())
            for (const json& r : after) ++count[text(r)];
        std::string out;
        for (const auto& [name, n] : count)
            if (n != 0) out += (out.empty() ? "" : ", ") + std::string(n > 0 ? "+" : "-") + name;
        return out;
    }
    return labelOf(key) + " " + text(before) + " → " + text(after);
}

int intOf(const json& doc, const char* key, int fallback = 0) {
    const json* v = jsonFind(doc, key);
    return v && v->is_number() ? static_cast<int>(v->get<double>()) : fallback;
}

// the mastery levels a trait gives for free ("Skill Expertise": the chosen skill's level and limit both +1)
std::map<std::string, int> expertise(const json& doc, const char* what) {
    std::map<std::string, int> out;
    if (const json* traits = jsonFind(doc, "traits"); traits && traits->is_array())
        for (const json& t : *traits)
            if (jsonStr(t, "expertise") == what && !jsonStr(t, "choice").empty()) ++out[jsonStr(t, "choice")];
    return out;
}

// how many points a list of masteries uses, the free levels taken off
int spent(const json& doc, const char* key, const std::map<std::string, int>& free, const char* skip = nullptr) {
    int n = 0;
    if (const json* m = jsonFind(doc, key); m && m->is_object())
        for (auto it = m->begin(); it != m->end(); ++it) {
            if (skip && it.key() == skip) continue;
            const int level = it.value().is_number() ? it.value().get<int>() : 0;
            const auto f = free.find(it.key());
            n += std::max(0, level - (f == free.end() ? 0 : std::min(level, f->second)));
        }
    return n;
}

// talents that give points ("Skill Increase": 4 Skill Points; "Ancestry Increase": 4 Ancestry Points)
int talentPoints(const json& doc, const char* talent, int each) {
    int n = 0;
    if (const json* t = jsonFind(doc, "talents"); t && t->is_array())
        for (const json& r : *t) n += jsonStr(r, "name") == talent ? each : 0;
    return n;
}

std::vector<sheet::Issue> issuesOf(const json& doc, const sheet::AttributeName& attributeName) {
    std::vector<sheet::Issue> out;
    const int level = std::clamp(intOf(doc, "level", 1), 1, kMaxLevel);
    const int limit = attributeLimit(level);
    const json* attrs = jsonFind(doc, "attributes");
    const auto attr = [&](const char* id) { return attrs && attrs->is_object() ? intOf(*attrs, id) : 0; };
    for (const char* id : kAttributes) {
        const int v = attr(id);
        const std::string name = attributeName ? attributeName(id) : std::string(id);
        if (v > limit) out.push_back({std::string("attr:") + id, name + " is above the Attribute Limit (" + std::to_string(limit) + ")", std::to_string(v)});
        else if (v < -2) out.push_back({std::string("attr:") + id, name + " is below -2", std::to_string(v)});
    }
    // masteries: no higher than the level allows, unless a trait raises that one's limit
    for (const char* key : {"skills", "trades"}) {
        const auto free = expertise(doc, key == std::string("skills") ? "skill" : "trade");
        if (const json* m = jsonFind(doc, key); m && m->is_object())
            for (auto it = m->begin(); it != m->end(); ++it) {
                const auto f = free.find(it.key());
                const int cap = masteryLimit(level) + (f == free.end() ? 0 : 1);
                const int v = it.value().is_number() ? it.value().get<int>() : 0;
                if (v > cap)
                    out.push_back({std::string(key == std::string("skills") ? "skill:" : "trade:") + it.key(),
                                   it.key() + " is above the Mastery Limit (" + masteryName(cap) + ")", std::to_string(v)});
            }
    }
    const Points p = pointsOf(doc);
    if (p.skillsWithConversions > p.skills)
        out.push_back({"points:skills", "More Skill, Trade and Language Points are spent than the character has (" + std::to_string(p.skills) + " Skill Points)",
                       std::to_string(p.skillsWithConversions)});
    if (p.ancestrySpent > p.ancestry)
        out.push_back({"points:ancestry", "The traits cost more Ancestry Points than the character has (" + std::to_string(p.ancestry) + ")", std::to_string(p.ancestrySpent)});
    if (const json* a = jsonFind(doc, "ancestries"); a && a->is_array() && a->size() > 2)
        out.push_back({"ancestries", "A character has 1 or 2 Ancestries", std::to_string(a->size())});
    return out;
}

}  // namespace

namespace dc20 {

Points pointsOf(const json& doc) {
    Points p;
    const int level = std::clamp(intOf(doc, "level", 1), 1, kMaxLevel);
    const json* attrs = jsonFind(doc, "attributes");
    p.skills = skillPoints(level) + (attrs ? intOf(*attrs, "intelligence") : 0) + talentPoints(doc, "Skill Increase", 4);
    p.trades = tradePoints(level);
    p.languages = languagePoints(level);
    p.languagesSpent = spent(doc, "languages", {}, "Common");
    p.tradesSpent = spent(doc, "trades", expertise(doc, "trade"));
    p.skillsSpent = spent(doc, "skills", expertise(doc, "skill"));
    const int trades = p.tradesSpent + (std::max(0, p.languagesSpent - p.languages) + 1) / 2;
    p.skillsWithConversions = p.skillsSpent + (std::max(0, trades - p.trades) + 1) / 2;
    if (const json* t = jsonFind(doc, "traits"); t && t->is_array())
        for (const json& r : *t) p.ancestrySpent += intOf(r, "cost");
    p.ancestry = ancestryPoints(level) + talentPoints(doc, "Ancestry Increase", 4);
    return p;
}

}  // namespace dc20

namespace {

class Dc20Ruleset final : public Ruleset {
public:
    std::string_view id() const override { return "dc20"; }
    bool playerMayEdit(std::string_view key) const override { return kPlayerKeys.contains(key); }
    bool gmMayEdit(std::string_view key) const override { return kGmKeys.contains(key); }
    std::string validate(const std::string& key, const json& value) const override { return validateKey(key, value); }
    bool mergedObject(std::string_view key) const override { return kMergedObjects.contains(key); }
    std::string describe(const std::string& key, const json& before, const json& after) const override { return describeKey(key, before, after); }
    json blankSheet() const override {
        return {{"format", 1},
                {"level", 1},
                {"ancestries", json::array()},
                {"traits", json::array()},
                {"class", nullptr},
                {"subclass", ""},
                {"attributes", {{"might", 0}, {"agility", 0}, {"charisma", 0}, {"intelligence", 0}}},
                {"skills", json::object()},
                {"trades", json::object()},
                {"languages", {{"Common", 2}}},
                {"maneuvers", json::array()},
                {"spells", json::array()},
                {"talents", json::array()},
                {"weapons", json::array()},
                {"armor", nullptr},
                {"shield", nullptr},
                {"inventory", json::array()},
                {"coins", {{"platinum", 0}, {"gold", 0}, {"silver", 0}, {"copper", 0}}},
                {"hp", 0},
                {"temp_hp", 0},
                {"hp_bonus", 0},
                {"sp_bonus", 0},
                {"mp_bonus", 0},
                {"pd_bonus", 0},
                {"ad_bonus", 0},
                {"speed_bonus", 0},
                {"sp", 0},
                {"mp", 0},
                {"rest_points", 0},
                {"grit", 0},
                {"conditions", json::object()}};
    }
    std::vector<sheet::Issue> issues(const json& doc, const sheet::AttributeName& attributeName) const override { return issuesOf(doc, attributeName); }
};

}  // namespace

const Ruleset& dc20Ruleset() {
    static const Dc20Ruleset rules;
    return rules;
}

}  // namespace gm
