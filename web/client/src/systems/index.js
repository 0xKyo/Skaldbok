// The game systems this page can draw: for each ruleset (the server's src/systems/<id>/), its character sheet, its creator and the few
// words the GM's list says of a character. A sheet says which ruleset it is for ("ruleset", and "system" for the game itself); one this
// page has no sheet for gets UnsupportedSheet, which shows who the character is and says the rest cannot be shown.
//
// A new system: a folder next to dragonbane/ with its components, and an entry here.
import CharacterCreator from './dragonbane/CharacterCreator.vue';
import SheetView from './dragonbane/SheetView.vue';
import Dc20Creator from './dc20/CharacterCreator.vue';
import Dc20Sheet from './dc20/SheetView.vue';
import Dc20Monster from './dc20/MonsterBlock.vue';
import UnsupportedSheet from './UnsupportedSheet.vue';

export const DEFAULT_RULESET = 'dragonbane';

const systems = {
  dragonbane: {
    sheet: SheetView,
    creator: CharacterCreator,
    // what the character list adds after the name: "Human Fighter"
    describe: (c) => [c.kin, c.profession].filter(Boolean).join(' '),
  },
  dc20: {
    sheet: Dc20Sheet,
    creator: Dc20Creator,
    // "Dwarf Champion 1"
    describe: (c) => [c.ancestry, c.class, c.level].filter(Boolean).join(' '),
    // the cards of the Reference it draws its own way (by the card's kind): a monster as a stat block
    cards: { creature: Dc20Monster },
  },
};

// The ruleset of a sheet or of an entry of the character list (a sheet written before there were systems is the default one's).
export function rulesetOf(thing) {
  return thing?.ruleset || thing?.system || DEFAULT_RULESET;
}

// (a character of a system that is not running now waits: the stand-in says so)
export function sheetFor(thing) {
  if (thing?.asleep || thing?.unsupported) return UnsupportedSheet;
  return systems[rulesetOf(thing)]?.sheet ?? UnsupportedSheet;
}

// The creator of a game system ({ruleset} or {id} of the one that runs), or null when it has none.
export function creatorFor(system) {
  return systems[rulesetOf(system)]?.creator ?? null;
}

export function describeCharacter(c) {
  if (c?.asleep || c?.unsupported) return c.systemName || c.system || '';      // of another system: which one
  return systems[rulesetOf(c)]?.describe?.(c) ?? '';
}

// How a card of the Reference is drawn when its system has a way of its own for its kind (a DC20 monster), else null: the generic card.
export function cardViewFor(ruleset, kind) {
  return systems[ruleset || DEFAULT_RULESET]?.cards?.[kind] ?? null;
}
