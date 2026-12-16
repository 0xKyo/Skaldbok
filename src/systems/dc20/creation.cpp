#include "systems/dc20/creation.h"

#include <algorithm>
#include <map>
#include <set>

#include "systems/dc20/rules.h"
#include "systems/dc20/sheet.h"

namespace gm::dc20 {
namespace {

const std::vector<Entry>& all(const ContentStore& content, const char* category) {
    static const std::vector<Entry> none;
    Kind k;
    return kindFromKey(category, k) && kindActive(k) ? content.entries(k) : none;
}

const Entry* byKey(const ContentStore& content, const char* category, const std::string& keyOrName) {
    if (keyOrName.empty()) return nullptr;
    if (const Entry* e = content.resolveCard(keyOrName)) {
        Kind k;
        if (kindFromKey(category, k) && e->kind == k) return e;
    }
    Kind k;
    return kindFromKey(category, k) && kindActive(k) ? content.findByName(k, keyOrName) : nullptr;
}

int propInt(const Entry& e, const char* name) {
    const std::string v = e.prop(name);
    return v.empty() ? 0 : std::atoi(v.c_str());
}

std::string fieldOf(const Entry& e, const char* label) {
    for (const Field& f : e.fields)
        if (f.label == label) return f.value;
    return {};
}

json fieldsOf(const Entry& e) {
    json out = json::array();
    for (const Field& f : e.fields) out.push_back({{"label", f.label}, {"value", f.value}});
    return out;
}

json card(const Entry& e) { return {{"name", e.title}, {"key", e.key}, {"subtitle", e.subtitle}}; }

json ref(const Entry& e) { return {{"name", e.canon.empty() ? e.title : e.canon}, {"key", e.key}}; }

// what a trait asks the player to choose: an attribute, a skill, a trade, or nothing
std::string choiceOf(const Entry& t) {
    if (t.prop("attribute") == "choice") return "attribute";
    if (!t.prop("expertise").empty()) return t.prop("expertise");
    return {};
}

std::vector<std::string> splitList(const std::string& s) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= s.size()) {
        size_t end = s.find(',', start);
        if (end == std::string::npos) end = s.size();
        std::string part = s.substr(start, end - start);
        while (!part.empty() && part.front() == ' ') part.erase(part.begin());
        while (!part.empty() && part.back() == ' ') part.pop_back();
        if (!part.empty()) out.push_back(part);
        start = end + 1;
    }
    return out;
}

bool isAttribute(const std::string& id) {
    return std::ranges::any_of(kAttributes, [&](const char* a) { return id == a; });
}

int intOf(const json& o, const char* key, int fallback = 0) {
    const json* v = jsonFind(o, key);
    return v && v->is_number() ? static_cast<int>(v->get<double>()) : fallback;
}

std::vector<std::string> strings(const json& choices, const char* key) {
    std::vector<std::string> out;
    if (const json* l = jsonFind(choices, key); l && l->is_array())
        for (const json& x : *l)
            if (x.is_string() && !x.get<std::string>().empty()) out.push_back(x.get<std::string>());
    return out;
}

}  // namespace

