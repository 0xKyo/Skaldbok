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

// What cards add to the sheet, by the labels of their fields: "Max HP" +1, "AD" +2, "PDR" (any value). "Unarmored AD" counts
// only while no armor is worn.
struct Bonuses {
    int hp = 0, sp = 0, mp = 0, pd = 0, ad = 0, speed = 0, jump = 0;
    bool pdr = false, edr = false, mdr = false, agilityDisadvantage = false;

    void add(const Entry* e, bool armored) {
        if (!e) return;
        for (const Field& f : e->fields) {
            std::string label = lower(f.label);
            if (label.starts_with("unarmored ")) {
                if (armored) continue;
                label.erase(0, 10);
            }
            if (label == "max hp") hp += numberIn(f.value);
            else if (label == "max sp") sp += numberIn(f.value);
            else if (label == "max mp") mp += numberIn(f.value);
            else if (label == "pd") pd += numberIn(f.value);
            else if (label == "ad") ad += numberIn(f.value);
            else if (label == "speed") speed += numberIn(f.value);
            else if (label == "jump") jump += numberIn(f.value);
            else if (label == "pdr") pdr = pdr || !f.value.empty();
            else if (label == "edr") edr = edr || !f.value.empty();
            else if (label == "mdr") mdr = mdr || !f.value.empty();
            else if (label == "agility checks") agilityDisadvantage = agilityDisadvantage || lower(f.value).find("disadv") != std::string::npos;
        }
    }
};

}  // namespace

bool featureHeld(const Entry& feature, const Entry& cls, int level, const std::string& subclass) {
    if (feature.prop("class") != cls.canon || std::atoi(feature.prop("level").c_str()) > level) return false;
    const std::string sub = feature.prop("subclass");
    return sub.empty() || sub == subclass;
}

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
    // what the character has and wears, and what each of those adds
    Bonuses b;
    const json* armorRef = jsonFind(doc, "armor");
    const bool armored = armorRef && armorRef->is_object();
    const auto addCards = [&](const char* list, const char* category) {
        if (const json* l = jsonFind(doc, list); l && l->is_array())
            for (const json& r : *l) b.add(cardOf(content, category, r), armored);
    };
    addCards("talents", "talent");
    addCards("traits", "trait");
    if (const json* l = jsonFind(doc, "weapons"); l && l->is_array())
        for (const json& r : *l) {
            const Entry* e = cardOf(content, "weapon", r);
            b.add(e ? e : cardOf(content, "focus", r), armored);
        }
    if (const json* l = jsonFind(doc, "inventory"); l && l->is_array())            // magic items: the rows that name a card
        for (const json& r : *l)
            if (!jsonStr(r, "key").empty()) b.add(cardOf(content, "magicitem", r), armored);
    for (const char* slot : {"armor", "shield"}) {
        const json* ref = jsonFind(doc, slot);
        b.add(ref ? cardOf(content, slot, *ref) : nullptr, armored);
    }
    Kind featureKind;
    if (cls && kindFromKey("feature", featureKind) && kindActive(featureKind))
        for (const Entry& f : content.entries(featureKind))
            if (featureHeld(f, *cls, n.level, jsonStr(doc, "subclass"))) b.add(&f, armored);

    n.hpMax = classHp + n.might + traitHp + b.hp;
    n.spMax = classColumn(content, cls, "Stamina Points", n.level) + b.sp;
    n.mpMax = classColumn(content, cls, "Mana Points", n.level) + b.mp;
    n.maneuversKnown = classColumn(content, cls, "Maneuvers Known", n.level);
    n.spellsKnown = classColumn(content, cls, "Spells Known", n.level);
    n.cantripsKnown = classColumn(content, cls, "Cantrips Known", n.level);
    n.restMax = std::max(0, n.hpMax);
    n.gritMax = std::max(0, 2 + n.charisma);

    n.pdr = b.pdr;
    n.edr = b.edr;
    n.mdr = b.mdr;
    n.agilityDisadvantage = b.agilityDisadvantage;
    n.pd = 8 + n.combatMastery + n.agility + n.intelligence + b.pd;
    n.ad = 8 + n.combatMastery + n.might + n.charisma + b.ad;

    n.attack = n.combatMastery + n.prime;
    n.saveDc = 10 + n.combatMastery + n.prime;
    n.initiative = n.combatMastery + n.agility;
    n.deathThreshold = -(n.prime + n.combatMastery) - traitDeath;
    n.speed = std::max(0, 5 + traitSpeed + b.speed);
    n.jump = std::max(1, n.agility) + b.jump;
    return n;
}

}  // namespace gm::dc20
