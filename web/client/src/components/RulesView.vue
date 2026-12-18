<script setup>
import { computed, onMounted, ref, watch } from 'vue';
import { apiGet } from '../api.js';
import { locale, t } from '../i18n.js';
import AddItem from './AddItem.vue';
import DataTable from './DataTable.vue';
import ItemActions from './ItemActions.vue';
import ItemEditor from './ItemEditor.vue';
import NpcCreator from './NpcCreator.vue';
import PinButton from './PinButton.vue';
import RuleText from './RuleText.vue';
import IntroBlocks from './IntroBlocks.vue';
import { originLabel } from '../lib/origin.js';
import TextBlocks from './TextBlocks.vue';
import { tablesMarkedIn, unplacedTables } from '../lib/ruletables.js';
import { cardViewFor } from '../systems/index.js';

const props = defineProps({
  token: { type: String, required: true },
  jumpTo: { type: Object, default: null }, // {key, type}
  mode: { type: String, default: 'tables' }, // 'tables' | 'rules'
  gmPrefix: { type: String, default: '' },   // '/gm' when used in GM view, '' for player
  hideTabs: { type: Boolean, default: false }, // GM sidebar already picks the category
});
const emit = defineEmits(['follow-key', 'seen', 'changed']);

// ---- the GM's changes: edit, copy, remove and add (the players only read) ----
const canEdit = computed(() => props.gmPrefix === '/gm');
const editing = ref(null);     // {key}: writing over it; {draft}: making a new one; null: reading
const chapterKey = ref('');    // the rule of the chapter open: what a new rule of it hangs from
const chapterEdited = ref(false);
// the category itself was removed or restored: there may be no page to show any more
async function chapterChanged() {
  emit('changed');
  summary.value = await apiGet(`${props.gmPrefix}/content`, props.token);
  if (summary.value.rules?.some((r) => r.key === type.value)) await load();
  else { entries.value = []; selected.value = null; intro.value = null; chapterKey.value = ''; }
}
// the kinds Dragonbane has a form of its own for
const FORMS = ['spells', 'abilities', 'skills', 'kin', 'professions', 'weapons', 'armor', 'gear'];
function newDraft() {
  if (props.mode === 'rules') {
    return { kind: 'rule', parent: chapterKey.value, tab: grouped.value ? groupNames.value[groupTab.value] : '' };
  }
  const kind = summary.value?.types?.find((x) => x.id === type.value)?.kind;
  const own = summary.value?.system?.ruleset === 'dragonbane' && FORMS.includes(type.value);
  return { kind, section: own ? type.value : '' };
}
const canAdd = computed(() => canEdit.value && !isIntroOnly.value && (props.mode === 'rules' ? !!chapterKey.value : !!summary.value?.types?.some((x) => x.id === type.value && x.kind)));
const keyOfItem = (e) => (isIntroOnly.value ? `intro/${summary.value?.types?.find((x) => x.id === type.value)?.kind}` : e.key);
async function changed(key) {
  editing.value = null;
  const keep = key ?? selected.value?.key ?? null;
  emit('changed');
  try {
    summary.value = await apiGet(`${props.gmPrefix}/content`, props.token);
  } catch { /* the list says what is wrong */ }
  pendingKey = keep;
  await load();
}

const summary = ref(null);
const type = ref(props.jumpTo?.type ?? (props.mode === 'rules' ? '' : 'spells'));
const entries = ref([]);
const intro = ref(null);      // {body, sections} — for inline-intro types
const loading = ref(false);
const error = ref('');
const selected = ref(null);
let pendingKey = props.jumpTo?.key ?? null;
let request = 0;

const showDetail = computed(() => selected.value !== null);
// a card its system draws its own way (a DC20 monster's stat block); the rest, as fields and text
const cardView = computed(() => (selected.value?.kind ? cardViewFor(summary.value?.system?.ruleset, selected.value.kind) : null));

// a monster's subtitle in two lines: what it is, then its level and role (with its tier, when it has one)
function sideLines(e) {
  const [what, ...rest] = (e.subtitle ?? '').split(' · ');
  return [what, rest.join(' · ')].filter(Boolean);
}