// ------------------------------------------------------------------------------------------------ the catalog
json creationCatalog(const ContentStore& content) {
    json ancestries = json::array();
    for (const Entry& a : all(content, "ancestry")) {
        json traits = json::array();
        for (const Entry& t : all(content, "trait")) {
            if (t.prop("ancestry") != a.canon && t.prop("ancestry") != a.title) continue;
            json c = card(t);
            c["cost"] = propInt(t, "cost");
            c["type"] = t.prop("type");
            c["description"] = t.body;
            c["choice"] = choiceOf(t);
            c["attribute"] = t.prop("attribute");             // the attribute it changes ("choice": the player's), and by how much
            c["change"] = propInt(t, "attribute_change");
            traits.push_back(c);
        }
        json c = card(a);
        c["traits"] = traits;
        ancestries.push_back(c);
    }
    json classes = json::array();
    for (const Entry& cl : all(content, "class")) {
        json features = json::array();
        for (const Entry& f : all(content, "feature"))
            if (f.prop("class") == cl.canon && f.prop("level") == "1" && f.prop("subclass").empty()) {
                json c = card(f);
                c["description"] = f.body;
                features.push_back(c);
            }
        json c = card(cl);
        c["kind"] = cl.prop("kind");
        c["hp"] = propInt(cl, "hp") + (cl.prop("hp_bonus").empty() ? 0 : 1);
        c["sp"] = propInt(cl, "sp");
        c["mp"] = propInt(cl, "mp");
        c["maneuversKnown"] = propInt(cl, "maneuvers_known");
        c["spellsKnown"] = propInt(cl, "spells_known");
        c["combatTraining"] = cl.prop("combat_training");
        c["spellList"] = {{"sources", cl.list("spell_sources")}, {"schools", cl.list("spell_schools")}, {"tags", cl.list("spell_tags")},
                          {"choice", cl.prop("spell_choice")}};
        c["features"] = features;
        classes.push_back(c);
    }
    json skills = json::array(), trades = json::array(), languages = json::array();
    for (const Entry& s : all(content, "skill")) skills.push_back({{"name", s.title}, {"key", s.key}, {"attribute", s.prop("attribute")}, {"description", s.body}});
    for (const Entry& t : all(content, "trade")) trades.push_back({{"name", t.title}, {"key", t.key}, {"category", t.prop("category")}});
    for (const Entry& l : all(content, "language")) languages.push_back({{"name", l.title}, {"key", l.key}, {"group", l.prop("group")}});
    json maneuvers = json::array(), spells = json::array();
    for (const Entry& m : all(content, "maneuver")) {
        json c = card(m);
        c["type"] = m.prop("type");
        c["fields"] = fieldsOf(m);
        maneuvers.push_back(c);
    }
    for (const Entry& s : all(content, "spell")) {
        json c = card(s);
        c["school"] = s.prop("school");
        c["sources"] = s.list("sources");
        c["tags"] = splitList(fieldOf(s, "Tags"));
        c["fields"] = fieldsOf(s);
        spells.push_back(c);
    }
    const auto gear = [&](const char* category) {
        json out = json::array();
        for (const Entry& e : all(content, category)) {
            json c = card(e);
            c["fields"] = fieldsOf(e);
            out.push_back(c);
        }
        return out;
    };
    json attributes = json::array();
    for (const char* a : kAttributes) {
        std::string name = a;
        name[0] = static_cast<char>(name[0] - 'a' + 'A');
        attributes.push_back({{"id", a}, {"name", name}});
    }
    return {{"attributes", attributes},
            {"ancestries", ancestries},
            {"classes", classes},
            {"skills", skills},
            {"trades", trades},
            {"languages", languages},
            {"maneuvers", maneuvers},
            {"spells", spells},
            {"weapons", gear("weapon")},
            {"focuses", gear("focus")},
            {"armor", gear("armor")},
            {"shields", gear("shield")},
            {"points", {{"skills", skillPoints(1)}, {"trades", tradePoints(1)}, {"languages", languagePoints(1)}, {"ancestry", ancestryPoints(1)}}},
            {"limits", {{"attribute", attributeLimit(1)}, {"mastery", masteryLimit(1)}}}};
}

