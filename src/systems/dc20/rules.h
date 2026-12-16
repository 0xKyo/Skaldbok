// DC20's ruleset (game/ruleset.h): what the keys of its character sheet may hold, and what the book does not allow on one. The numbers a
// sheet works out (defenses, checks, saves...) are sheet.h's; making a character, creation.h.
//
// A DC20 sheet keeps what the player chose and what changes at the table; everything else is worked out from it:
//   level                1..10 (the Beta)
//   ancestries           [{name, key}]: one or two
//   traits               [{name, key, ancestry, cost, choice?, hp?, speed?, death_threshold?, attribute?, attribute_change?, expertise?}]:
//                        the ancestry traits taken, with what each changes (copied from its card, so the sheet stands on its own)
//   class                {name, key}; subclass: text (level 3)
//   attributes           {might, agility, charisma, intelligence}: the values, the traits' changes included
//   skills, trades       {name: mastery level 0..5}; languages: {name: 0 none, 1 limited, 2 fluent}
//   maneuvers, spells, talents, weapons    [{name, key}]
//   armor, shield        {name, key} or null; inventory: [{name, count, note}]; coins: {platinum, gold, silver, copper}
//   hp, temp_hp, sp, mp, rest_points, grit  what is left now
//   conditions           {name: stacks}: the conditions on the character ("Bleeding X": 2)
//   hp_bonus, sp_bonus, mp_bonus, pd_bonus, ad_bonus, speed_bonus, pdr, edr, mdr   what a feature, an item or the GM adds that the sheet cannot work out
#pragma once

#include <string>

#include "game/ruleset.h"
#include "parsing/jsonutil.h"

namespace gm {

const Ruleset& dc20Ruleset();

namespace dc20 {

inline constexpr const char* kAttributes[4] = {"might", "agility", "charisma", "intelligence"};
inline constexpr int kMaxLevel = 10;           // the Beta's tables go up to level 10

// The Player Character Progression Table (Character Creation Rules): what each level gives every class.
int combatMastery(int level);                // half the level, rounded up
int attributeLimit(int level);               // 3 at level 1, +1 at levels 5, 10, 15, 20
int masteryLimit(int level);                 // Novice (1) at level 1, Adept (2) at 5, Expert (3) at 10...
int attributePoints(int level);              // gained after level 1, up to this level
int skillPoints(int level);                  // the Background's 5, and those of the levels (Intelligence is added by the sheet)
int tradePoints(int level);                  // the Background's 3, and those of the levels
int languagePoints(int level);               // the Background's 2 (Common is known for free)
int ancestryPoints(int level);               // 5, and 2 at levels 4 and 7

const char* masteryName(int mastery);

// The points a sheet has and the ones it uses: Skill Points (5 + Intelligence, and the levels'), Trade Points, Language Points (Common is
// free) and Ancestry Points. Languages may take Trade Points (1 for 2) and trades Skill Points (1 for 2): `skillsSpent` counts those too.
struct Points {
    int skillsSpent = 0, skills = 0;
    int tradesSpent = 0, trades = 0;
    int languagesSpent = 0, languages = 0;
    int ancestrySpent = 0, ancestry = 0;
    int skillsWithConversions = 0;
};
Points pointsOf(const json& doc);        // 0 "Untrained", 1 "Novice", 2 "Adept", 3 "Expert", 4 "Master", 5 "Grandmaster"

}  // namespace dc20
}  // namespace gm