// what the 📌 button puts on the master's board: the entry open now, as it is on screen
function pinSelected() {
  const e = selected.value;
  if (!e) return null;
  const title = e.step ? `${e.step}. ${e.name ?? e.title}` : (e.name ?? e.title);
  return {
    type: e.fields?.length ? 'card' : 'rule',
    key: e.key,
    title,
    data: { subtitle: e.subtitle ?? '', fields: e.fields ?? [], body: e.body ?? '', sections: e.sections ?? [], tables: e.tables ?? [], includes: e.includes ?? [] },
  };
}
watch(selected, (e) => emit('seen', e?.key ?? null));       // the page you are on, for going back to it

// Side by side (wide screens) the list always has something open beside it: the first entry. On a phone the list and the entry take turns,
// so nothing is opened by itself: the list is what you see first.
const sideBySide = () => (typeof window.matchMedia === 'function' ? window.matchMedia('(min-width: 640px)').matches : true);
const firstOf = (list) => (sideBySide() ? (list[0] ?? null) : null);

// The rule chapter object for the currently selected type (null in Tables mode — only active in Rules mode)
const currentChapter = computed(() =>
  props.mode === 'rules'
    ? (summary.value?.rules?.find((r) => r.key === type.value) ?? null)
    : null,
);
const isRulesChapter = computed(() => currentChapter.value !== null);
// An intro-only chapter surfaces a content type's intro as a rules chapter
const isIntroOnly = computed(() => currentChapter.value?.introOnly === true);

// In Tables mode a type's intro is always shown above the list, except spells, skills and gear: theirs lives in the "General Info" tab.
const rulesIntroTypes = ['spells', 'skills', 'gear'];
const showInlineIntro = computed(() =>
  intro.value !== null && (props.mode === 'rules' ? !isIntroOnly.value : !rulesIntroTypes.includes(type.value)),
);

const introAsked = computed(() => !!props.jumpTo?.key
  && (intro.value?.sections ?? []).some((s) => [s.title, s.canon].some((n) => n?.toLowerCase() === props.jumpTo.key.toLowerCase())));
const paragraphs = computed(() =>
  selected.value ? (selected.value.body ?? '').split('\n').filter((p) => p.trim() !== '') : [],
);
const selectedSections = computed(() => selected.value?.sections ?? []);

// ---- the tabs above a category's list: its cards by what their subtitle says they are (Light and Heavy Armor...), and its General Info
const viewTab = ref(0);
const infoRow = ref(0);
const fileOrder = ref([]);     // the cards as the server sends them
const groupOf = (e) => (e.subtitle ?? '').split(' · ')[0];
// only where it makes a few groups of several cards each, and every card is in one
const cardGroups = computed(() => {
  if (props.mode === 'rules' || isIntroOnly.value) return [];
  const all = fileOrder.value.map(groupOf);
  const names = [...new Set(all)];
  if (all.some((g) => !g) || names.length < 2 || names.length > 16 || all.length < 2 * names.length) return [];
  const together = all.filter((g, i) => g !== all[i - 1]).length === names.length;     // the file already has them one after another
  return together ? names : names.sort((a, b) => a.localeCompare(b, locale()));
});
const infoRows = computed(() => {
  if (props.mode === 'rules' || !showInlineIntro.value) return [];
  const { body = '', sections = [], tables = [] } = intro.value;
  const inSections = sections.flatMap((s) => tablesMarkedIn(s.body, tables));
  // (a section named like one of the groups is that group's: it is shown in its tab, not here)
  const rows = sections.filter((s) => !cardGroups.value.includes(s.title)).map((s) => ({ title: s.title, canon: s.canon, body: s.body, tables: tablesMarkedIn(s.body, tables) }));
  const own = tables.filter((tb) => !inSections.includes(tb));
  // (with group tabs, the category's own text has the first of them, "Rules")
  if ((body || own.length) && !cardGroups.value.length) rows.unshift({ title: t('General'), body, tables: own });
  return rows;
});
const groupInfo = computed(() => {
  const name = currentGroup.value;
  const found = props.mode !== 'rules' && name ? (intro.value?.sections ?? []).find((s) => s.title === name) : null;
  return found ? { body: found.body, sections: [], tables: tablesMarkedIn(found.body, intro.value.tables ?? []) } : null;
});
const ownText = computed(() => {
  if (!cardGroups.value.length || !showInlineIntro.value) return null;
  const { body = '', sections = [], tables = [] } = intro.value;
  const inSections = sections.flatMap((s) => tablesMarkedIn(s.body, tables));
  const own = tables.filter((tb) => !inSections.includes(tb));
  return body || own.length ? { body, sections: [], tables: own } : null;
});
// the Rules tab, when there is one, goes before the groups
const before = computed(() => (ownText.value ? 1 : 0));
const onRules = computed(() => before.value === 1 && viewTab.value === 0);
const currentGroup = computed(() => cardGroups.value[viewTab.value - before.value]);
const viewTabs = computed(() => {
  const what = summary.value?.types?.find((x) => x.id === type.value)?.label ?? '';
  const cards = cardGroups.value.length ? cardGroups.value : [t('All {what}', { what: what.toLowerCase() })];
  // one thing left to say has a tab of its own name; several share a "General Info" with a list
  const info = infoRows.value.length === 1 ? infoRows.value[0].title : t('General Info');
  const list = [...(ownText.value ? [t('Rules')] : []), ...cards, ...(infoRows.value.length ? [info] : [])];
  return list.length > 1 ? list : [];
});
const onInfo = computed(() => infoRows.value.length > 0 && viewTab.value === viewTabs.value.length - 1);
const shownInfo = computed(() => infoRows.value[infoRow.value] ?? infoRows.value[0] ?? null);
const showTabOf = (e) => { if (cardGroups.value.length) viewTab.value = before.value + Math.max(0, cardGroups.value.indexOf(groupOf(e))); };
watch(viewTab, () => {
  if (!onInfo.value && !onRules.value && cardGroups.value.length && !shownEntries.value.includes(selected.value)) selected.value = firstOf(shownEntries.value);
});