// ------------------------------------------------------------------------------------------------ the sheet the choices make
std::vector<std::string> buildSheet(const json& choices, const ContentStore& content, json& doc) {
    std::vector<std::string> problems;
    doc = dc20Ruleset().blankSheet();
    for (const char* key : {"name", "player", "appearance", "notes"})
        if (const std::string v = jsonStr(choices, key); !v.empty()) doc[key] = v.substr(0, key == std::string("notes") ? 4000 : 200);
    if (jsonStr(choices, "name").empty()) problems.push_back("Give the character a name.");

    // Step 1: attributes, by the method chosen
    const json* chosen = jsonFind(choices, "attributes");
    std::map<std::string, int> attr;
    for (const char* a : kAttributes) attr[a] = chosen && chosen->is_object() ? intOf(*chosen, a) : 0;
    const std::string method = jsonStr(choices, "method");
    int sum = 0;
    std::vector<int> values;
    for (const auto& [id, v] : attr) {
        sum += v;
        values.push_back(v);
        if (v < -2 || v > attributeLimit(1)) problems.push_back("Attributes go from -2 to " + std::to_string(attributeLimit(1)) + " at level 1.");
    }
    if (method == "array" || method == "pointbuy" || method.empty()) {
        // the array 3, 1, 0, -2 and 2 points, or -2 each and 12 points: both add up to 4
        bool fits = sum == 4;
        if (method == "array" || method.empty()) {
            std::ranges::sort(values, std::greater<>());
            const int base[4] = {3, 1, 0, -2};
            for (int i = 0; i < 4; ++i) fits = fits && values[static_cast<size_t>(i)] >= base[i];
        }
        if (!fits) problems.push_back(method == "pointbuy" ? "Point Buy: every Attribute starts at -2 and gets 12 points." : "Standard Array: assign 3, 1, 0 and -2, then add 2 points.");
    } else if (method != "roll") {
        problems.push_back("Choose how the Attributes are made: Standard Array, Point Buy or Roll.");
    }

    // Step 8: ancestries and their traits
    std::vector<const Entry*> ancestries;
    for (const std::string& k : strings(choices, "ancestries"))
        if (const Entry* a = byKey(content, "ancestry", k); a && std::ranges::find(ancestries, a) == ancestries.end()) ancestries.push_back(a);
    if (ancestries.empty()) problems.push_back("Choose an Ancestry.");
    if (ancestries.size() > 2) problems.push_back("A character has 1 or 2 Ancestries.");
    for (const Entry* a : ancestries) doc["ancestries"].push_back(ref(*a));
    std::map<std::string, int> freeSkills, freeTrades;
    if (const json* traits = jsonFind(choices, "traits"); traits && traits->is_array())
        for (const json& t : *traits) {
            const Entry* e = byKey(content, "trait", t.is_string() ? t.get<std::string>() : jsonStr(t, "key"));
            if (!e) continue;
            if (std::ranges::none_of(ancestries, [&](const Entry* a) { return e->prop("ancestry") == a->canon || e->prop("ancestry") == a->title; })) {
                problems.push_back("The trait " + e->canon + " is of an Ancestry the character does not have.");
                continue;
            }
            json taken = ref(*e);
            taken["ancestry"] = e->prop("ancestry");
            taken["cost"] = propInt(*e, "cost");
            for (const char* n : {"hp", "speed", "death_threshold", "attribute_change"})
                if (!e->prop(n).empty()) taken[n] = propInt(*e, n);
            for (const char* n : {"attribute", "expertise"})
                if (!e->prop(n).empty()) taken[n] = e->prop(n);
            const std::string need = choiceOf(*e), choice = t.is_object() ? jsonStr(t, "choice") : std::string();
            if (!need.empty()) {
                const bool ok = need == "attribute" ? isAttribute(choice) : need == "skill" ? byKey(content, "skill", choice) != nullptr : byKey(content, "trade", choice) != nullptr;
                if (!ok) {
                    problems.push_back("The trait " + e->canon + " asks to choose " + (need == "attribute" ? "an Attribute" : "a " + need) + ".");
                    continue;
                }
                taken["choice"] = choice;
                if (need == "skill") ++freeSkills[choice];
                if (need == "trade") ++freeTrades[choice];
            }
            // an attribute the trait changes
            const std::string target = e->prop("attribute") == "choice" ? choice : e->prop("attribute");
            if (isAttribute(target)) attr[target] += propInt(*e, "attribute_change");
            doc["traits"].push_back(taken);
        }
    for (const auto& [id, v] : attr) {
        doc["attributes"][id] = v;
        if (v > attributeLimit(1)) problems.push_back("A trait cannot raise an Attribute above " + std::to_string(attributeLimit(1)) + ".");
        if (v < -2) problems.push_back("A trait cannot lower an Attribute below -2.");
    }

    // Step 9: the class
    const Entry* cls = byKey(content, "class", jsonStr(choices, "class"));
    if (cls) doc["class"] = ref(*cls);
    else problems.push_back("Choose a Class.");

    // Step 3: skills, trades and languages (the free levels of the traits added)
    const auto masteries = [&](const char* key, const char* category, const std::map<std::string, int>& free, int most) {
        json out = json::object();
        if (const json* m = jsonFind(choices, key); m && m->is_object())
            for (auto it = m->begin(); it != m->end(); ++it) {
                const int v = it.value().is_number() ? it.value().get<int>() : 0;
                if (v <= 0) continue;
                const Entry* e = byKey(content, category, it.key());
                if (!e) continue;
                out[e->canon] = std::min(v, most);
            }
        for (const auto& [name, n] : free) {
            const Entry* e = byKey(content, category, name);
            if (e) out[e->canon] = jsonInt(out, e->canon.c_str(), 0) + n;
        }
        return out;
    };
    doc["skills"] = masteries("skills", "skill", freeSkills, 5);
    doc["trades"] = masteries("trades", "trade", freeTrades, 5);
    json languages = masteries("languages", "language", {}, 2);
    languages["Common"] = 2;
    doc["languages"] = languages;

    // maneuvers and spells: as many as the class knows
    const auto picks = [&](const char* key, const char* category) {
        json out = json::array();
        std::set<std::string> seen;
        for (const std::string& k : strings(choices, key))
            if (const Entry* e = byKey(content, category, k); e && seen.insert(e->key).second) out.push_back(ref(*e));
        return out;
    };
    doc["maneuvers"] = picks("maneuvers", "maneuver");
    doc["spells"] = picks("spells", "spell");

    // Step 10: weapons and armor (a spell focus is held like a weapon)
    json weapons = json::array();
    for (const std::string& k : strings(choices, "weapons")) {
        const Entry* e = byKey(content, "weapon", k);
        if (!e) e = byKey(content, "focus", k);
        if (e) weapons.push_back(ref(*e));
    }
    doc["weapons"] = weapons;
    if (const Entry* a = byKey(content, "armor", jsonStr(choices, "armor"))) doc["armor"] = ref(*a);
    if (const Entry* s = byKey(content, "shield", jsonStr(choices, "shield"))) doc["shield"] = ref(*s);

    // what the book does not allow: the points, the limits, how many maneuvers and spells
    const Numbers n = numbersOf(doc, content);
    if (static_cast<int>(doc["maneuvers"].size()) > n.maneuversKnown)
        problems.push_back("The " + (cls ? cls->canon : std::string("class")) + " knows " + std::to_string(n.maneuversKnown) + " Maneuvers at level 1.");
    if (static_cast<int>(doc["spells"].size()) > n.spellsKnown)
        problems.push_back("The " + (cls ? cls->canon : std::string("class")) + " knows " + std::to_string(n.spellsKnown) + " Spells at level 1.");
    for (const sheet::Issue& i : dc20Ruleset().issues(doc, nullptr))
        if (!i.key.starts_with("attr:")) problems.push_back(i.message + ".");

    // what is left at the start: everything
    doc["hp"] = n.hpMax;
    doc["sp"] = n.spMax;
    doc["mp"] = n.mpMax;
    doc["rest_points"] = n.restMax;
    doc["grit"] = n.gritMax;
    std::vector<std::string> unique;
    for (const std::string& p : problems)
        if (std::ranges::find(unique, p) == unique.end()) unique.push_back(p);
    return unique;
}

