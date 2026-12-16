import { describe, expect, it } from 'vitest';
import { mount } from '@vue/test-utils';
import { creatorFor, describeCharacter, rulesetOf, sheetFor } from './index.js';
import CharacterCreator from './dragonbane/CharacterCreator.vue';
import SheetView from './dragonbane/SheetView.vue';
import UnsupportedSheet from './UnsupportedSheet.vue';
import Dc20Sheet from './dc20/SheetView.vue';
import Dc20Creator from './dc20/CharacterCreator.vue';

describe('game systems', () => {
  it('a sheet is drawn by the ruleset it says, else by its system, else as the default one', () => {
    expect(rulesetOf({ system: 'my-dragonbane', ruleset: 'dragonbane' })).toBe('dragonbane');
    expect(rulesetOf({ system: 'dc20' })).toBe('dc20');
    expect(rulesetOf({})).toBe('dragonbane');
    expect(sheetFor({ ruleset: 'dragonbane' })).toBe(SheetView);
    expect(sheetFor({})).toBe(SheetView);
  });

  it('a system this page has no sheet or creator for gets the stand-in, and no creator', () => {
    expect(sheetFor({ system: 'shadowdark', ruleset: 'shadowdark' })).toBe(UnsupportedSheet);
    expect(creatorFor({ id: 'shadowdark', ruleset: 'shadowdark' })).toBeNull();
    expect(creatorFor({ id: 'dragonbane', ruleset: 'dragonbane' })).toBe(CharacterCreator);
  });

  it('DC20 has its own sheet and creator', () => {
    expect(sheetFor({ system: 'dc20', ruleset: 'dc20' })).toBe(Dc20Sheet);
    expect(creatorFor({ id: 'dc20', ruleset: 'dc20' })).toBe(Dc20Creator);
  });

  it('the character list says what each system says of a character', () => {
    expect(describeCharacter({ ruleset: 'dragonbane', kin: 'Human', profession: 'Fighter' })).toBe('Human Fighter');
    expect(describeCharacter({ ruleset: 'dc20', ancestry: 'Dwarf', class: 'Champion', level: 3 })).toContain('Champion');
    expect(describeCharacter({ ruleset: 'shadowdark', kin: 'Human' })).toBe('');
  });

  it('a character of the system that is not running waits: the stand-in, and the list says of which system it is', () => {
    expect(sheetFor({ ruleset: 'dragonbane', asleep: true })).toBe(UnsupportedSheet);
    expect(describeCharacter({ ruleset: 'dragonbane', asleep: true, systemName: 'Dragonbane', kin: 'Human' })).toBe('Dragonbane');
    const w = mount(UnsupportedSheet, { props: { me: { name: 'Brenna', asleep: true, system: 'dragonbane', systemName: 'Dragonbane', running: { id: 'dc20', name: 'DC20' } } } });
    expect(w.find('[data-test="asleep"]').text()).toContain('Dragonbane');
    expect(w.text()).toContain('DC20');
  });

  it('the stand-in shows who the character is and why the rest is not there', () => {
    const w = mount(UnsupportedSheet, { props: { me: { name: 'Visitor', nickname: 'V', player: 'Ana', system: 'dc20', message: 'No sheet.' } } });
    expect(w.text()).toContain('Visitor');
    expect(w.text()).toContain('Ana');
    expect(w.text()).toContain('No sheet.');
    expect(w.text()).toContain('dc20');
  });
});