const byTitle = (a, b) => (a.title ?? '').localeCompare(b.title ?? '', locale(), { sensitivity: 'base', numeric: true });   // (Step 2 before Step 10)
const shownEntries = computed(() => {
  if (cardGroups.value.length) return entries.value.filter((e) => groupOf(e) === currentGroup.value);
  const tabList = grouped.value ? entries.value.filter((e) => e.tab === groupNames.value[groupTab.value]) : entries.value;
  return grouped.value ? [...tabList].sort(byTitle) : tabList;      // (the entries of a category and of a chapter are already in their order: see load)
});

// Chapters with `layout: groups` (World): each rule says which `tab` it belongs to; a tab lists its rules with the text of the chosen one beside them.
const grouped = computed(() => props.mode === 'rules' && layout.value === 'groups' && entries.value.some((e) => e.tab));
const groupNames = computed(() => [...new Set(entries.value.map((e) => e.tab).filter(Boolean))]);
const groupTab = ref(0);
watch(groupTab, () => {
  if (!shownEntries.value.includes(selected.value)) selected.value = firstOf(shownEntries.value);   // a new tab shows its first rule (not on a phone)
});

// Chapters with `layout: tabs` (Actions): every entry is a tab, and the rows of its table are the list, with each row's info beside it.
const layout = ref('');
const tabbed = computed(() => props.mode === 'rules' && layout.value === 'tabs' && entries.value.length > 0);
const tab = ref(0);
const row = ref(null);
const activeEntry = computed(() => (tabbed.value ? entries.value[tab.value] ?? null : null));
const activeTable = computed(() => activeEntry.value?.tables?.[0] ?? null);
// a tab of plain text (General Info): it has no table, or it has named sections (its tables are placed inside its text)
const textTab = computed(() => !!activeEntry.value && (!activeTable.value || (activeEntry.value.sections ?? []).length > 0));
const shownRows = computed(() =>
  [...(activeTable.value?.rows ?? [])].sort((a, b) => a.cells[0].localeCompare(b.cells[0], locale(), { sensitivity: 'base' })));   // A to Z
const paragraphsOf = (text) => (text ?? '').split('\n').filter((l) => l.trim());
watch(shownRows, () => {
  if (!tabbed.value) return;
  if (!shownRows.value.includes(row.value)) row.value = shownRows.value[0] ?? null;
}, { immediate: true });

