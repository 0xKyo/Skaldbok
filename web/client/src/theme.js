// The look of the page follows the game system that runs: DC20's colors for DC20, Dragonbane's otherwise. Only colors change
// (style.css). The last one is remembered in this browser, so the page does not open in the wrong one while it asks the server.
const KEY = 'skaldbok.theme';

function apply(id) {
  document.documentElement.dataset.theme = id === 'dc20' ? 'dc20' : 'dragonbane';
}

// The server said which system runs (a server that does not say changes nothing).
export function followSystem(id) {
  if (!id) return;
  apply(id);
  try { localStorage.setItem(KEY, document.documentElement.dataset.theme); } catch { /* private mode */ }
}

export function loadTheme() {
  let saved = null;
  try { saved = localStorage.getItem(KEY); } catch { /* no storage */ }
  apply(saved);
}
