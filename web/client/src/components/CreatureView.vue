<script setup>
// GM-only creature catalog: searchable list on the left, full stat block on the right.
import { computed, onMounted, ref } from 'vue';
import { apiGet } from '../api.js';
import { t } from '../i18n.js';
import AddItem from './AddItem.vue';
import IntroBlocks from './IntroBlocks.vue';
import { originLabel } from '../lib/origin.js';
import ItemActions from './ItemActions.vue';
import ItemEditor from './ItemEditor.vue';
import MessageImage from './MessageImage.vue';
import PinButton from './PinButton.vue';

const props = defineProps({
  token: { type: String, required: true },
  jumpKey: { type: String, default: null },   // a creature to open when the list is read (a result of the search)
  prefix: { type: String, default: '' },      // '/gm' when the GM is signed in, '' for a player: the creatures are the same for both
});

const emit = defineEmits(['changed']);
const canEdit = computed(() => props.prefix === '/gm');
const editing = ref(null);     // {key}: writing over it; {draft}: making a new one
async function changed(key) {
  const keep = key ?? selected.value?.key ?? null;
  editing.value = null;
  selected.value = null;
  emit('changed');
  await search();
  const wanted = list.value.find((c) => c.key === keep);
  if (wanted) await pick(wanted);
}

const TAGS = computed(() => [{ id: 'npc', label: t('NPC') }, { id: 'animal', label: t('Animal') }, { id: 'monster', label: t('Monster') }]);

const list = ref([]);       // [{id, key, name, sub, kind}]
const intro = ref(null);    // the Bestiary's general text: the General Info tab
const tab = ref('list');    // 'list' | 'info'
const showList = computed(() => tab.value === 'list' || !intro.value);
const detailOpen = computed(() => selected.value !== null || loadingDetail.value);      // on a phone the list and the creature take turns
const tags = ref([]);       // active tag filters; none = every creature
const shown = computed(() => (tags.value.length ? list.value.filter((c) => tags.value.includes(c.kind)) : list.value));

function toggleTag(id) {
  tags.value = tags.value.includes(id) ? tags.value.filter((x) => x !== id) : [...tags.value, id];
}
const selected = ref(null); // full monster detail

// what the 📌 button puts on the master's board: the creature open now, with its stat block
function pinCreature() {
  const c = selected.value;
  if (!c) return null;
  return { type: 'creature', key: c.key, title: c.name, data: { kind: c.kind, category: c.category, blocks: c.blocks, attacks: c.attacks, abilities: c.abilities, description: c.description ?? '' } };
}
const loading = ref(false);
const loadingDetail = ref(false);
let openedFor = null;

async function search() {
  loading.value = true;
  try {
    const data = await apiGet(`${props.prefix}/creatures`, props.token);
    list.value = data.creatures ?? [];
    intro.value = data.intro ?? null;
    if (selected.value && !list.value.find((c) => c.id === selected.value.id)) selected.value = null;
    const wanted = props.jumpKey && list.value.find((c) => c.key === props.jumpKey);
    if (wanted && wanted.key !== openedFor) { openedFor = wanted.key; pick(wanted); }
  } finally {
    loading.value = false;
  }
}

async function pick(item) {
  if (selected.value?.id === item.id) return;
  loadingDetail.value = true;
  selected.value = null;
  try {
    selected.value = await apiGet(`${props.prefix}/creatures/${encodeURIComponent(item.key)}`, props.token);
  } finally {
    loadingDetail.value = false;
  }
}

onMounted(search);
</script>