async function load() {
  selected.value = null;
  intro.value = null;
  layout.value = '';
  chapterKey.value = '';
  editing.value = null;
  groupTab.value = 0;
  tab.value = 0;
  row.value = null;
  viewTab.value = 0;
  infoRow.value = 0;
  fileOrder.value = [];
  if (!type.value) return;
  const mine = ++request;
  loading.value = true;
  try {
    let res;
    if (isIntroOnly.value) {
      // Fetch the content type's data and use its intro as the entry list
      res = await apiGet(`${props.gmPrefix}/content/${type.value}`, props.token);
      const introData = res.intro;
      const sects = [];
      const flags = { edited: introData?.edited };
      const all = introData?.tables ?? [];
      const unplaced = unplacedTables([introData?.body, ...(introData?.sections ?? []).map((s) => s.body)], all);
      if (introData?.body) sects.push({ key: '__body__', title: currentChapter.value.title, body: introData.body, sections: [], tables: [...tablesMarkedIn(introData.body, all), ...unplaced], ...flags });
      for (let i = 0; i < (introData?.sections?.length ?? 0); i++) {
        const s = introData.sections[i];
        sects.push({ key: `__sec__${i}`, title: s.title, canon: s.canon, body: s.body, sections: [], tables: tablesMarkedIn(s.body, all), ...flags });
      }
      entries.value = sects;
      if (entries.value.length) {
        selected.value = pendingKey
          ? (entries.value.find((e) => e.key === pendingKey || e.title?.toLowerCase() === pendingKey || e.canon?.toLowerCase() === pendingKey) ?? firstOf(entries.value))
          : firstOf(entries.value);
        pendingKey = null;
      }
    } else if (isRulesChapter.value) {
      res = await apiGet(`${props.gmPrefix}/rules/${type.value}`, props.token);
      // A to Z, unless the order carries meaning: numbered steps, the tabs of a layout: tabs chapter; in a groups chapter each tab is sorted
      const raw = res.rules ?? [];
      entries.value = res.layout || raw.some((e) => e.step) ? raw : [...raw].sort(byTitle);
      intro.value = res.intro ?? null;
      layout.value = res.layout ?? '';
      chapterKey.value = res.rootKey ?? '';
      chapterEdited.value = !!res.intro?.edited;
      if (entries.value.length) {
        selected.value = pendingKey
          ? (entries.value.find((e) => e.key === pendingKey || e.title?.toLowerCase() === pendingKey || e.canon?.toLowerCase() === pendingKey) ?? firstOf(entries.value))
          : firstOf(entries.value);
        pendingKey = null;
      }
    } else {
      res = await apiGet(`${props.gmPrefix}/content/${type.value}`, props.token);
      // A to Z, ignoring case; a search keeps the server's order (best match first)
      entries.value = [...res.entries].sort((a, b) => (a.name ?? '').localeCompare(b.name ?? '', locale(), { sensitivity: 'base' }));
      intro.value = res.intro ?? null;
      fileOrder.value = res.entries;
      const wanted = pendingKey && entries.value.find((e) => e.key === pendingKey);
      const section = pendingKey && !wanted ? infoRows.value.findIndex((s) => [s.title, s.canon].some((n) => n?.toLowerCase() === pendingKey.toLowerCase())) : -1;
      if (entries.value.length) {
        selected.value = wanted || firstOf(shownEntries.value);
        if (wanted) showTabOf(wanted);
      }
      const group = pendingKey === null ? -1 : cardGroups.value.findIndex((g) => g.toLowerCase() === pendingKey.toLowerCase());
      if (group >= 0) viewTab.value = before.value + group;   // (a section that is in a group's tab)
      if (section >= 0) {                      // a link to a section of the General Info: that tab, on that section
        infoRow.value = section;
        viewTab.value = viewTabs.value.length - 1;
      }
      pendingKey = null;
    }
    if (grouped.value && selected.value) groupTab.value = Math.max(0, groupNames.value.indexOf(selected.value.tab));   // open on the tab of the wanted rule
    error.value = '';
  } catch (e) {
    if (mine === request) error.value = e.message;
  } finally {
    if (mine === request) loading.value = false;
  }
}

