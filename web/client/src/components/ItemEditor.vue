<script setup>
// The GM's editor of one thing of the Rules (a card, a rule, a page's intro, a creature): its name, fields, text, sections, tables and,
// for a card that has them, the data the program reads. With `itemKey` it writes over that item; with `draft` it makes a new one
// (draft: {kind, parent?, tab?, from?: the key to copy}). The server keeps the changes apart from Core (web/web_changes.h).
import { computed, onMounted, ref } from 'vue';
import { apiGet, apiSend } from '../api.js';
import { t } from '../i18n.js';

const props = defineProps({
  token: { type: String, required: true },
  itemKey: { type: String, default: '' },
  draft: { type: Object, default: null },
});
const emit = defineEmits(['saved', 'cancel']);

const TABLE_MARKER = '{{table: …}}';                 // (written here: braces would end the template's own)
const form = ref(null);
const what = ref('card');
const error = ref('');
const busy = ref(false);

const pairs = (o) => Object.entries(o ?? {}).map(([name, value]) => ({ name, value: Array.isArray(value) ? value.join('\n') : String(value) }));
const toForm = (item) => ({
  title: item.title ?? '',
  subtitle: item.subtitle ?? '',
  fields: (item.fields ?? []).map((f) => ({ ...f })),
  body: item.body ?? '',
  sections: (item.sections ?? []).map((s) => ({ title: s.title ?? '', body: s.body ?? '' })),
  tables: (item.tables ?? []).map((tb) => ({
    title: tb.title ?? '', dice: tb.dice ?? '', columns: [...(tb.columns ?? [])], rows: (tb.rows ?? []).map((r) => ({ roll: r.roll ?? '', cells: [...(r.cells ?? [])] })),
  })),
  props: pairs(item.props),
  lists: pairs(item.lists),
});

onMounted(async () => {
  const source = props.itemKey || props.draft?.from;
  what.value = props.draft?.kind === 'rule' ? 'rule' : props.draft?.kind === 'monster' ? 'creature' : 'card';
  if (!source) {
    form.value = toForm({});
    return;
  }
  try {
    const item = await apiGet(`/gm/changes/item?key=${encodeURIComponent(source)}`, props.token);
    what.value = item.what;
    form.value = toForm(item);
    if (!props.itemKey) form.value.title = t('{name} (copy)', { name: item.title });
  } catch (e) {
    error.value = e.message;
  }
});

// DC20's sheet adds up some fields of these cards (systems/dc20/sheet.cpp)
const BONUS_KINDS = ['talent', 'feature', 'trait', 'weapon', 'focus', 'armor', 'shield', 'magicitem'];
const givesBonuses = computed(() => document.documentElement.dataset.theme === 'dc20'
  && BONUS_KINDS.includes(props.draft?.kind ?? (props.itemKey || props.draft?.from || '').split('/')[1]));

const has = computed(() => ({
  title: what.value !== 'intro',
  subtitle: what.value === 'card' || what.value === 'creature',
  fields: what.value === 'card' || what.value === 'creature',
  sections: what.value !== 'card',
  data: what.value === 'card' && !!form.value && (form.value.props.length > 0 || form.value.lists.length > 0),
}));

function payload() {
  const f = form.value;
  const filled = (tb) => tb.title.trim() || tb.columns.some((c) => c.trim()) || tb.rows.some((r) => r.cells.some((c) => c.trim()));
  const out = { body: f.body, tables: f.tables.filter(filled) };      // (a table added and left empty is not one)
  if (has.value.title) out.title = f.title;
  if (has.value.subtitle) out.subtitle = f.subtitle;
  if (has.value.fields) out.fields = f.fields.filter((x) => x.label.trim());
  if (has.value.sections) out.sections = f.sections;
  if (what.value === 'card') {
    out.props = Object.fromEntries(f.props.filter((p) => p.name.trim()).map((p) => [p.name.trim(), p.value]));
    out.lists = Object.fromEntries(f.lists.filter((p) => p.name.trim()).map((p) => [p.name.trim(), p.value.split('\n').map((s) => s.trim()).filter(Boolean)]));
  }
  return out;
}