<template>
  <section class="creature-page" :class="{ 'detail-open': detailOpen }" :aria-label="t('Creatures')">
    <!-- same page as every category: tabs, search, (filter tags), then the list with the description beside it; the Bestiary text is the General Info tab -->
    <div v-if="intro" class="subtabs" role="group" :aria-label="t('Sections')">
      <button :aria-pressed="tab === 'list'" data-test="creature-tab" @click="tab = 'list'">{{ t('Creatures') }}</button>
      <button :aria-pressed="tab === 'info'" data-test="creature-tab" @click="tab = 'info'">{{ t('General Info') }}</button>
    </div>

    <div v-show="showList" class="tag-row" role="group" :aria-label="t('Creature type')">
      <button v-for="tg in TAGS" :key="tg.id" class="tag" :aria-pressed="tags.includes(tg.id)" data-test="creature-tag" @click="toggleTag(tg.id)">{{ tg.label }}</button>
    </div>

    <div v-if="canEdit && !editing" class="gm-bar">
      <button type="button" class="gm-btn" data-test="item-add" @click="editing = { draft: { kind: 'monster', section: 'creatures' } }">+ {{ t('Add') }}</button>
      <button v-if="intro?.key && !showList" type="button" class="gm-btn" data-test="intro-edit" @click="editing = { key: intro.key }">{{ t('Edit intro') }}</button>
    </div>
    <ItemEditor v-if="editing?.key" :key="editing.key" :token="token" :item-key="editing.key" @saved="changed" @cancel="editing = null" />
    <AddItem v-else-if="editing?.draft" :token="token" :draft="editing.draft" @saved="changed" @cancel="editing = null" />

    <div v-if="intro && !showList" v-show="!editing" class="panel c-intro">
      <IntroBlocks :intro="intro" />
    </div>

    <div v-show="showList && !editing" class="c-layout" :class="{ 'detail-open': detailOpen }">
      <nav class="c-list" :aria-label="t('Creatures')">
        <p v-if="loading" class="muted small" style="padding: 8px 12px;">{{ t('Loading…') }}</p>
        <p v-else-if="!shown.length" class="muted" style="padding: 8px 12px;">{{ t('Nothing found.') }}</p>
        <button
          v-for="c in shown"
          :key="c.id"
          class="c-row"
          :class="{ active: selected?.id === c.id }"
          @click="pick(c)"
        >
          <span class="c-name">{{ c.name }}</span>
          <span v-if="c.sub" class="c-sub">{{ c.sub }}</span>
        </button>
      </nav>

      <div class="creature-detail-panel panel">
      <button v-if="detailOpen" type="button" class="c-back link" data-test="creature-back" @click="selected = null">← {{ t('Back') }}</button>
      <div v-if="loadingDetail" class="muted" style="padding: 1.5rem;">{{ t('Loading…') }}</div>
      <div v-else-if="!selected" class="muted placeholder">{{ t('Select a creature.') }}</div>
      <div v-else class="creature-detail">
        <!-- header -->
        <div class="detail-header">
          <h2 class="detail-name">{{ selected.name }}</h2>
          <span class="detail-meta">
            {{ selected.kind === 'npc' ? t('NPC') : selected.kind === 'animal' ? t('Animal') : t('Monster') }}
            <template v-if="selected.category"> · {{ selected.category }}</template>
          </span>
          <PinButton :snapshot="pinCreature" style="margin-left: 8px;" />
          <span class="chip" :class="{ homebrew: selected.homebrew }" style="margin-left: 8px;" data-test="source-chip">{{ originLabel(selected) }}</span>
          <span v-if="selected.edited" class="chip homebrew" style="margin-left: 4px;">{{ t('Edited') }}</span>
          <ItemActions v-if="canEdit" style="margin-left: 8px;" :token="token" :item-key="selected.key" :edited="selected.edited"
            @edit="editing = { key: selected.key }" @copy="editing = { draft: { kind: 'monster', from: selected.key } }" @changed="changed()" />
        </div>

        <div class="stat-row" :class="{ 'has-image': selected.image }">
          <div class="stat-col">
            <!-- stats ref note -->
            <p v-if="selected.statsRef" class="stats-ref">
              <em>{{ t('Stats:') }} {{ selected.statsRef }}</em>
            </p>

            <!-- stat blocks -->
            <div v-for="(block, bi) in selected.blocks" :key="bi" class="stat-block">
              <h4 class="block-title">{{ block.variant || t('Stat block') }}</h4>
              <table class="fields-table">
                <tbody>
                  <tr v-for="f in block.fields" :key="f.label">
                    <th>{{ f.label }}</th>
                    <td>{{ f.value }}</td>
                  </tr>
                </tbody>
              </table>
            </div>
          </div>
          <MessageImage v-if="selected.image" :key="selected.key" class="creature-image" :token="token" :path="selected.image" :alt="selected.name" />
        </div>

        <!-- attacks -->
        <div v-if="selected.attacks.length" class="section">
          <h4 class="section-title">{{ t('Attacks') }}</h4>
          <table class="attacks-table">
            <thead>
              <tr><th>{{ t('Roll') }}</th><th>{{ t('Attack') }}</th><th>{{ t('Effect') }}</th></tr>
            </thead>
            <tbody>
              <tr v-for="(a, ai) in selected.attacks" :key="ai">
                <td class="roll-cell">{{ a.rollText || `${a.rollMin}–${a.rollMax}` }}</td>
                <td>{{ a.name }}</td>
                <td>{{ a.text }}</td>
              </tr>
            </tbody>
          </table>
        </div>

        <!-- abilities -->
        <div v-if="selected.abilities.length" class="section">
          <h4 class="section-title">{{ t('Abilities') }}</h4>
          <div v-for="a in selected.abilities" :key="a.name" class="ability-row">
            <span class="ability-name">{{ a.kind === 'pc_ability' ? t('PC: ') : '' }}{{ a.name }}</span>
            <span class="ability-text">{{ a.text }}</span>
          </div>
        </div>

        <!-- flavour text -->
        <div v-if="selected.quote || selected.description" class="section flavour">
          <p v-if="selected.quote" class="quote">{{ selected.quote }}</p>
          <p v-if="selected.description" class="description">{{ selected.description }}</p>
        </div>

        <!-- extra sections -->
        <details v-if="selected.randomEncounter" class="extra-section">
          <summary>{{ t('Random encounter') }}</summary>
          <p>{{ selected.randomEncounter }}</p>
        </details>
        <details v-if="selected.adventureSeed" class="extra-section">
          <summary>{{ t('Adventure seed') }}</summary>
          <p>{{ selected.adventureSeed }}</p>
        </details>
      </div>
      </div>
    </div>
  </section>