// ------------------------------------------------------------------------------------------------ at random
namespace {

template <class T>
const T& pick(const std::vector<T>& from, Dice& dice) {
    return from[static_cast<size_t>(dice.roll(static_cast<int>(from.size())) - 1)];
}

template <class T>
void shuffle(std::vector<T>& v, Dice& dice) {
    for (size_t i = v.size(); i > 1; --i) std::swap(v[i - 1], v[static_cast<size_t>(dice.roll(static_cast<int>(i)) - 1)]);
}

bool spellFits(const Entry& s, const Entry& cls, const std::vector<std::string>& chosen) {
    const auto& sources = cls.list("spell_sources");
    const auto& schools = cls.list("spell_schools");
    const auto& tags = cls.list("spell_tags");
    const std::string choice = cls.prop("spell_choice");
    const std::vector<std::string> spellTags = splitList(fieldOf(s, "Tags"));
    const auto& spellSources = s.list("sources");
    const auto has = [](const std::vector<std::string>& in, const std::string& x) { return std::ranges::find(in, x) != in.end(); };
    if (std::ranges::any_of(sources, [&](const std::string& x) { return has(spellSources, x); })) return true;
    if (has(schools, s.prop("school"))) return true;
    if (std::ranges::any_of(tags, [&](const std::string& x) { return has(spellTags, x); })) return true;
    if (choice.starts_with("source")) return std::ranges::any_of(chosen, [&](const std::string& x) { return has(spellSources, x); });
    if (choice.starts_with("schools")) return has(chosen, s.prop("school"));
    return false;
}

}  // namespace

