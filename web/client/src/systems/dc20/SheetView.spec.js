import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { flushPromises, mount } from '@vue/test-utils';
import SheetView from './SheetView.vue';
import me from '../../test/fixtures/dc20-me.json';

// the fixture is what the server sent for an Elf Cleric at level 1, with 3 of 5 HP, Bleeding 2 and Athletics raised past the limit
const clone = () => structuredClone(me);


describe('DC20 SheetView', () => {
  it('shows who the character is', () => {
    const w = mount(SheetView, { props: { me: clone(), readonly: true } });
    expect(w.get('[data-test=name]').text()).toBe('Kael');
    expect(w.get('[data-test=identity]').text()).toContain('Elf');
    expect(w.get('[data-test=identity]').text()).toContain('Cleric');
  });

  it('shows the numbers the server worked out: attributes and their saves, defenses, checks', () => {
    const w = mount(SheetView, { props: { me: clone(), readonly: true } });
    expect(w.get('[data-test=attr-intelligence]').classes()).toContain('prime');
    expect(w.get('[data-test=attr-might]').text()).toContain('-2');
    expect(w.get('[data-test=def-pd]').text()).toContain('13');
    expect(w.get('[data-test=def-ad]').text()).toContain('12');
    expect(w.get('[data-test=save-dc]').text()).toBe('14');
  });

  it('shows the pools against their maximum, and SP only when the class has them', () => {
    const w = mount(SheetView, { props: { me: clone(), readonly: true } });
    expect(w.get('[data-test=pool-hp] [data-test=pool-now]').text()).toBe('3');
    expect(w.get('[data-test=pool-hp]').text()).toContain('/ 5');
    expect(w.get('[data-test=pool-hp]').text()).toContain("Death's Door -4");
    expect(w.find('[data-test=pool-mp]').exists()).toBe(true);
    expect(w.find('[data-test=pool-sp]').exists()).toBe(false);
  });

  it('marks the HP state as it drops', async () => {
    const w = mount(SheetView, { props: { me: clone(), readonly: true } });
    expect(w.find('[data-test=hp-state]').exists()).toBe(false);
    const low = clone();
    low.doc.hp = 0;
    await w.setProps({ me: low });
    expect(w.get('[data-test=hp-state]').text()).toBe("Death's Door");
  });

  it('lists every skill with its bonus, and flags the ones past the limit', () => {
    const w = mount(SheetView, { props: { me: clone() } });
    expect(w.findAll('[data-test^=skill-]').length).toBeGreaterThanOrEqual(12);
    expect(w.get('[data-test=skill-Athletics]').classes()).toContain('bad');
    expect(w.get('[data-test=skill-Athletics]').text()).toContain('+2');
    expect(w.findAll('[data-test=issue]')).toHaveLength(2);
  });

  it('shows the active conditions with their stacks, and all of them on request', async () => {
    const w = mount(SheetView, { props: { me: clone(), readonly: true } });
    expect(w.get('[data-test="cond-Bleeding"]').text()).toContain('2');
    expect(w.findAll('[data-test^=cond-]')).toHaveLength(1);
    await w.get('[data-test=conditions] h3 button').trigger('click');
    expect(w.findAll('[data-test^=cond-]')).toHaveLength(28);
  });

  it('shows the traits, spells and class features', () => {
    const w = mount(SheetView, { props: { me: clone(), readonly: true } });
    for (const name of ['Elven Will', 'Agile Explorer', 'Nimble']) expect(w.get('[data-test=traits]').text()).toContain(name);
    expect(w.get('[data-test=features]').text().length).toBeGreaterThan(0);
  });

  it('is not editable when read only, as the creator shows it', () => {
    const w = mount(SheetView, { props: { me: clone(), readonly: true } });
    expect(w.find('[data-test=long-rest]').exists()).toBe(false);
    expect(w.find('[data-test=level-select]').exists()).toBe(false);
  });

  describe('editing', () => {
    let calls;
    beforeEach(() => {
      vi.useFakeTimers({ toFake: ['setTimeout', 'clearTimeout'] });
      calls = [];
      vi.stubGlobal('fetch', vi.fn(async (url, opts = {}) => {
        const body = opts.body ? JSON.parse(opts.body) : null;
        calls.push({ method: opts.method ?? 'GET', path: url.replace('/api', ''), body });
        const fresh = clone();
        Object.assign(fresh.doc, body?.set ?? {});
        return { ok: true, status: 200, json: async () => fresh };
      }));
    });
    afterEach(() => {
      vi.useRealTimers();
      vi.unstubAllGlobals();
    });

    it('a Long Rest fills every pool and sends only what changed', async () => {
      const w = mount(SheetView, { props: { me: clone(), token: 'tok' } });
      await w.get('[data-test=long-rest]').trigger('click');
      expect(w.get('[data-test=pool-hp] [data-test=pool-now]').text()).toBe('5');
      await vi.advanceTimersByTimeAsync(500);
      await flushPromises();
      expect(calls).toHaveLength(1);
      expect(calls[0].method).toBe('PATCH');
      expect(calls[0].path).toBe('/me');
      expect(calls[0].body.set.hp).toBe(5);
      expect(w.emitted('updated')).toHaveLength(1);
    });

    it('changes the level from the badge', async () => {
      const w = mount(SheetView, { props: { me: clone(), token: 'tok', patchPath: '/gm/characters/x' } });
      await w.get('[data-test=level-select]').setValue('3');
      await vi.advanceTimersByTimeAsync(500);
      await flushPromises();
      expect(calls[0].path).toBe('/gm/characters/x');
      expect(calls[0].body.set.level).toBe(3);
    });
  });
});