// Follow a [[link]] — search current entries, then try other chapters
async function followLink(key) {
  // 1. Try current entries (title match)
  // (a link of a translated text names its target in English: the entry's "canon")
  const found = entries.value.find(
    (e) => (e.title ?? e.name ?? '').toLowerCase() === key || (e.canon ?? '').toLowerCase() === key || e.key === key || e.key?.split('/').pop() === key,
  );
  if (found) {
    if (grouped.value) groupTab.value = Math.max(0, groupNames.value.indexOf(found.tab));
    showTabOf(found);
    selected.value = found;
    return;
  }

  if (props.mode === 'rules') {
    // 2. Try other rules chapters
    const chapters = summary.value?.rules ?? [];
    for (const ch of chapters) {
      if (ch.key === type.value) continue;
      try {
        let res;
        if (ch.introOnly) {
          res = await apiGet(`${props.gmPrefix}/content/${ch.key}`, props.token);
          const intro = res.intro;
          const sects = [];
          if (intro?.body) sects.push({ key: '__body__', title: ch.title, body: intro.body });
          (intro?.sections ?? []).forEach((s, i) => sects.push({ key: `__sec__${i}`, title: s.title, canon: s.canon, body: s.body }));
          const hit = sects.find((e) => e.title?.toLowerCase() === key || e.canon?.toLowerCase() === key);
          if (hit) { type.value = ch.key; return; }
        } else {
          res = await apiGet(`${props.gmPrefix}/rules/${ch.key}`, props.token);
          const hit = (res.rules ?? []).find(
            (e) => (e.title ?? '').toLowerCase() === key || (e.canon ?? '').toLowerCase() === key || e.key?.split('/').pop() === key,
          );
          if (hit) { type.value = ch.key; pendingKey = hit.key; return; }
        }
      } catch { /* skip */ }
    }
  }

  // 3. Whatever else the text can lead to (a keyword, an entry of another page, a rule of another chapter...): the server says where
  try {
    const target = await apiGet(`${props.gmPrefix}/link?ref=${encodeURIComponent(key)}`, props.token);
    if (target.type !== 'none') return emit('follow-key', target);
  } catch { /* nothing to open */ }
  // 4. Bubble up to parent (App may switch tabs)
  emit('follow-key', key);
}

onMounted(async () => {
  try {
    summary.value = await apiGet(`${props.gmPrefix}/content`, props.token);
    if (props.mode === 'rules' && !type.value && summary.value?.rules?.length) {
      type.value = summary.value.rules[0].key;
    }
  } catch (e) {
    error.value = e.message;
  }
  load();
});

watch(type, load);
watch(
  () => props.jumpTo,
  (j) => {
    if (!j) return;
    pendingKey = j.key;
    if (type.value !== j.type) {
      type.value = j.type;
    } else {
      load();
    }
  },
);
</script>

