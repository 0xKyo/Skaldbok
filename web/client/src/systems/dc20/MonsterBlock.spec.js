import { describe, expect, it } from 'vitest';
import { mount } from '@vue/test-utils';
import MonsterBlock from './MonsterBlock.vue';
import { cardViewFor } from '../index.js';

// the Starter Pack's Wolf, as the Reference sends it (publicCard: its props and lists, from tools/dc20/monsters.py)
const wolf = () => ({
  key: 'core/creature/wolf', kind: 'creature', name: 'Wolf', image: null,
  props: {
    level: '1', size: 'Medium', type: 'Beast', role: 'Lurker', tier: 'Mid', hp: '11', pd: '11', ad: '7', pdr: '0', edr: '0', mdr: '0',
    might: '2', agility: '3', charisma: '-1', intelligence: '-2', combat_mastery: '1', attack: '4', save_dc: '14', speed: '6', ap: '4', lap: '0',
    boss_points: '0', senses: 'Animal Senses', languages: 'None', lore: 'Grey hunters of the forests.', tactics: 'The pack surrounds one target.',
    art: 'a lean grey wolf stalking low, storybook fantasy bestiary illustration, hand-painted watercolor and ink',
  },
  lists: {
    saves: ['agility'], skills: ['Awareness +5', 'Stealth +5'], features: ['Animal Senses: ADV on Awareness Checks using smell or hearing.'],
    actions: ['(1) Bite or Claw: Melee, 1 Piercing or Slashing.', '(2) Tear Apart: Melee Attack against a Prone Creature, 2 Piercing.'],
    enhancements: ["(+1) Prone: Physical Save. Failure: It's knocked Prone."],
  },
});

describe('DC20 MonsterBlock', () => {
  it('is how a DC20 creature card is drawn, and only that', () => {
    expect(cardViewFor('dc20', 'creature')).toBe(MonsterBlock);
    expect(cardViewFor('dc20', 'spell')).toBeNull();
    expect(cardViewFor('dragonbane', 'creature')).toBeNull();
  });

  it('shows the numbers as the Starter Pack prints them', () => {
    const w = mount(MonsterBlock, { props: { entry: wolf(), token: 't' } });
    expect(w.get('[data-test=monster-kind]').text()).toContain('Medium Beast · Level 1 Lurker');
    expect(w.get('[data-test=monster-hp]').text()).toBe('11');
    expect(w.get('[data-test=monster-pd]').text()).toContain('16 / 21');
    expect(w.get('[data-test=monster-agility]').text()).toBe('AGI+3(+4)');
    expect(w.get('[data-test=monster-might]').text()).toBe('MIG+2');
    expect(w.get('[data-test=monster-intelligence]').text()).toBe('INT−2');
    expect(w.get('[data-test=monster-attack]').text()).toBe('+4');
    expect(w.get('[data-test=monster-dc]').text()).toBe('14');
    expect(w.text()).toContain('Awareness +5, Stealth +5');
  });

  it('lists its actions with their AP, and its enhancements', () => {
    const w = mount(MonsterBlock, { props: { entry: wolf(), token: 't' } });
    const actions = w.get('[data-test=monster-actions]');
    expect(actions.text()).toContain('Actions (4 AP)');
    expect(actions.findAll('.cost').map((c) => c.text())).toEqual(['1', '2']);
    expect(actions.text()).toContain('Tear Apart.');
    expect(w.get('[data-test=monster-enhancements] .cost').text()).toBe('+1');
    expect(w.find('[data-test=monster-reactions]').exists()).toBe(false);
  });

  it('shows the art prompt, and where its picture goes while there is none', () => {
    const w = mount(MonsterBlock, { props: { entry: wolf(), token: 't' } });
    expect(w.get('[data-test=monster-art]').text()).toContain('a lean grey wolf');
    expect(w.get('[data-test=monster-art]').text()).toContain('images/monsters/wolf.png');
    expect(w.find('.m-image').exists()).toBe(false);
  });

  it('shows its picture when its pack has one', () => {
    const e = { ...wolf(), image: '/cards/core/creature/wolf/image' };
    const w = mount(MonsterBlock, { props: { entry: e, token: 't', gmPrefix: '/gm' } });
    expect(w.findComponent({ name: 'MessageImage' }).props('path')).toBe('/gm/cards/core/creature/wolf/image');
  });
});
