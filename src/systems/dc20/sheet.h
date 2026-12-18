// A DC20 sheet's numbers, worked out from what it keeps (rules.h) and the book's cards: the class's table, the armor and shield worn, the
// traits taken. The formulas are the book's (Character Creation, steps 4 to 7, and the Core Rules):
//   Combat Mastery    half the level, rounded up        Prime Modifier   the highest Attribute
//   HP                the class's (its table, and +1 a level for a martial class), + Might, + the traits', + a bonus
//   PD                8 + CM + Agility + Intelligence (+ armor, shield, bonus)        AD   8 + CM + Might + Charisma (+ the same)
//   Heavy / Brutal    a hit 5 / 10 over a Defense       Saves  Attribute + CM          Save DC  10 + CM + Prime
//   Attack, Spell and Martial Checks   CM + Prime       Initiative  CM + Agility       Death's Door  -(Prime + CM)
//   Speed 5, Jump = Agility (at least 1), Rest Points = max HP, Grit Points = 2 + Charisma
// The "bonus" above is what the fields of the character's cards say (talents, features, traits, weapons, what is worn, magic items):
// "Max HP", "Max SP", "Max MP", "PD", "AD", "Speed", "Jump", "PDR", "EDR", "MDR", each also as "Unarmored ..." (sheet.cpp).
#pragma once

#include <string>
#include <vector>

#include "parsing/content.h"
#include "parsing/jsonutil.h"

namespace gm::dc20 {

struct Numbers {
    int level = 1, combatMastery = 1, prime = 0;
    std::vector<std::string> primeAttributes;          // the attributes the Prime Modifier comes from
    int might = 0, agility = 0, charisma = 0, intelligence = 0;
    int hpMax = 0, spMax = 0, mpMax = 0, restMax = 0, gritMax = 0;
    int pd = 8, ad = 8;
    bool pdr = false, edr = false, mdr = false;
    int attack = 0, saveDc = 10, initiative = 0, deathThreshold = 0;
    int speed = 5, jump = 1;
    int maneuversKnown = 0, spellsKnown = 0, cantripsKnown = 0;
    bool agilityDisadvantage = false;                  // armor or a shield gives DisADV on Agility Checks
    std::string classKind;                             // martial, spellcaster or hybrid
    std::string combatTraining;

    int attribute(const std::string& id) const;        // "might"... and "prime"
    int save(const std::string& id) const { return attribute(id) + combatMastery; }
};

// Whether a class feature is the character's: of its class, of its level or below, and of no subclass or of theirs.
bool featureHeld(const Entry& feature, const Entry& cls, int level, const std::string& subclass);

Numbers numbersOf(const json& doc, const ContentStore& content);

// The card a sheet names ({name, key}), found by its key, else by its name in that category ("class", "weapon"...): null if not loaded.
const Entry* cardOf(const ContentStore& content, const char* category, const json& ref);

// A class's column summed up to a level ("Health Points": +8, +2, +2 ... the HP of the class at that level).
int classColumn(const ContentStore& content, const Entry* cls, const std::string& column, int level);

}  // namespace gm::dc20