<template>
  <section :aria-label="t('Rules')" class="rules-root">
    <!-- toolbar: the sections of the page, and (outside the Reference) the type tabs; the search bar belongs to the Reference -->
    <div class="rules-bar">
      <div v-if="grouped" class="subtabs" role="group" :aria-label="t('Sections')">
        <button v-for="(g, i) in groupNames" :key="g" :aria-pressed="groupTab === i" data-test="group-tab" @click="groupTab = i">{{ g }}</button>
      </div>
      <div v-if="tabbed" class="subtabs" role="group" :aria-label="t('Sections')">
        <button v-for="(e, i) in entries" :key="e.key" :aria-pressed="tab === i" data-test="chapter-tab" @click="tab = i">{{ e.title }}</button>
      </div>
      <div v-if="viewTabs.length" class="subtabs" role="group" :aria-label="t('Sections')">
        <button v-for="(g, i) in viewTabs" :key="g" :aria-pressed="viewTab === i" data-test="view-tab" @click="viewTab = i">{{ g }}</button>
      </div>
      <div v-if="summary && !hideTabs" class="subtabs" role="group" :aria-label="t('Kind')">
        <template v-if="mode === 'tables'">
          <button v-for="ty in summary.types" :key="ty.id" :aria-pressed="type === ty.id" @click="type = ty.id">
            {{ ty.label }} <span class="small">{{ ty.count }}</span>
          </button>
        </template>
        <template v-else>
          <button
            v-for="r in summary.rules"
            :key="r.key"
            :aria-pressed="type === r.key"
            class="rules-chapter-tab"
            @click="type = r.key"
          >
            {{ r.title }}
          </button>
        </template>
      </div>
    </div>

    <p v-if="error" class="error">{{ error }}</p>

    <div v-if="canEdit" class="gm-bar">
      <button v-if="canAdd && !editing" type="button" class="gm-btn" data-test="item-add" @click="editing = { draft: newDraft() }">+ {{ t('Add') }}</button>
      <button v-if="mode !== 'rules' && showInlineIntro && intro.key && !editing" type="button" class="gm-btn" data-test="intro-edit" @click="editing = { key: intro.key }">{{ t('Edit intro') }}</button>
      <span v-if="chapterKey && !editing" class="chapter-tools" data-test="chapter-tools">
        <span class="muted">{{ t('This category') }}:</span>
        <ItemActions :token="token" :item-key="chapterKey" :edited="chapterEdited" :copy="false" @edit="editing = { key: chapterKey }" @changed="chapterChanged" />
      </span>
      <ItemActions v-if="tabbed && activeEntry && !editing" :token="token" :item-key="activeEntry.key" :edited="activeEntry.edited" :copy="false" @edit="editing = { key: activeEntry.key }" @changed="changed()" />
    </div>
    <ItemEditor v-if="editing?.key" :key="editing.key" :token="token" :item-key="editing.key" @saved="changed" @cancel="editing = null" />
    <AddItem v-else-if="editing?.draft" :token="token" :draft="editing.draft" @saved="changed" @cancel="editing = null" />

    <!-- inline intro for abilities / professions: full width above list and detail -->
    <!-- the intro above a list starts folded, so the list is in sight; a link to one of its sections opens it -->
    <details v-if="showInlineIntro && mode === 'rules'" :key="type" class="inline-intro panel" :open="introAsked" data-test="folded-intro">
      <summary>{{ t('General Info') }}</summary>
      <IntroBlocks :intro="intro" fold :asked="jumpTo?.key ?? ''" @follow="followLink" />
    </details>

    <div v-if="groupInfo && !editing" class="inline-intro panel" data-test="group-info">
      <IntroBlocks :key="viewTab" :intro="groupInfo" @follow="followLink" />
    </div>

    <!-- tabbed chapter: the tab's own text as its intro, then the rows of its table with the info of the chosen one beside them -->
    <article v-if="textTab" class="rules-detail panel general-info" data-test="tab-text">
      <TextBlocks :text="activeEntry.body" :tables="activeEntry.tables" @follow="followLink" />
      <template v-for="(s, si) in activeEntry.sections" :key="si">
        <h3 class="rules-section-title">{{ s.title }}</h3>
        <TextBlocks :text="s.body" :tables="activeEntry.tables" @follow="followLink" />
      </template>
    </article>
    <template v-else-if="tabbed && activeEntry && !textTab">
      <details v-if="paragraphsOf(activeEntry.body).some((l) => !l.trim().startsWith('{{table:'))" :key="activeEntry.key" class="inline-intro panel">
        <summary>{{ t('General Info') }}</summary>
        <TextBlocks :text="activeEntry.body" intro @follow="followLink" />
      </details>
      <div class="rows-layout">
        <nav class="rules-list" :aria-label="t('Entries')">
          <p v-if="!shownRows.length" class="muted" style="padding: 8px 12px;">{{ t('Nothing found.') }}</p>
          <button v-for="(r, i) in shownRows" :key="i" class="rules-row" :class="{ active: row === r }" data-test="table-row" @click="row = r">
            <span class="rules-row-name">{{ r.cells[0] }}</span>
          </button>
        </nav>
        <article v-if="row" class="rules-detail panel">
          <h2 class="rules-detail-name">{{ row.cells[0] }}</h2>
          <template v-for="(cell, ci) in row.cells.slice(1)" :key="ci">
            <h3 v-if="ci > 0 && cell" class="rules-section-title">{{ activeTable.columns[ci + 1] }}</h3>
            <TextBlocks :text="cell" @follow="followLink" />
          </template>
        </article>
      </div>
    </template>

    <!-- the Rules of a category with group tabs: what holds for all of them -->
    <article v-else-if="onRules" v-show="!editing" class="rules-detail panel" data-test="own-text">
      <IntroBlocks :key="type" :intro="ownText" @follow="followLink" />
    </article>

    <!-- the General Info of a category: its sections as the list, the text of the chosen one beside it -->
    <div v-else-if="onInfo" v-show="!editing" :class="{ 'rows-layout': infoRows.length > 1 }" data-test="info">
      <nav v-if="infoRows.length > 1" class="rules-list" :aria-label="t('Entries')">
        <button v-for="(s, i) in infoRows" :key="s.title + i" class="rules-row" :class="{ active: shownInfo === s }" data-test="info-row" @click="infoRow = i">
          <span class="rules-row-name">{{ s.title }}</span>
        </button>
      </nav>
      <article v-if="shownInfo" class="rules-detail panel">
        <h2 class="rules-detail-name">{{ shownInfo.title }}</h2>
        <IntroBlocks :key="infoRow" :intro="{ body: shownInfo.body, sections: [], tables: shownInfo.tables }" @follow="followLink" />
      </article>
    </div>

    <!-- list + detail layout -->
    <div v-else v-show="!editing" class="rules-layout" :class="{ 'detail-open': showDetail }">

      <!-- left: the list -->
      <nav class="rules-list" :aria-label="t('Entries')">
        <p v-if="!loading && !shownEntries.length" class="muted" style="padding: 8px 12px;">{{ t('Nothing found.') }}</p>
        <button
          v-for="e in shownEntries"
          :key="e.key"
          class="rules-row"
          :class="{ active: selected?.key === e.key }"
          @click="selected = e"
        >
          <span class="rules-row-name">{{ e.step ? `${e.step}. ${e.name ?? e.title}` : (e.name ?? e.title) }}</span>
          <!-- a monster has too much to say for one line: the name in one column, what it is stacked in the other -->
          <span v-if="e.kind === 'creature'" class="rules-row-side" data-test="row-side">
            <span v-if="e.homebrew" class="rules-row-hb" data-test="row-homebrew">{{ t('Homebrew') }}</span>
            <span v-for="(line, li) in sideLines(e)" :key="li" class="rules-row-sub">{{ line }}</span>
          </span>
          <template v-else>
            <span v-if="e.homebrew" class="rules-row-hb" data-test="row-homebrew">{{ t('Homebrew') }}</span>
            <span v-if="e.subtitle && e.kind !== 'class' && !cardGroups.includes(e.subtitle)" class="rules-row-sub">{{ e.subtitle }}</span>
          </template>
        </button>
      </nav>

      <!-- right: the detail -->
      <article v-if="selected" class="rules-detail panel">
        <button class="rules-back link" @click="selected = null">← {{ t('Back') }}</button>

        <div class="rules-detail-head">
          <h2 class="rules-detail-name">{{ selected.step ? `${selected.step}. ${selected.name ?? selected.title}` : (selected.name ?? selected.title) }}</h2>
          <div class="chips" style="margin-top: 4px;">
            <PinButton :snapshot="pinSelected" />
            <span class="chip" :class="{ homebrew: selected.homebrew }" data-test="source-chip">{{ originLabel(selected) }}</span>
            <span v-if="selected.edited" class="chip homebrew" data-test="edited-chip">{{ t('Edited') }}</span>
            <span v-if="selected.subtitle" class="chip">{{ selected.subtitle }}</span>
            <ItemActions v-if="canEdit && selected.key && selected.found !== false" :token="token" :item-key="keyOfItem(selected)" :edited="selected.edited" :copy="!isIntroOnly"
              @edit="editing = { key: keyOfItem(selected) }" @copy="editing = { draft: { ...newDraft(), section: '', from: selected.key } }" @changed="changed()" />
          </div>
        </div>

        <p v-if="selected.found === false" class="muted">
          {{ t('This entry is no longer in the loaded content; only its name is known.') }}
        </p>
        <component :is="cardView" v-if="cardView" :entry="selected" :token="token" :gm-prefix="gmPrefix" @follow="followLink" />
        <template v-else>
        <dl v-if="selected.fields?.length" class="fields" style="margin: 10px 0;">
          <template v-for="f in selected.fields" :key="f.label">
            <dt>{{ f.label }}</dt>
            <dd><RuleText :text="f.value" @follow="followLink" /></dd>
          </template>
        </dl>
        <TextBlocks :text="selected.body" :tables="selected.tables" :includes="selected.includes" @follow="followLink" />
        <template v-for="(s, si) in selectedSections" :key="si">
          <h3 class="rules-section-title">{{ s.title }}</h3>
          <TextBlocks :text="s.body" :tables="selected.tables" :includes="selected.includes" @follow="followLink" />
        </template>
        <DataTable v-for="tb in unplacedTables([selected.body, ...selectedSections.map((s) => s.body)], selected.tables)" :key="tb.title" :table="tb" />
        </template>
        <NpcCreator v-if="selected.tool === 'npc-creator'" :token="token" :gm-prefix="gmPrefix" />
      </article>

      <div v-else-if="!loading && shownEntries.length === 0" class="rules-detail panel muted" style="display:flex;align-items:center;justify-content:center;">
        {{ t('Nothing found.') }}
      </div>
    </div>
  </section>
