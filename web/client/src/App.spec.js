import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { flushPromises, mount } from '@vue/test-utils';
import App from './App.vue';
import me from './test/fixtures/me.json';
import content from './test/fixtures/content.json';
import spells from './test/fixtures/spells.json';

// A fake server: routes by path, checks the Bearer token.
function server(routes, goodToken = 'good-token') {
  return vi.fn(async (url, opts = {}) => {
    const token = (opts.headers?.Authorization ?? '').replace('Bearer ', '');
    if (token !== goodToken) return { ok: false, status: 401, json: async () => ({ error: 'This link is not valid.' }) };
    if (opts.method && opts.method !== 'GET') return { ok: true, status: 200, json: async () => ({ ok: true }) };
    const path = url.replace('/api', '');
    const body = routes[path.split('?')[0]];
    return body ? { ok: true, status: 200, json: async () => structuredClone(body) } : { ok: false, status: 404, json: async () => ({ error: 'Not found' }) };
  });
}

beforeEach(() => {
  localStorage.clear();
  window.history.replaceState(null, '', '/');
  vi.useFakeTimers({ toFake: ['setTimeout', 'clearTimeout'] });
});
afterEach(() => {
  vi.useRealTimers();
  vi.unstubAllGlobals();
});

describe('App', () => {
  it('without a personal link it explains what to do and asks the server nothing', async () => {
    const f = server({});
    vi.stubGlobal('fetch', f);
    const w = mount(App);
    await flushPromises();
    expect(w.find('[data-test=no-link]').exists()).toBe(true);
    expect(w.text()).toContain('personal link');
    expect(f).not.toHaveBeenCalled();
  });

  it('with the link it shows the sheet, and keeps the token in the address bar', async () => {
    vi.stubGlobal('fetch', server({ '/me': me }));
    window.history.replaceState(null, '', '/?t=good-token');
    const w = mount(App);
    await flushPromises();
    expect(w.get('[data-test=name]').element.value).toContain('Brenna');
    expect(w.find('[data-test=who]').exists()).toBe(false);   // the summary is gone from the header
    expect(window.location.search).toBe('?t=good-token');
    expect(localStorage.getItem('skaldbok.token')).toBe('good-token');
    expect(document.title).toBe('Skaldbok');
  });

  it('a link that does not work is forgotten and explained', async () => {
    vi.stubGlobal('fetch', server({ '/me': me }));
    localStorage.setItem('skaldbok.token', 'stale-token');
    const w = mount(App);
    await flushPromises();
    expect(w.find('[data-test=no-link]').exists()).toBe(true);
    expect(w.text()).toContain('not valid');
    expect(localStorage.getItem('skaldbok.token')).toBeNull();
  });

  it('switches between the sheet and the rules', async () => {
    vi.stubGlobal('fetch', server({ '/me': me, '/content': content, '/content/spells': spells }));
    localStorage.setItem('skaldbok.token', 'good-token');
    const w = mount(App);
    await flushPromises();
    const tabs = w.findAll('[role=tab]');
    expect(tabs.map((t) => t.text())).toEqual(['My character', 'Rules']);
    await tabs[1].trigger('click');
    await flushPromises();
    await w.findAll('.ref-item').find((i) => i.text().startsWith('Magic')).trigger('click');
    await flushPromises();
    expect(w.text()).toContain('Rime Ward');
    expect(w.text()).toContain('Homebrew · Frostmarch Tales');
    expect(w.text()).not.toContain('From:');
  });

  it('keeps showing the last data when the connection drops, and says so', async () => {
    const f = server({ '/me': me });
    vi.stubGlobal('fetch', f);
    localStorage.setItem('skaldbok.token', 'good-token');
    const w = mount(App);
    await flushPromises();
    f.mockImplementation(async () => { throw new TypeError('offline'); });
    await vi.advanceTimersByTimeAsync(3100);
    await flushPromises();
    expect(w.get('[data-test=name]').element.value).toContain('Brenna');
    expect(w.text()).toContain('offline');
  });

  it('refreshes by itself: a change the GM makes shows up', async () => {
    const changing = structuredClone(me);
    const f = server({ '/me': changing });
    vi.stubGlobal('fetch', f);
    localStorage.setItem('skaldbok.token', 'good-token');
    const w = mount(App);
    await flushPromises();
    expect(w.findAll('[data-test=meter-value]')[0].text()).toBe('10 / 13');
    changing.hp.current = 4;
    changing.doc.hp = 4;
    await vi.advanceTimersByTimeAsync(3100);
    await flushPromises();
    expect(w.findAll('[data-test=meter-value]')[0].text()).toBe('4 / 13');
  });
});
