#include "game/model.h"

#include <algorithm>
#include <cstdlib>

namespace gm {

namespace {
// The program's own kinds (Dragonbane's), in the order a pack loads them when the system does not say: the skills come first (a spell
// names its school, a profession its skills, by id).
std::vector<KindDef> builtinKinds() {
    return {
        {Kind::Skill, "skill", "skills", "Skills", "skill", "Skills", true, 2},
        {Kind::Spell, "spell", "spells", "Spells", "spell", "Magic", true, 0},
        {Kind::Ability, "ability", "abilities", "Abilities", "ability", "", true, 1},
        {Kind::Kin, "kin", "kin", "Kin", "kin", "", true, 3},
        {Kind::Profession, "profession", "professions", "Professions", "profession", "", true, 4},
        {Kind::Weapon, "weapon", "weapons", "Weapons", "weapon", "", true, 5},
        {Kind::Armor, "armor", "armor", "Armor", "armor", "", true, 6},
        {Kind::Gear, "gear", "gear", "Gear", "gear", "Gear", true, 7},
        {Kind::Table, "table", "tables", "Tables", "table", "", false, -1},
        {Kind::Monster, "monster", "creatures", "Creatures", "creature", "", false, -1},
    };
}

struct Registry {
    std::vector<KindDef> list;                       // in load order
    const KindDef* byKind[kKindCount] = {};
    void index() {
        for (auto& p : byKind) p = nullptr;
        for (const KindDef& d : list) byKind[static_cast<int>(d.kind)] = &d;
    }
};

Registry& registry() {
    static Registry r = [] {
        Registry x;
        x.list = builtinKinds();
        x.index();
        return x;
    }();
    return r;
}

// The program's own kinds stay nameable (their keys are in saved files) even when the loaded system has none of them.
const KindDef* builtin(Kind k) {
    static const std::vector<KindDef> own = builtinKinds();
    for (const KindDef& d : own)
        if (d.kind == k) return &d;
    return nullptr;
}

const KindDef* anyDef(Kind k) {
    if (const KindDef* d = kindDef(k)) return d;
    return builtin(k);
}
}  // namespace

const std::vector<KindDef>& kinds() { return registry().list; }

void setKinds(std::vector<KindDef> defs) {
    Registry& r = registry();
    if (defs.empty()) defs = builtinKinds();
    std::vector<KindDef> out;
    bool used[kKindCount] = {};
    int next = kBuiltinKinds;
    for (KindDef& d : defs) {
        if (const KindDef* own = [&]() -> const KindDef* {
                for (const KindDef& b : builtinKinds())
                    if (b.key == d.key) return builtin(b.kind);
                return nullptr;
            }()) {
            d.kind = own->kind;
        } else {
            while (next < kKindCount && used[next]) ++next;
            if (next >= kKindCount) break;
            d.kind = static_cast<Kind>(next);
        }
        if (used[static_cast<int>(d.kind)]) continue;                 // the same key twice: the first one counts
        used[static_cast<int>(d.kind)] = true;
        out.push_back(std::move(d));
    }
    const auto same = [](const KindDef& a, const KindDef& b) {
        return a.kind == b.kind && a.key == b.key && a.file == b.file && a.title == b.title && a.loader == b.loader && a.intro == b.intro && a.reference == b.reference && a.menu == b.menu;
    };
    if (std::ranges::equal(out, r.list, same)) return;               // (the usual case: the same system read again; nothing moves under a reader)
    r.list = std::move(out);
    r.index();
}

std::vector<KindDef> referenceKinds() {
    std::vector<KindDef> out;
    for (const KindDef& d : kinds())
        if (d.reference && d.menu >= 0) out.push_back(d);
    std::ranges::stable_sort(out, [](const KindDef& a, const KindDef& b) { return a.menu < b.menu; });
    return out;
}

const KindDef* kindDef(Kind k) {
    const int i = static_cast<int>(k);
    return i >= 0 && i < kKindCount ? registry().byKind[i] : nullptr;
}

bool kindActive(Kind k) { return kindDef(k) != nullptr; }

const char* kindKey(Kind k) {
    const KindDef* d = anyDef(k);
    return d ? d->key.c_str() : "";
}
const char* kindFile(Kind k) {
    const KindDef* d = anyDef(k);
    return d ? d->file.c_str() : "";
}
const char* kindTitle(Kind k) {
    const KindDef* d = anyDef(k);
    return d ? d->title.c_str() : "";
}

bool kindFromKey(const std::string& s, Kind& out) {
    for (const KindDef& k : kinds())
        if (s == k.key) {
            out = k.kind;
            return true;
        }
    return false;
}

bool kindFromFile(const std::string& s, Kind& out) {
    for (const KindDef& k : kinds())
        if (s == k.file) {
            out = k.kind;
            return true;
        }
    return false;
}

int DataTable::dieSides() const {
    if (dice.size() >= 2 && (dice[0] == 'D' || dice[0] == 'd')) return std::atoi(dice.c_str() + 1);
    return 0;
}

int DataTable::rowForRoll(int roll) const {
    for (size_t i = 0; i < rows.size(); ++i)
        if (roll >= rows[i].rollMin && roll <= rows[i].rollMax) return static_cast<int>(i);
    return -1;
}

}  // namespace gm