</template>

<style scoped>
.rules-root { display: flex; flex-direction: column; gap: 10px; }

.gm-bar { display: flex; gap: 8px; flex-wrap: wrap; align-items: center; }
.gm-bar:empty { display: none; }
.gm-btn { font: inherit; font-size: 0.82rem; font-weight: 600; padding: 3px 14px; border: 1px solid var(--green-dark); border-radius: 20px; background: none; color: var(--green-dark); cursor: pointer; }
.gm-btn:hover { background: var(--green-dark); color: var(--on-accent); }
.chapter-tools { display: inline-flex; gap: 6px; align-items: center; font-size: 0.78rem; margin-left: auto; }
.rules-row-hb { font-size: 0.65rem; font-style: italic; opacity: 0.75; margin-left: auto; padding-left: 6px; }

.rules-bar { display: flex; flex-direction: column; gap: 8px; }

.rules-chapter-tab { font-style: italic; }

/* Intro, always open above the list */
.inline-intro { margin-bottom: 10px; }
.inline-intro > summary { cursor: pointer; font-weight: 600; color: var(--green-dark); }
.inline-intro[open] > summary { margin-bottom: 6px; }

/* tabbed chapter: list and info always shown together (stacked on a phone) */
.rows-layout { display: grid; grid-template-columns: 1fr; gap: 10px; }
@media (min-width: 640px) {
  .rows-layout { grid-template-columns: minmax(200px, 300px) 1fr; align-items: start; }
}

