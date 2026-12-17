import { afterEach, describe, expect, it, vi } from 'vitest';
import { flushPromises, mount } from '@vue/test-utils';
import ItemEditor from './ItemEditor.vue';
import ItemActions from './ItemActions.vue';
import RulesView from './RulesView.vue';

const ok = (body) => ({ ok: true, status: 200, json: async () => body });
let calls = [];
function stub(item) {
  calls = [];
  vi.stubGlobal('fetch', vi.fn(async (url, init = {}) => {
    calls.push({ method: init.method ?? 'GET', url, body: init.body ? JSON.parse(init.body) : null });
    return ok((init.method ?? 'GET') === 'GET' ? item : { key: 'homebrew/spell/new' });
  }));
}
afterEach(() => vi.unstubAllGlobals());

const card = { key: 'core/spell/a', what: 'card', title: 'Spark', subtitle: '', fields: [{ label: 'Range', value: 'Touch' }], body: 'Zap.', sections: [], tables: [], props: { rank: '1' }, lists: {} };

describe('ItemEditor', () => {
  it('writes over the item with what the form holds', async () => {
    stub(card);
    const w = mount(ItemEditor, { props: { token: 't', itemKey: 'core/spell/a' } });
    await flushPromises();
    await w.get('[data-test=editor-body]').setValue('Boom.');
    await w.get('form').trigger('submit');
    await flushPromises();
    const put = calls.find((c) => c.method === 'PUT');
    expect(put.url).toBe('/api/gm/changes/item?key=core%2Fspell%2Fa');
    expect(put.body).toMatchObject({ title: 'Spark', body: 'Boom.', fields: card.fields, props: { rank: '1' } });
    expect(w.emitted('saved')).toHaveLength(1);
  });

  it('makes a new one, and asks for its name', async () => {
    stub(card);
    const w = mount(ItemEditor, { props: { token: 't', draft: { kind: 'spell' } } });
    await flushPromises();
    await w.get('form').trigger('submit');
    expect(w.find('[data-test=editor-error]').exists()).toBe(true);
    await w.get('[data-test=editor-title]').setValue('Gust');
    await w.get('form').trigger('submit');
    await flushPromises();
    expect(calls.at(-1)).toMatchObject({ method: 'POST', url: '/api/gm/changes/item', body: { kind: 'spell', title: 'Gust' } });
    expect(w.emitted('saved')[0]).toEqual(['homebrew/spell/new']);
  });

  it('a copy starts from the item, under another name', async () => {
    stub(card);
    const w = mount(ItemEditor, { props: { token: 't', draft: { kind: 'spell', from: 'core/spell/a' } } });
    await flushPromises();
    expect(w.get('[data-test=editor-title]').element.value).toBe('Spark (copy)');
  });
});

describe('ItemActions', () => {
  it('asks before removing', async () => {
    stub({});
    const w = mount(ItemActions, { props: { token: 't', itemKey: 'core/spell/a' } });
    await w.get('[data-test=item-remove]').trigger('click');
    expect(calls).toHaveLength(0);
    await w.get('[data-test=item-remove-yes]').trigger('click');
    await flushPromises();
    expect(calls[0]).toMatchObject({ method: 'DELETE', url: '/api/gm/changes/item?key=core%2Fspell%2Fa' });
    expect(w.emitted('changed')).toHaveLength(1);
  });
});

describe('who may change the Rules', () => {
  const open = async (gmPrefix) => {
    vi.stubGlobal('fetch', vi.fn(async (url) => ok(url.endsWith('/content')
      ? { types: [{ id: 'spells', kind: 'spell', label: 'Spells', count: 1 }], rules: [], system: { ruleset: 'dc20' } }
      : { entries: [{ key: 'homebrew/spell/a', name: 'Spark', homebrew: true, pack: 'Homebrew', fields: [], body: '' }] })));
    window.matchMedia = () => ({ matches: true });
    const w = mount(RulesView, { props: { token: 't', gmPrefix, jumpTo: { type: 'spells', key: null }, hideTabs: true } });
    await flushPromises();
    return w;
  };

  it('a player only reads, and sees what is Homebrew', async () => {
    const w = await open('');
    expect(w.find('[data-test=item-add]').exists()).toBe(false);
    expect(w.find('[data-test=item-edit]').exists()).toBe(false);
    expect(w.get('[data-test=source-chip]').text()).toBe('Homebrew');
  });

  it('the GM can add, edit and remove', async () => {
    const w = await open('/gm');
    for (const what of ['item-add', 'item-edit', 'item-copy', 'item-remove']) expect(w.find(`[data-test=${what}]`).exists()).toBe(true);
    await w.get('[data-test=item-add]').trigger('click');
    await flushPromises();
    expect(w.find('[data-test=item-editor]').exists()).toBe(true);
  });
});
