import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { flushPromises, mount } from '@vue/test-utils';
import CharacterCreator from './CharacterCreator.vue';
import catalog from '../../test/fixtures/dc20-creation.json';
import preview from '../../test/fixtures/dc20-preview.json';

// the catalog is the server's, cut to three classes (Champion, Wizard, Sorcerer) and two ancestries (Human, Dwarf);
// the preview is what the server answered for the Dwarf Champion this spec makes
let calls;
const random = {
  name: 'Rolled', method: 'array', attributes: { might: 1, agility: 3, charisma: 1, intelligence: -1 },
  ancestries: ['core/ancestry/human'], traits: [], class: 'core/class/champion',
  skills: {}, trades: {}, languages: {}, maneuvers: [], spells: [], spellList: [], weapons: [], armor: '', shield: '',
};
beforeEach(() => {
  vi.useFakeTimers({ toFake: ['setTimeout', 'clearTimeout'] });
  calls = [];
  vi.stubGlobal('fetch', vi.fn(async (url, opts = {}) => {
    const path = url.replace('/api', '');
    const body = opts.body ? JSON.parse(opts.body) : null;
    calls.push({ method: opts.method ?? 'GET', path, body });
    const ok = (data) => ({ ok: true, status: 200, json: async () => structuredClone(data) });
    if (path === '/gm/creation') return ok(catalog);
    if (path === '/gm/creation/random') return ok(random);
    if (path === '/gm/creation/preview') return ok(preview);
    if (path === '/gm/characters') return ok({ id: 'new-id' });
    return { ok: false, status: 404, json: async () => ({ error: 'not found' }) };
  }));
});
afterEach(() => {
  vi.useRealTimers();
  vi.unstubAllGlobals();
});

const open = async (props = {}) => {
  const w = mount(CharacterCreator, { props: { token: 'gm', ...props } });
  await flushPromises();
  return w;
};
const next = async (w) => { await w.get('[data-test=creator-next]').trigger('click'); };
const nextDisabled = (w) => w.get('[data-test=creator-next]').attributes('disabled') !== undefined;