async function save() {
  if (has.value.title && !form.value.title.trim()) {
    error.value = t('It needs a name.');
    return;
  }
  busy.value = true;
  try {
    let answer;
    if (props.itemKey) {
      answer = await apiSend('PUT', `/gm/changes/item?key=${encodeURIComponent(props.itemKey)}`, props.token, payload());
    } else {
      const { kind, parent, tab } = props.draft;
      answer = await apiSend('POST', '/gm/changes/item', props.token, { ...payload(), kind, parent, tab });
    }
    emit('saved', answer?.key ?? props.itemKey);
  } catch (e) {
    error.value = e.message;
  } finally {
    busy.value = false;
  }
}

const addTable = () => form.value.tables.push({ title: '', dice: '', columns: ['', ''], rows: [{ roll: '', cells: ['', ''] }] });
const addRow = (tb) => tb.rows.push({ roll: '', cells: tb.columns.map(() => '') });
function addColumn(tb) {
  tb.columns.push('');
  tb.rows.forEach((r) => r.cells.push(''));
}
function dropColumn(tb, i) {
  tb.columns.splice(i, 1);
  tb.rows.forEach((r) => r.cells.splice(i, 1));
}
</script>

<template>
  <form class="item-editor panel" data-test="item-editor" @submit.prevent="save">
    <p v-if="error" class="error" data-test="editor-error">{{ error }}</p>
    <template v-if="form">
      <label v-if="has.title">{{ t('Name') }}<input v-model="form.title" data-test="editor-title" /></label>
      <label v-if="has.subtitle">{{ t('Subtitle') }}<input v-model="form.subtitle" data-test="editor-subtitle" /></label>

      <fieldset v-if="has.fields">
        <legend>{{ t('Fields') }}</legend>
        <div v-for="(f, i) in form.fields" :key="i" class="line">
          <input v-model="f.label" class="short" :placeholder="t('Label')" :aria-label="t('Label')" />
          <input v-model="f.value" :placeholder="t('Value')" :aria-label="t('Value')" />
          <button type="button" class="drop" :title="t('Remove')" @click="form.fields.splice(i, 1)">✕</button>
        </div>
        <button type="button" class="more" @click="form.fields.push({ label: '', value: '' })">+ {{ t('Field') }}</button>
        <p v-if="givesBonuses" class="hint" data-test="bonus-hint">{{ t('The character sheet adds up these fields: {labels}. Put “Unarmored” before one to count it only without armor.', { labels: 'Max HP, Max SP, Max MP, PD, AD, Speed, Jump, PDR, EDR, MDR' }) }}</p>
      </fieldset>

      <label>{{ t('Text') }}<textarea v-model="form.body" rows="10" data-test="editor-body"></textarea></label>

      <fieldset v-if="has.sections">
        <legend>{{ what === 'creature' ? t('Abilities') : t('Sections') }}</legend>
        <div v-for="(s, i) in form.sections" :key="i" class="section">
          <div class="line">
            <input v-model="s.title" :placeholder="t('Name')" :aria-label="t('Name')" />
            <button type="button" class="drop" :title="t('Remove')" @click="form.sections.splice(i, 1)">✕</button>
          </div>
          <textarea v-model="s.body" rows="4" :aria-label="t('Text')"></textarea>
        </div>
        <button type="button" class="more" data-test="add-section" @click="form.sections.push({ title: '', body: '' })">+ {{ t('Section') }}</button>
      </fieldset>

      <fieldset>
        <legend>{{ t('Tables') }}</legend>
        <div v-for="(tb, ti) in form.tables" :key="ti" class="section">
          <div class="line">
            <input v-model="tb.title" :placeholder="t('Table name')" :aria-label="t('Table name')" />
            <input v-model="tb.dice" class="short" :placeholder="t('Die')" :aria-label="t('Die')" />
            <button type="button" class="drop" :title="t('Remove')" @click="form.tables.splice(ti, 1)">✕</button>
          </div>
          <div class="grid-wrap">
            <table>
              <thead>
                <tr>
                  <th v-if="tb.dice">{{ t('Roll') }}</th>
                  <th v-for="(c, ci) in tb.columns" :key="ci">
                    <span class="line"><input v-model="tb.columns[ci]" :aria-label="t('Column')" /><button type="button" class="drop" :title="t('Remove column')" @click="dropColumn(tb, ci)">✕</button></span>
                  </th>
                  <th><button type="button" class="more" @click="addColumn(tb)">+</button></th>
                </tr>
              </thead>
              <tbody>
                <tr v-for="(r, ri) in tb.rows" :key="ri">
                  <td v-if="tb.dice"><input v-model="r.roll" class="short" :aria-label="t('Roll')" /></td>
                  <td v-for="(c, ci) in r.cells" :key="ci"><textarea v-model="r.cells[ci]" rows="1"></textarea></td>
                  <td><button type="button" class="drop" :title="t('Remove row')" @click="tb.rows.splice(ri, 1)">✕</button></td>
                </tr>
              </tbody>
            </table>
          </div>
          <button type="button" class="more" @click="addRow(tb)">+ {{ t('Row') }}</button>
        </div>
        <button type="button" class="more" data-test="add-table" @click="addTable">+ {{ t('Table') }}</button>
        <p class="hint">{{ t('To place a table inside the text, write a line with {marker}.', { marker: TABLE_MARKER }) }}</p>
      </fieldset>

      <details v-if="has.data">
        <summary>{{ t('Data the program reads') }}</summary>
        <div v-for="(p, i) in form.props" :key="`p${i}`" class="line">
          <input v-model="p.name" class="short" :aria-label="t('Label')" />
          <input v-model="p.value" :aria-label="t('Value')" />
        </div>
        <div v-for="(p, i) in form.lists" :key="`l${i}`" class="line">
          <input v-model="p.name" class="short" :aria-label="t('Label')" />
          <textarea v-model="p.value" rows="3" :aria-label="t('Value')"></textarea>
        </div>
      </details>
    </template>
    <div class="line actions">
      <button type="submit" class="save" :disabled="busy || !form" data-test="editor-save">{{ t('Save') }}</button>
      <button type="button" data-test="editor-cancel" @click="emit('cancel')">{{ t('Cancel') }}</button>
    </div>
  </form>
