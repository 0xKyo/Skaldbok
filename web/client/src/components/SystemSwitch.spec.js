import { describe, expect, it, vi, beforeEach } from 'vitest';
import { flushPromises, mount } from '@vue/test-utils';
import SystemSwitch from './SystemSwitch.vue';

vi.mock('../api.js', () => ({
  apiGet: vi.fn(),
  apiSend: vi.fn(),
}));
import { apiGet, apiSend } from '../api.js';

describe('SystemSwitch', () => {
  beforeEach(() => {
    apiGet.mockReset();
    apiSend.mockReset();
  });

  it('lists the systems installed, with the one that runs picked, and switches to another', async () => {
    apiGet.mockResolvedValue({ active: 'dragonbane', systems: [{ id: 'dragonbane', name: 'Dragonbane' }, { id: 'dc20', name: 'DC20' }] });
    apiSend.mockResolvedValue({ active: 'dc20' });
    const reload = vi.fn();
    vi.stubGlobal('location', { ...window.location, reload });
    const w = mount(SystemSwitch, { props: { token: 'gm' } });
    await flushPromises();
    const select = w.find('[data-test="system-switch"]');
    expect(select.findAll('option').map((o) => o.text())).toEqual(['Dragonbane', 'DC20']);
    expect(select.element.value).toBe('dragonbane');
    await select.setValue('dc20');
    await flushPromises();
    expect(apiSend).toHaveBeenCalledWith('PUT', '/gm/system', 'gm', { id: 'dc20' });
    expect(reload).toHaveBeenCalled();
    vi.unstubAllGlobals();
  });

  it('shows nothing when there is only one system', async () => {
    apiGet.mockResolvedValue({ active: 'dragonbane', systems: [{ id: 'dragonbane', name: 'Dragonbane' }] });
    const w = mount(SystemSwitch, { props: { token: 'gm' } });
    await flushPromises();
    expect(w.find('[data-test="system-switch"]').exists()).toBe(false);
  });
});