</template>

<style scoped>
.creature-page { display: flex; flex-direction: column; gap: 10px; }
.gm-bar { display: flex; gap: 8px; flex-wrap: wrap; }
.gm-btn { font: inherit; font-size: 0.82rem; font-weight: 600; padding: 3px 14px; border: 1px solid var(--green-dark); border-radius: 20px; background: none; color: var(--green-dark); cursor: pointer; }
.gm-btn:hover { background: var(--green-dark); color: var(--on-accent); }



/* list + detail side by side, like every category */
.c-layout { display: grid; grid-template-columns: 1fr; gap: 10px; }
@media (min-width: 640px) {
  .c-layout { grid-template-columns: minmax(200px, 300px) 1fr; align-items: start; }
}

.c-list {
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: var(--cream);
  overflow: hidden;
  position: sticky;
  top: 0;
  max-height: calc(100vh - 12rem);
  overflow-y: auto;
}
.c-row {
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
.c-row:last-child { border-bottom: 0; }
.c-row:hover { background: var(--parchment); }
.c-row.active { background: var(--green-dark); color: var(--on-accent); }
.c-row.active .c-sub { color: var(--on-accent-soft); }

.c-name { font-weight: 600; }
.c-sub { font-size: 0.8rem; color: var(--muted); white-space: nowrap; flex-shrink: 0; }

/* on a phone the list and the creature take turns: a tap opens the creature, Back returns to the list */
.c-back { margin-bottom: 10px; }
@media (min-width: 640px) { .c-back { display: none; } }
@media (max-width: 639px) {
  .c-layout .creature-detail-panel { display: none; }
  .c-layout.detail-open .c-list { display: none; }
  .c-layout.detail-open .creature-detail-panel { display: block; }
  .creature-page.detail-open .tag-row { display: none; }
}

/* ---- detail panel ---- */
.creature-detail-panel { max-height: calc(100vh - 12rem); overflow-y: auto; }

.placeholder {
  padding: 2rem;
  font-style: italic;
}

.creature-detail { max-width: 700px; }

.tag-row { display: flex; flex-wrap: wrap; gap: 5px; padding: 6px 8px; border-bottom: 1px solid var(--border); }
.tag { background: var(--parchment); color: var(--muted); border: 1px solid var(--line); border-radius: 999px; padding: 2px 10px;
  font: inherit; font-size: 0.78rem; cursor: pointer; }
.tag[aria-pressed='true'] { color: #fff; background: var(--green); border-color: var(--green-dark); }
.stat-row { display: grid; grid-template-columns: 1fr; gap: 0 1.25rem; align-items: start; }
.stat-col { min-width: 0; }
.creature-image { max-height: 320px; max-width: 100%; object-fit: contain; margin: 0 0 1rem; }
@media (min-width: 560px) {
  .stat-row.has-image { grid-template-columns: minmax(0, 1fr) 220px; }
  .stat-row.has-image .creature-image { max-width: 220px; width: 100%; }
}
.detail-header { margin-bottom: 0.75rem; }
.detail-name { font-size: 1.25rem; margin: 0 0 2px; }
.detail-meta { font-size: 0.85rem; color: var(--muted); }

.stats-ref { font-size: 0.85rem; color: var(--muted); margin: 0 0 1rem; }

/* stat blocks */
.stat-block { margin-bottom: 1rem; }
.block-title {
  font-size: 0.8rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.05em;
  color: var(--accent);
  margin: 0 0 4px;
}
.fields-table { border-collapse: collapse; font-size: 0.88rem; }
.fields-table th {
  text-align: left;
  padding: 2px 16px 2px 0;
  color: var(--muted);
  font-weight: 600;
  white-space: nowrap;
}
.fields-table td { padding: 2px 0; }

/* attacks */
.section { margin-top: 1rem; }
.section-title {
  font-size: 0.8rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.05em;
  color: var(--accent);
  margin: 0 0 6px;
}
.attacks-table { border-collapse: collapse; width: 100%; font-size: 0.86rem; }
.attacks-table th {
  text-align: left;
  padding: 2px 12px 4px 0;
  color: var(--muted);
  font-size: 0.78rem;
  font-weight: 600;
  border-bottom: 1px solid var(--border);
}
.attacks-table td { padding: 3px 12px 3px 0; vertical-align: top; }
.roll-cell { white-space: nowrap; color: var(--muted); }

/* abilities */
.ability-row { margin-bottom: 4px; font-size: 0.88rem; }
.ability-name { font-weight: 600; margin-right: 6px; }
.ability-text { color: var(--muted); }

/* flavour */
.flavour { border-top: 1px solid var(--border); padding-top: 0.75rem; }
.quote { font-style: italic; color: var(--muted); margin: 0 0 0.5rem; }
.description { margin: 0; font-size: 0.9rem; }

/* extra sections */
.extra-section { margin-top: 0.75rem; font-size: 0.88rem; }
.extra-section summary { cursor: pointer; font-weight: 600; color: var(--muted); }
.extra-section p { margin: 4px 0 0 1rem; }

.muted { color: var(--muted); }
.small { font-size: 0.85rem; }

@media (max-width: 600px) {
  .creature-layout { flex-direction: column; }
  .creature-list-panel { width: 100%; max-height: 200px; border-right: none; border-bottom: 1px solid var(--border); }
}
</style>
