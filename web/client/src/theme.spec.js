import { afterEach, describe, expect, it } from 'vitest';
import { followSystem, loadTheme } from './theme.js';

const shown = () => document.documentElement.dataset.theme;

describe('the theme', () => {
  afterEach(() => { followSystem('dragonbane'); localStorage.clear(); });

  it('follows the game system, and is remembered for the next opening', () => {
    followSystem('dc20');
    expect(shown()).toBe('dc20');
    document.documentElement.dataset.theme = '';
    loadTheme();
    expect(shown()).toBe('dc20');
    followSystem('dragonbane');
    expect(shown()).toBe('dragonbane');
  });

  it('is Dragonbane\'s for any other system, and stays when the server does not say', () => {
    followSystem('dc20');
    followSystem(undefined);
    expect(shown()).toBe('dc20');
    followSystem('another');
    expect(shown()).toBe('dragonbane');
  });
});