/* list + detail side-by-side on wide screens */
.rules-layout { display: grid; grid-template-columns: 1fr; gap: 10px; }

@media (min-width: 640px) {
  .rules-layout { grid-template-columns: minmax(200px, 300px) 1fr; align-items: start; }
  .rules-back { display: none !important; }
}

/* on mobile, switch between list and detail */
@media (max-width: 639px) {
  .rules-layout .rules-list  { display: block; }
  .rules-layout .rules-detail { display: none; }
  .rules-layout.detail-open .rules-list  { display: none; }
  .rules-layout.detail-open .rules-detail { display: block; }
  .rules-back { display: inline-block; margin-bottom: 10px; }
}

.rules-list {
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: var(--cream);
  overflow: hidden;
  position: sticky;
  top: 0;
  max-height: calc(100vh - 12rem);
  overflow-y: auto;
}

.rules-row {
  display: flex;
  justify-content: space-between;
  align-items: baseline;
  gap: 6px;
  width: 100%;
  padding: 9px 12px;
  border: 0;
  border-bottom: 1px solid var(--line);
  background: none;
  font: inherit;
  color: var(--ink);
  cursor: pointer;
  text-align: left;
}
.rules-row:last-child { border-bottom: 0; }
.rules-row:hover { background: var(--parchment); }
.rules-row.active { background: var(--green-dark); color: var(--on-accent); }
.rules-row.active .rules-row-sub { color: var(--on-accent-soft); }

.rules-row-name { font-weight: 600; }
.rules-row-sub { font-size: 0.8rem; color: var(--muted); white-space: nowrap; flex-shrink: 0; }
.rules-row-side { display: flex; flex-direction: column; align-items: flex-end; flex-shrink: 0; line-height: 1.35; }

.rules-detail { max-height: calc(100vh - 12rem); overflow-y: auto; }
.rules-detail-head { margin-bottom: 8px; }
.rules-detail-name { font-size: 1.1rem; color: var(--green-dark); text-transform: uppercase;
  letter-spacing: 0.04em; font-family: var(--display); }
.rules-section-title { font-size: 0.95rem; color: var(--brown); margin: 1rem 0 0.4rem; text-transform: uppercase; font-family: var(--display); letter-spacing: 0.03em; }
</style>
