import { afterEach, describe, expect, it, vi } from 'vitest';
import { flushPromises } from '@vue/test-utils';
import { useReference } from './reference.js';

const content = {
  types: [
    { id: 'gear', label: 'Gear', count: 3, sections: ['Supply', 'Encumbrance'] },
    { id: 'weapons', label: 'Weapons', count: 2 },
    { id: 'armor', label: 'Armor', count: 1 },
    { id: 'skills', label: 'Skills', count: 4 },
    { id: 'spells', label: 'Spells', count: 5 },
  ],
  rules: [{ key: 'spells', title: 'Magic', introOnly: true }, { key: 'skills', title: 'Skills', introOnly: true }, { key: 'gear', title: 'Gear', introOnly: true }, { key: 'world', title: 'World' }],
};

async function loaded() {
  vi.stubGlobal('fetch', vi.fn(async () => ({ ok: true, status: 200, json: async () => structuredClone(content) })));
  const ref = useReference('t');
  await ref.load();
  await flushPromises();
  return ref;
}

afterEach(() => vi.unstubAllGlobals());

describe('useReference', () => {
  it('folds Weapons and Armor into Gear as tabs and sums their counts', async () => {
    const ref = await loaded();
    expect(ref.items.map((i) => i.label)).toEqual(['Gear', 'Magic', 'Skills', 'World']);
    const gear = ref.items[0];
    expect(gear.tabs.map((t) => t.label)).toEqual(['General', 'Weapons', 'Armor', 'General Info']);
    expect(gear.count).toBe(6);
  });

  it('still merges a chapter titled like a type into two tabs', async () => {
    const ref = await loaded();
    expect(ref.items[2].tabs.map((t) => t.label)).toEqual(['All skills', 'General Info']);
  });

  it('unifies Spells and Magic in one entry: the spells tab and the General Info tab', async () => {
    const ref = await loaded();
    const magic = ref.items.find((i) => i.label === 'Magic');
    expect(magic.tabs.map((t) => t.label)).toEqual(['Spells', 'General Info']);
    expect(ref.items.some((i) => i.label === 'Spells')).toBe(false);
    expect(ref.items.filter((i) => i.mode === 'rules').map((i) => i.label)).toEqual(['World']);
    ref.select(magic, null, 1);
    expect(ref.jump).toEqual({ type: 'spells', key: null });
  });

  it('opens the page whose intro has the section a link names', async () => {
    const ref = await loaded();
    ref.goTo({ key: 'encumbrance' });
    expect(ref.current.label).toBe('Gear');
    expect(ref.current.tab).toBe(3);                        // the General Info tab of Gear
  });

  it('opens the right tab when a link points at a weapon', async () => {
    const ref = await loaded();
    ref.goTo({ key: 'core/weapon/axe', type: 'weapons' });
    expect(ref.current.label).toBe('Gear');
    expect(ref.current.tab).toBe(1);
    expect(ref.jump).toEqual({ type: 'weapons', key: 'core/weapon/axe' });
  });

  it('a link made of a card\'s full key finds the page of its kind by itself', async () => {
    const ref = await loaded();
    ref.goTo({ key: 'core/weapon/axe' });
    expect(ref.current.label).toBe('Gear');
    expect(ref.jump).toEqual({ type: 'weapons', key: 'core/weapon/axe' });
  });

  it('opens where the server says a link leads: a rule of a chapter, a section of an intro, an entry, a page', async () => {
    const ref = await loaded();
    ref.goTo({ type: 'rule', chapter: 'world', key: 'core/rule/wilderness' });
    expect(ref.current.type).toBe('world');
    expect(ref.jump.key).toBe('core/rule/wilderness');
    ref.goTo({ type: 'section', page: 'gear', title: 'Encumbrance' });
    expect(ref.current.label).toBe('Gear');
    ref.goTo({ type: 'entry', page: 'weapons', key: 'core/weapon/axe' });
    expect(ref.jump).toEqual({ type: 'weapons', key: 'core/weapon/axe' });
    ref.goTo({ type: 'category', page: 'skills' });
    expect(ref.current.label).toBe('Skills');
    ref.goTo('encumbrance');
    expect(ref.current.label).toBe('Gear');
  });
});

