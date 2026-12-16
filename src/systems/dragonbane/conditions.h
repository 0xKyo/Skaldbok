// Dragonbane's six conditions, in the book's order: each gives a bane to one attribute and its skills. A sheet keeps them by name (English).
#pragma once

namespace gm {

struct ConditionInfo {
    const char* name;
    const char* attribute;    // the attribute (and its skills) that get a bane
};
inline constexpr ConditionInfo kConditions[6] = {
    {"Exhausted", "strength"}, {"Angry", "intelligence"}, {"Sickly", "constitution"},
    {"Scared", "willpower"},   {"Dazed", "agility"},      {"Disheartened", "charisma"},
};

}  // namespace gm
