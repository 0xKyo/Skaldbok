// Where a thing of the Rules comes from, as its tag says it: what is not homebrew is Core. An imported pack is named beside it.
import { t } from '../i18n.js';

export function originLabel(item) {
  if (!item?.homebrew) return 'Core';
  const pack = item.pack && item.pack !== 'Homebrew' ? ` · ${item.pack}` : '';
  return `${t('Homebrew')}${pack}`;
}
