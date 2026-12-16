#include "systems/dc20/sheet.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include "systems/dc20/rules.h"

namespace gm::dc20 {
namespace {

int intOf(const json& doc, const char* key, int fallback = 0) {
    const json* v = jsonFind(doc, key);
    return v && v->is_number() ? static_cast<int>(v->get<double>()) : fallback;
}

// "+2", "-1", "1" -> the number; anything else ("Half", "", "DisADV") -> 0
int numberIn(const std::string& s) {
    size_t i = 0;
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    if (i < s.size() && (s[i] == '+' || s[i] == '-' || std::isdigit(static_cast<unsigned char>(s[i])))) return std::atoi(s.c_str() + i + (s[i] == '+' ? 1 : 0));
    return 0;
}

std::string field(const Entry* e, const char* label) {
    if (e)
        for (const Field& f : e->fields)
            if (f.label == label) return f.value;
    return {};
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

}  // namespace

int Numbers::attribute(const std::string& id) const {
    if (id == "might") return might;
    if (id == "agility") return agility;
    if (id == "charisma") return charisma;
    if (id == "intelligence") return intelligence;
    if (id == "prime") return prime;
    return 0;
}

const Entry* cardOf(const ContentStore& content, const char* category, const json& ref) {
    if (!ref.is_object()) return nullptr;
    if (const std::string key = jsonStr(ref, "key"); !key.empty())
        if (const Entry* e = content.resolveCard(key)) return e;
    Kind k;
    if (!kindFromKey(category, k)) return nullptr;
    return content.findByName(k, jsonStr(ref, "name"));
}

int classColumn(const ContentStore& content, const Entry* cls, const std::string& column, int level) {
    if (!cls) return 0;
    const DataTable* t = content.tableByName(cls->prop("table"));
    if (!t) return 0;
    const auto col = std::ranges::find_if(t->columns, [&](const std::string& c) { return lower(c) == lower(column); });
    if (col == t->columns.end()) return 0;
    const size_t at = static_cast<size_t>(col - t->columns.begin());
    int sum = 0;
    for (const TableRow& r : t->rows) {
        if (r.cells.empty() || r.cells.size() <= at) continue;
        const int rowLevel = std::atoi(r.cells[0].c_str());
        if (rowLevel >= 1 && rowLevel <= level) sum += numberIn(r.cells[at]);
    }
    return sum;
}

Numbers numbersOf(const json& doc, const ContentStore& content) {
    Numbers n;
    n.level = std::clamp(intOf(doc, "level", 1), 1, kMaxLevel);
    n.combatMastery = combatMastery(n.level);
    if (const json* a = jsonFind(doc, "attributes"); a && a->is_object()) {
        n.might = intOf(*a, "might");
        n.agility = intOf(*a, "agility");
        n.charisma = intOf(*a, "charisma");
        n.intelligence = intOf(*a, "intelligence");
    }
    n.prime = std::max({n.might, n.agility, n.charisma, n.intelligence});
    for (const char* id : kAttributes)
        if (n.attribute(id) == n.prime) n.primeAttributes.push_back(id);

    // the traits: HP, Speed, Death's Door
    int traitHp = 0, traitSpeed = 0, traitDeath = 0;
    if (const json* t = jsonFind(doc, "traits"); t && t->is_array())
        for (const json& r : *t) {
            traitHp += intOf(r, "hp");
            traitSpeed += intOf(r, "speed");
            traitDeath += intOf(r, "death_threshold");
        }

    // the class: its table up to the level
    const json* clsRef = jsonFind(doc, "class");
    const Entry* cls = clsRef ? cardOf(content, "class", *clsRef) : nullptr;
    int classHp = classColumn(content, cls, "Health Points", n.level);
    if (cls) {
        const std::string bonus = cls->prop("hp_bonus");              // "+1 bonus Max HP every Level" (martials), "every other Level"
        classHp += bonus == "every" ? n.level : bonus == "odd" ? (n.level + 1) / 2 : 0;
        n.classKind = cls->prop("kind");
        n.combatTraining = cls->prop("combat_training");
    }
    n.hpMax = classHp + n.might + traitHp + intOf(doc, "hp_bonus");
    n.spMax = classColumn(content, cls, "Stamina Points", n.level) + intOf(doc, "sp_bonus");
    n.mpMax = classColumn(content, cls, "Mana Points", n.level) + intOf(doc, "mp_bonus");
    n.maneuversKnown = classColumn(content, cls, "Maneuvers Known", n.level);
    n.spellsKnown = classColumn(content, cls, "Spells Known", n.level);
    n.cantripsKnown = classColumn(content, cls, "Cantrips Known", n.level);
    n.restMax = std::max(0, n.hpMax);
    n.gritMax = std::max(0, 2 + n.charisma);

    // what is worn: armor and shield add to the Defenses, may give damage reduction, slow down, and hinder Agility
    int wornPd = 0, wornAd = 0, wornSpeed = 0;
    for (const char* slot : {"armor", "shield"}) {
        const json* ref = jsonFind(doc, slot);
        const Entry* e = ref ? cardOf(content, slot, *ref) : nullptr;
        if (!e) continue;
        wornPd += numberIn(field(e, "PD"));
        wornAd += numberIn(field(e, "AD"));
        wornSpeed += numberIn(field(e, "Speed"));
        n.pdr = n.pdr || !field(e, "PDR").empty();
        n.edr = n.edr || !field(e, "EDR").empty();
        n.agilityDisadvantage = n.agilityDisadvantage || lower(field(e, "Agility Checks")).find("disadv") != std::string::npos;
    }
    n.pdr = n.pdr || intOf(doc, "pdr") > 0;
    n.edr = n.edr || intOf(doc, "edr") > 0;
    n.mdr = intOf(doc, "mdr") > 0;
    n.pd = 8 + n.combatMastery + n.agility + n.intelligence + wornPd + intOf(doc, "pd_bonus");
    n.ad = 8 + n.combatMastery + n.might + n.charisma + wornAd + intOf(doc, "ad_bonus");

    n.attack = n.combatMastery + n.prime;
    n.saveDc = 10 + n.combatMastery + n.prime;
    n.initiative = n.combatMastery + n.agility;
    n.deathThreshold = -(n.prime + n.combatMastery) - traitDeath;
    n.speed = std::max(0, 5 + traitSpeed + wornSpeed + intOf(doc, "speed_bonus"));
    n.jump = std::max(1, n.agility);
    return n;
}

}  // namespace gm::dc20