describe('the Equipment entry', () => {
  const load = async (types) => {
    vi.stubGlobal('fetch', vi.fn(async () => ({ ok: true, status: 200, json: async () => ({ types, rules: [] }) })));
    const ref = useReference('t');
    await ref.load();
    await flushPromises();
    return ref;
  };
  const type = (id, label, count) => ({ id, label, count });

  it('holds armor, shields, spell focuses and weapons as tabs where there is no Gear page, and links still open them', async () => {
    const ref = await load([type('spells', 'Spells', 4), type('weapons', 'Weapons', 3), type('armor', 'Armor', 2), type('shields', 'Shields', 1), type('focuses', 'Spell Focuses', 5)]);
    expect(ref.items.map((i) => i.label)).toEqual(['Equipment', 'Spells']);
    expect(ref.items[0].count).toBe(11);
    expect(ref.items[0].tabs.map((t) => t.label)).toEqual(['Armor', 'Shields', 'Spell Focuses', 'Weapons']);
    ref.goTo({ key: 'weapons' });
    expect(ref.current.label).toBe('Equipment');
    expect(ref.jump.type).toBe('weapons');
  });

  it('a chapter about equipment is its General Info', async () => {
    vi.stubGlobal('fetch', vi.fn(async () => ({ ok: true, status: 200, json: async () => ({ types: [type('weapons', 'Weapons', 3), type('armor', 'Armor', 2)], rules: [{ key: 'equipment', title: 'Equipment' }] }) })));
    const ref = useReference('t');
    await ref.load();
    expect(ref.items.map((i) => i.label)).toEqual(['Equipment']);
    expect(ref.items[0].tabs.map((t) => t.label)).toEqual(['Armor', 'Weapons', 'General Info']);
  });

  it('Ancestry Traits is a tab of Ancestries, and a link to a trait opens it', async () => {
    const ref = await load([type('ancestries', 'Ancestries', 11), type('traits', 'Ancestry Traits', 179)]);
    expect(ref.items.map((i) => i.label)).toEqual(['Ancestries']);
    expect(ref.items[0].count).toBe(11);
    expect(ref.items[0].tabs.map((t) => t.label)).toEqual(['Ancestries', 'Ancestry Traits']);
    ref.goTo({ key: 'traits' });
    expect(ref.current.label).toBe('Ancestries');
    expect(ref.jump.type).toBe('traits');
  });

  it('Class Features is a tab of Classes', async () => {
    const ref = await load([type('classes', 'Classes', 13), type('features', 'Class Features', 120)]);
    expect(ref.items.map((i) => i.label)).toEqual(['Classes']);
    expect(ref.items[0].tabs.map((t) => t.label)).toEqual(['Classes', 'Class Features']);
    ref.goTo({ key: 'features' });
    expect(ref.jump.type).toBe('features');
  });

  it('Skills, Trades and Languages are one entry, a tab for each; skills alone stay as they are', async () => {
    const ref = await load([type('languages', 'Languages', 15), type('skills', 'Skills', 12), type('spells', 'Spells', 4), type('trades', 'Trades', 28)]);
    expect(ref.items.map((i) => i.label)).toEqual(['Skills, Trades, Languages', 'Spells']);
    expect(ref.items[0].count).toBe(55);
    expect(ref.items[0].tabs.map((t) => t.label)).toEqual(['Skills', 'Trades', 'Languages']);
    ref.goTo({ key: 'languages' });
    expect(ref.current.label).toBe('Skills, Trades, Languages');
    expect(ref.jump.type).toBe('languages');
    expect((await load([type('skills', 'Skills', 34)])).items.map((i) => i.label)).toEqual(['Skills']);
  });
});
