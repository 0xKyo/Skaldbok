import { afterEach, describe, expect, it, vi } from 'vitest';
import { flushPromises, mount } from '@vue/test-utils';
import RulesView from './RulesView.vue';

const routes = {
  '/content': { types: [], packs: [], rules: [{ key: 'actions', title: 'Actions' }] },
  '/rules/actions': {
    key: 'actions',
    title: 'Actions',
    intro: { body: 'On your turn you can move and act.', sections: [], tables: [] },
    rules: [
      { key: 'r/actions', title: 'Actions', body: 'Most common actions.', sections: [], tables: [{ title: 'Actions', dice: '', columns: ['ACTION', 'EFFECT'], rows: [{ roll: '', cells: ['Dash', 'Doubles your movement.'] }] }] },
      { key: 'r/free', title: 'Free Actions', body: 'Minor things.', sections: [], tables: [{ title: 'Free Actions', dice: '', columns: ['FREE ACTION', 'EFFECT'], rows: [{ roll: '', cells: ['Shout', 'Say a few words.'] }] }] },
      { key: 'r/move', title: 'Movement', body: 'Meters you can move.', sections: [], tables: [] },
    ],
  },
};

async function mountIt() {
  vi.stubGlobal('fetch', vi.fn(async (url) => {
    const body = routes[url.replace('/api', '').split('?')[0]];
    return body ? { ok: true, status: 200, json: async () => structuredClone(body) } : { ok: false, status: 404, json: async () => ({ error: 'Not found' }) };
  }));
  const w = mount(RulesView, { props: { token: 't', mode: 'rules', jumpTo: { type: 'actions', key: null }, hideTabs: true } });
  await flushPromises();
  return w;
}

const names = (w) => w.findAll('.rules-row-name').map((n) => n.text());

afterEach(() => vi.unstubAllGlobals());

describe('RulesView text of a rules chapter', () => {
  it("shows the chapter's own text as the intro above the list, not as an entry", async () => {
    const w = await mountIt();
    expect(w.get('.inline-intro').text()).toContain('On your turn you can move and act.');
    expect(names(w)).not.toContain('On your turn you can move and act.');
  });
});

describe('RulesView list of a category', () => {
  const cards = [{ key: 'c/z', name: 'Zither' }, { key: 'c/b', name: 'boots' }, { key: 'c/a', name: 'Abacus' }].map((e) => ({ ...e, fields: [], body: '', tables: [] }));

  async function mountCategory() {
    vi.stubGlobal('fetch', vi.fn(async (url) => {
      const path = url.replace('/api', '').split('?')[0];
      const body = path === '/content' ? { types: [{ id: 'gear', label: 'Gear', count: 3 }], packs: [], rules: [] } : path === '/content/gear' ? { entries: cards, intro: null } : null;
      return body ? { ok: true, status: 200, json: async () => structuredClone(body) } : { ok: false, status: 404, json: async () => ({ error: 'Not found' }) };
    }));
    const w = mount(RulesView, { props: { token: 't', mode: 'tables', jumpTo: { type: 'gear', key: null }, hideTabs: true } });
    await flushPromises();
    return w;
  }

  it('lists the entries of a category A to Z, ignoring case, whatever order the file has', async () => {
    const w = await mountCategory();
    expect(names(w)).toEqual(['Abacus', 'boots', 'Zither']);
    expect(w.get('.rules-detail-name').text()).toBe('Abacus');
  });
});

describe('RulesView order of the rules of a chapter', () => {
  const rule = (title, extra = {}) => ({ key: `r/${title}`, title, body: `About ${title}.`, sections: [], tables: [], ...extra });

  async function mountChapter(rules) {
    vi.stubGlobal('fetch', vi.fn(async (url) => {
      const path = url.replace('/api', '').split('?')[0];
      const body = path === '/content' ? { types: [], packs: [], rules: [{ key: 'combat', title: 'Combat' }] } : path === '/rules/combat' ? { key: 'combat', title: 'Combat', intro: null, rules } : null;
      return body ? { ok: true, status: 200, json: async () => structuredClone(body) } : { ok: false, status: 404, json: async () => ({ error: 'Not found' }) };
    }));
    const w = mount(RulesView, { props: { token: 't', mode: 'rules', jumpTo: { type: 'combat', key: null }, hideTabs: true } });
    await flushPromises();
    return w;
  }

  it('lists the rules A to Z and opens the first of them', async () => {
    const w = await mountChapter([rule('Rounds & Initiative'), rule('Melee Combat'), rule('Damage'), rule('Conditions')]);
    expect(names(w)).toEqual(['Conditions', 'Damage', 'Melee Combat', 'Rounds & Initiative']);
    expect(w.get('.rules-detail-name').text()).toBe('Conditions');
  });

  it('keeps the book order when the rules are numbered steps', async () => {
    const w = await mountChapter([rule('Kin', { step: '1' }), rule('Profession', { step: '2' }), rule('Age', { step: '3' })]);
    expect(names(w)).toEqual(['1. Kin', '2. Profession', '3. Age']);
  });
});

