// Making a DC20 character: the book's ten steps (Character Creation Rules) as the choices the GM's creator sends, checked and made into a
// sheet (rules.h). The creator only collects them; what is allowed and the numbers are worked out here.
//
// The choices ({...} the page sends, names in English and keys of the cards):
//   name, player, appearance, notes
//   method          "array" (3, 1, 0, -2 and 2 points), "pointbuy" (-2 each and 12 points) or "roll" (1d6-3 four times and 2 points)
//   attributes      {might, agility, charisma, intelligence}: the values before the traits change them
//   ancestries      [key]: one or two;  traits: [{key, choice?}] (an attribute id, a skill or a trade, for a trait that asks)
//   class           key
//   skills, trades  {name: mastery};  languages: {name: 1 limited or 2 fluent} (Common is fluent for free)
//   maneuvers, spells, weapons   [key];  armor, shield: key or ""
#pragma once

#include <string>
#include <vector>

#include "game/dice.h"
#include "parsing/content.h"
#include "parsing/jsonutil.h"

namespace gm::dc20 {

// Everything the creator offers: the ancestries with their traits, the classes with their level 1 features and numbers, the skills,
// trades, languages, maneuvers, spells and the equipment; and the points and limits of level 1.
json creationCatalog(const ContentStore& content);

// A complete set of choices, at random (an attribute array that suits the class, default traits, skills up to the points...).
json randomChoices(const ContentStore& content, Dice& dice);

// The sheet the choices make (`doc`: the system's keys, its current HP, SP, MP... full), and what is not allowed in them, in English
// (empty when they can be made into a character).
std::vector<std::string> buildSheet(const json& choices, const ContentStore& content, json& doc);

}  // namespace gm::dc20