describe('DC20 CharacterCreator', () => {
  it('offers the classes, and moves on only once one is chosen', async () => {
    const w = await open();
    expect(w.find('[data-test=class-Champion]').exists()).toBe(true);
    expect(w.find('[data-test=class-Wizard]').exists()).toBe(true);
    expect(nextDisabled(w)).toBe(true);
    await w.get('[data-test=class-Champion]').trigger('click');
    expect(w.get('[data-test=class-detail]').text()).toContain('Champion');
    expect(nextDisabled(w)).toBe(false);
  });

  it('makes a Dwarf Champion step by step and creates it', async () => {
    const w = await open();
    await w.get('[data-test=class-Champion]').trigger('click');
    await next(w);

    // ancestry and traits, within the 5 points
    await w.get('[data-test=ancestry-Dwarf]').trigger('click');
    for (const tr of ['Tough', 'Toxic Fortitude', 'Physically Sturdy']) await w.get(`[data-test="trait-${tr}"]`).setValue(true);
    expect(w.get('[data-test=ancestry-points]').text()).toContain('5 / 5');
    await next(w);

    // the Standard Array, and 2 points added
    expect(nextDisabled(w)).toBe(true);
    for (const [id, v] of [['might', '3'], ['agility', '1'], ['charisma', '0'], ['intelligence', '-2']]) await w.get(`[data-test=start-${id}]`).setValue(v);
    await w.get('[data-test=add-agility]').trigger('click');
    await w.get('[data-test=add-charisma]').trigger('click');
    expect(w.get('[data-test=attribute-points]').text()).toContain('0');
    expect(nextDisabled(w)).toBe(false);
    await next(w);

    await w.get('[data-test=skill-Athletics]').setValue(true);
    await next(w);
    await w.get('[data-test=maneuver-slot-0]').setValue('core/maneuver/heroic-bash');
    await w.get('[data-test=maneuver-slot-1]').setValue('core/maneuver/cleave');
    expect(w.get('[data-test=maneuver-count]').text()).toContain('2 / 2');
    await next(w);
    await next(w);

    expect(nextDisabled(w)).toBe(true);
    await w.get('[data-test=creator-name]').setValue('Borin');
    await next(w);

    await vi.advanceTimersByTimeAsync(200);
    await flushPromises();
    const sent = calls.find((c) => c.path === '/gm/creation/preview').body;
    expect(sent.class).toBe('core/class/champion');
    expect(sent.ancestries).toEqual(['core/ancestry/dwarf']);
    expect(sent.attributes).toEqual({ might: 3, agility: 2, charisma: 1, intelligence: -2 });
    expect(sent.traits).toHaveLength(3);
    expect(sent.skills).toEqual({ Athletics: 1 });
    expect(sent.maneuvers).toEqual(['core/maneuver/heroic-bash', 'core/maneuver/cleave']);
    expect(w.find('[data-test=preview-sheet]').exists()).toBe(true);
    expect(w.findAll('[data-test=problem]')).toHaveLength(0);

    await w.get('[data-test=creator-create]').trigger('click');
    await flushPromises();
    expect(calls.at(-1)).toMatchObject({ method: 'POST', path: '/gm/characters' });
    expect(calls.at(-1).body.creation.name).toBe('Borin');
    expect(w.emitted('created')[0]).toEqual(['new-id']);
  });

  it('lets a Sorcerer choose the source of its spells, and offers only the spells of that list', async () => {
    const saved = random.class;
    random.class = 'core/class/sorcerer';
    try {
      const w = await open({ random: true });
      await w.findAll('[data-test=creator-step]')[4].trigger('click');
      expect(w.get('[data-test=spell-list]').text()).toContain('0 / 1');
      expect(w.find('[data-test=spell-Haste]').exists()).toBe(false);
      await w.get('[data-test=list-Divine]').trigger('click');
      expect(w.find('[data-test=spell-Bless]').exists()).toBe(true);
      expect(w.find('[data-test=spell-Haste]').exists()).toBe(false);
      await w.get('[data-test=list-Divine]').trigger('click');
      await w.get('[data-test=list-Arcane]').trigger('click');
      expect(w.find('[data-test=spell-Haste]').exists()).toBe(true);
      expect(w.find('[data-test=spell-Bless]').exists()).toBe(false);
    } finally {
      random.class = saved;
    }
  });

  it('does not let the Create button work while the server finds problems', async () => {
    preview.problems.push('Choose a name.');
    try {
      const w = await open({ random: true });
      await vi.advanceTimersByTimeAsync(200);
      await flushPromises();
      expect(w.findAll('[data-test=problem]').map((p) => p.text())).toEqual(['Choose a name.']);
      expect(w.get('[data-test=creator-create]').attributes('disabled')).toBeDefined();
    } finally {
      preview.problems.pop();
    }
  });

  it('a random character with no name opens where the name is written', async () => {
    random.name = '';
    try {
      const w = await open({ random: true });
      expect(w.find('[data-test=creator-name]').exists()).toBe(true);
      await w.get('[data-test=creator-name]').setValue('Ilse');
      await w.get('[data-test=creator-next]').trigger('click');
      expect(w.find('[data-test=creator-create]').exists()).toBe(true);
    } finally {
      random.name = 'Rolled';
    }
  });

  it('a random character opens on the review, its attributes shown as the array and the points added', async () => {
    const w = await open({ random: true });
    expect(calls.some((c) => c.path === '/gm/creation/random')).toBe(true);
    expect(w.find('[data-test=creator-create]').exists()).toBe(true);
    await w.findAll('[data-test=creator-step]')[2].trigger('click');
    expect(w.get('[data-test=start-agility]').element.value).toBe('3');
    expect(w.get('[data-test=start-might]').element.value).toBe('1');
    expect(w.get('[data-test=start-charisma]').element.value).toBe('0');
    expect(w.get('[data-test=start-intelligence]').element.value).toBe('-2');
    expect(w.get('[data-test=attribute-points]').text()).toContain('0');
  });
});