json randomChoices(const ContentStore& content, Dice& dice) {
    json c = {{"name", ""}, {"method", "array"}};
    std::vector<const Entry*> classes, ancestries;
    for (const Entry& e : all(content, "class")) classes.push_back(&e);
    for (const Entry& e : all(content, "ancestry")) ancestries.push_back(&e);
    if (classes.empty() || ancestries.empty()) return c;
    const Entry& cls = *pick(classes, dice);
    c["class"] = cls.key;

    // the Standard Array, the 3 where the class needs it (martial: Might or Agility; spellcaster: Intelligence or Charisma), +1 to the next two
    const std::string kind = cls.prop("kind");
    std::vector<std::string> order = kind == "martial" ? std::vector<std::string>{"might", "agility"}
                                     : kind == "hybrid" ? std::vector<std::string>{"might", "intelligence"}
                                                        : std::vector<std::string>{"intelligence", "charisma"};
    shuffle(order, dice);
    std::vector<std::string> rest;
    for (const char* a : kAttributes)
        if (std::ranges::find(order, a) == order.end()) rest.push_back(a);
    shuffle(rest, dice);
    const std::vector<std::string> ranked = {order[0], order[1], rest[0], rest[1]};
    std::map<std::string, int> attr = {{ranked[0], 3}, {ranked[1], 2}, {ranked[2], 1}, {ranked[3], -2}};

    // an ancestry, and its default traits that fit in the points (those that cost nothing or less are left to the player)
    const Entry& anc = *pick(ancestries, dice);
    c["ancestries"] = json::array({anc.key});
    std::vector<const Entry*> traits;
    for (const Entry& t : all(content, "trait"))
        if (t.prop("ancestry") == anc.canon && t.prop("type") == "Default" && propInt(t, "cost") > 0) traits.push_back(&t);
    shuffle(traits, dice);
    int points = ancestryPoints(1);
    json taken = json::array();
    std::vector<std::string> skillNames, tradeNames;
    for (const Entry& s : all(content, "skill")) skillNames.push_back(s.canon);
    for (const Entry& t : all(content, "trade")) tradeNames.push_back(t.canon);
    std::map<std::string, int> freeSkills, freeTrades;
    for (const Entry* t : traits) {
        const int cost = propInt(*t, "cost");
        if (cost > points) continue;
        json one = {{"key", t->key}};
        const std::string need = choiceOf(*t);
        if (need == "attribute") {
            std::string best;                         // raise one that is below the limit, lower one that is above -2
            for (const std::string& a : ranked)
                if ((propInt(*t, "attribute_change") > 0 && attr[a] < 3) || (propInt(*t, "attribute_change") < 0 && attr[a] > -2)) {
                    best = a;
                    break;
                }
            if (best.empty()) continue;
            one["choice"] = best;
            attr[best] += propInt(*t, "attribute_change");
        } else if (need == "skill" && !skillNames.empty()) {
            one["choice"] = pick(skillNames, dice);
            ++freeSkills[one["choice"].get<std::string>()];
        } else if (need == "trade" && !tradeNames.empty()) {
            one["choice"] = pick(tradeNames, dice);
            ++freeTrades[one["choice"].get<std::string>()];
        } else if (isAttribute(t->prop("attribute"))) {
            const int v = attr[t->prop("attribute")] + propInt(*t, "attribute_change");
            if (v < -2 || v > 3) continue;
            attr[t->prop("attribute")] = v;
        }
        points -= cost;
        taken.push_back(one);
    }
    c["traits"] = taken;
    // the attributes before the traits changed them
    json base = json::object();
    std::map<std::string, int> before = {{ranked[0], 3}, {ranked[1], 2}, {ranked[2], 1}, {ranked[3], -2}};
    for (const auto& [a, v] : before) base[a] = v;
    c["attributes"] = base;

    // Background: Novice in as many skills as the points allow, three trades, a language
    shuffle(skillNames, dice);
    json skills = json::object();
    const int skillBudget = skillPoints(1) + attr["intelligence"];
    for (int i = 0, used = 0; i < static_cast<int>(skillNames.size()) && used < skillBudget; ++i) {
        if (freeSkills.contains(skillNames[static_cast<size_t>(i)])) continue;
        skills[skillNames[static_cast<size_t>(i)]] = 1;
        ++used;
    }
    c["skills"] = skills;
    shuffle(tradeNames, dice);
    json trades = json::object();
    for (int i = 0, used = 0; i < static_cast<int>(tradeNames.size()) && used < tradePoints(1); ++i) {
        if (freeTrades.contains(tradeNames[static_cast<size_t>(i)])) continue;
        trades[tradeNames[static_cast<size_t>(i)]] = 1;
        ++used;
    }
    c["trades"] = trades;
    std::vector<std::string> langs;
    for (const Entry& l : all(content, "language"))
        if (l.canon != "Common" && l.prop("group") == "Mortal") langs.push_back(l.canon);
    c["languages"] = langs.empty() ? json::object() : json{{pick(langs, dice), 2}};

    // maneuvers and spells, as many as the class knows (spells from its list)
    std::vector<const Entry*> maneuvers, spells;
    for (const Entry& m : all(content, "maneuver")) maneuvers.push_back(&m);
    std::vector<std::string> chosen;                       // a list the class chooses: one source, or some schools
    const std::string choice = cls.prop("spell_choice");
    if (choice.starts_with("source")) chosen = {pick(std::vector<std::string>{"Arcane", "Divine", "Primal"}, dice)};
    if (choice.starts_with("schools")) {
        std::vector<std::string> schools = {"Astromancy", "Conjuration", "Divination", "Elemental", "Enchantment", "Invocation", "Nullification", "Transmutation"};
        shuffle(schools, dice);
        schools.resize(static_cast<size_t>(std::atoi(choice.substr(choice.find(':') + 1).c_str())));
        chosen = schools;
    }
    for (const Entry& s : all(content, "spell"))
        if (spellFits(s, cls, chosen)) spells.push_back(&s);
    shuffle(maneuvers, dice);
    shuffle(spells, dice);
    json mk = json::array(), sk = json::array();
    for (int i = 0; i < propInt(cls, "maneuvers_known") && i < static_cast<int>(maneuvers.size()); ++i) mk.push_back(maneuvers[static_cast<size_t>(i)]->key);
    for (int i = 0; i < propInt(cls, "spells_known") && i < static_cast<int>(spells.size()); ++i) sk.push_back(spells[static_cast<size_t>(i)]->key);
    c["maneuvers"] = mk;
    c["spells"] = sk;
    c["spellList"] = chosen;

    // equipment by the class's Combat Training
    const std::string training = cls.prop("combat_training");
    json weapons = json::array();
    if (training.find("Weapons") != std::string::npos) {
        std::vector<const Entry*> w;
        for (const Entry& e : all(content, "weapon")) w.push_back(&e);
        shuffle(w, dice);
        for (size_t i = 0; i < 2 && i < w.size(); ++i) weapons.push_back(w[i]->key);
    }
    if (training.find("Spell Focuses") != std::string::npos) {
        std::vector<const Entry*> f;
        for (const Entry& e : all(content, "focus")) f.push_back(&e);
        if (!f.empty()) weapons.push_back(pick(f, dice)->key);
    }
    c["weapons"] = weapons;
    const bool heavy = training.find("All Armor") != std::string::npos || training.find("Heavy Armor") != std::string::npos;
    std::vector<const Entry*> armor;
    for (const Entry& e : all(content, "armor"))
        if (heavy || e.subtitle.find("Light") != std::string::npos) armor.push_back(&e);
    c["armor"] = armor.empty() ? "" : pick(armor, dice)->key;
    std::vector<const Entry*> shields;
    const bool anyShield = training.find("All Shields") != std::string::npos;
    if (anyShield || training.find("Light Shields") != std::string::npos)
        for (const Entry& e : all(content, "shield"))
            if (anyShield || e.subtitle.find("Light") != std::string::npos) shields.push_back(&e);
    c["shield"] = shields.empty() || dice.roll(2) == 1 ? "" : pick(shields, dice)->key;
    return c;
}

}  // namespace gm::dc20