describe('RulesView list and entry on a phone', () => {
  const phone = (matches) => vi.stubGlobal('matchMedia', vi.fn(() => ({ matches })));

  it('opens the first entry beside the list on a wide screen', async () => {
    phone(true);
    const w = await mountIt();
    expect(w.find('.rules-detail').exists()).toBe(true);
    expect(w.get('.rules-row.active').text()).toContain('Actions');
  });

  it('does not open any entry by itself on a phone: the list is what shows first, and a tap opens an entry', async () => {
    phone(false);
    const w = await mountIt();
    expect(names(w)).toEqual(['Actions', 'Free Actions', 'Movement']);
    expect(w.find('.rules-detail').exists()).toBe(false);
    expect(w.find('.rules-row.active').exists()).toBe(false);
    await w.findAll('.rules-row')[1].trigger('click');
    expect(w.get('.rules-detail').text()).toContain('Minor things.');
  });
});

describe("RulesView list of DC20's monsters", () => {
  it('puts the name in one column and what the monster is, line by line, in the other', async () => {
    const entries = [{ key: 'm/r', kind: 'creature', name: 'Wild Hunt Rider', subtitle: 'Medium Fey · Level 8 Skirmisher', homebrew: true, fields: [], body: '', tables: [] }];
    vi.stubGlobal('fetch', vi.fn(async (url) => {
      const path = url.replace('/api', '').split('?')[0];
      const body = path === '/content' ? { types: [{ id: 'monsters', label: 'Monsters', count: 1 }], packs: [], rules: [] } : path === '/content/monsters' ? { entries, intro: null } : null;
      return body ? { ok: true, status: 200, json: async () => structuredClone(body) } : { ok: false, status: 404, json: async () => ({ error: 'Not found' }) };
    }));
    const w = mount(RulesView, { props: { token: 't', mode: 'tables', jumpTo: { type: 'monsters', key: null }, hideTabs: true } });
    await flushPromises();
    expect(w.get('[data-test=row-side]').findAll('span').map((s) => s.text())).toEqual(['Homebrew', 'Medium Fey', 'Level 8 Skirmisher']);
  });
});

describe('RulesView tabs of a category', () => {
  const armor = (name, subtitle) => ({ key: `a/${name}`, name, subtitle, fields: [], body: '', tables: [] });
  const entries = [armor('Coat', 'Light Armor'), armor('Robe', 'Light Armor'), armor('Plate', 'Heavy Armor'), armor('Mail', 'Heavy Armor')];
  const intro = { body: 'Armor rules.', sections: [{ title: 'Light Armor', body: 'Leather and robes.' }, { title: 'Customized Armor', body: 'Two points.' }], tables: [] };

  async function mountArmor(key = null) {
    vi.stubGlobal('fetch', vi.fn(async (url) => {
      const path = url.replace('/api', '').split('?')[0];
      const body = path === '/content' ? { types: [{ id: 'armor', label: 'Armor', count: 4 }], packs: [], rules: [] } : path === '/content/armor' ? { entries, intro } : null;
      return body ? { ok: true, status: 200, json: async () => structuredClone(body) } : { ok: false, status: 404, json: async () => ({ error: 'Not found' }) };
    }));
    const w = mount(RulesView, { props: { token: 't', mode: 'tables', jumpTo: { type: 'armor', key }, hideTabs: true } });
    await flushPromises();
    return w;
  }
  const tabs = (w) => w.findAll('[data-test=view-tab]');

  it('has the Rules first, then a tab for each kind of card, then the section left', async () => {
    const w = await mountArmor();
    expect(tabs(w).map((b) => b.text())).toEqual(['Rules', 'Light Armor', 'Heavy Armor', 'Customized Armor']);
    expect(w.get('[data-test=own-text]').text()).toContain('Armor rules.');
    expect(names(w)).toEqual([]);
    await tabs(w)[1].trigger('click');
    expect(names(w)).toEqual(['Coat', 'Robe']);
    expect(w.find('[data-test=own-text]').exists()).toBe(false);
    await tabs(w)[2].trigger('click');
    expect(names(w)).toEqual(['Mail', 'Plate']);
    expect(w.get('.rules-detail-name').text()).toBe('Mail');
  });

  it('shows the section named like a group above the cards of its tab', async () => {
    const w = await mountArmor();
    await tabs(w)[1].trigger('click');
    expect(w.get('[data-test=group-info]').text()).toContain('Leather and robes.');
    await tabs(w)[2].trigger('click');
    expect(w.find('[data-test=group-info]').exists()).toBe(false);
  });

  it('gives the one section left a tab of its own, with no list beside it', async () => {
    const w = await mountArmor();
    await tabs(w)[3].trigger('click');
    expect(w.findAll('.rules-row')).toHaveLength(0);
    expect(w.get('.rules-detail').text()).toContain('Two points.');
  });

  it('opens on the tab of the card or section a link leads to', async () => {
    expect((await mountArmor('a/Plate')).get('[data-test=view-tab][aria-pressed=true]').text()).toBe('Heavy Armor');
    expect((await mountArmor('Customized Armor')).get('.rules-detail').text()).toContain('Two points.');
  });
});