</template>

<style scoped>
.item-editor { display: flex; flex-direction: column; gap: 10px; }
label { display: flex; flex-direction: column; gap: 3px; font-size: 0.8rem; color: var(--muted); }
input, textarea { font: inherit; font-size: 0.9rem; padding: 5px 8px; border: 1px solid var(--line); border-radius: 6px; background: var(--field); color: var(--ink); min-width: 0; }
textarea { resize: vertical; width: 100%; box-sizing: border-box; }
fieldset { border: 1px solid var(--line); border-radius: 8px; display: flex; flex-direction: column; gap: 6px; min-width: 0; }
.line { display: flex; gap: 6px; align-items: center; }
.line input { flex: 1; }
.line input.short, td input.short { flex: 0 0 9rem; width: 9rem; }
.section { display: flex; flex-direction: column; gap: 4px; }
.grid-wrap { overflow-x: auto; }
table { border-collapse: collapse; width: 100%; }
th, td { padding: 2px; vertical-align: top; }
td textarea { min-width: 9rem; }
button { font: inherit; font-size: 0.82rem; padding: 4px 12px; border: 1px solid var(--line); border-radius: 20px; background: none; color: var(--ink); cursor: pointer; }
button.more { align-self: flex-start; }
button.drop { padding: 2px 8px; color: var(--muted); }
button.save { background: var(--green-dark); border-color: var(--green-dark); color: var(--on-accent); font-weight: 600; }
.hint { margin: 0; font-size: 0.75rem; color: var(--muted); }
.actions { justify-content: flex-start; }
.error { color: var(--danger); margin: 0; }
</style>
