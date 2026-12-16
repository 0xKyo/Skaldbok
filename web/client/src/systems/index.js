// The game systems this page can draw: for each ruleset (the server's src/systems/<id>/), its character sheet, its creator and the few
// words the GM's list says of a character. A sheet says which ruleset it is for ("ruleset", and "system" for the game itself); one this
// page has no sheet for gets UnsupportedSheet, which shows who the character is and says the rest cannot be shown.
//
// A new system: a folder next to dragonbane/ with its components, and an entry here.
import CharacterCreator from './dragonbane/CharacterCreator.vue';
import SheetView from './dragonbane/SheetView.vue';
import UnsupportedSheet from './UnsupportedSheet.vue';

export const DEFAULT_RULESET = 'dragonbane';

const systems = {
  dragonbane: {
    sheet: SheetView,
    creator: CharacterCreator,
    // what the character list adds after the name: "Human Fighter"
    describe: (c) => [c.kin, c.profession].filter(Boolean).join(' '),
  },
};

// The ruleset of a sheet or of an entry of the character list (a sheet written before there were systems is the default one's).
export function rulesetOf(thing) {
  return thing?.ruleset || thing?.system || DEFAULT_RULESET;
}

export function sheetFor(thing) {
  return systems[rulesetOf(thing)]?.sheet ?? UnsupportedSheet;
}

// The creator of a game system ({ruleset} or {id} of the one that runs), or null when it has none.
export function creatorFor(system) {
  return systems[rulesetOf(system)]?.creator ?? null;
}

export function describeCharacter(c) {
  return systems[rulesetOf(c)]?.describe?.(c) ?? '';
}
