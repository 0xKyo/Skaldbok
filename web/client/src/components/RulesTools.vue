<script setup>
// Under the GM's index of the Rules: a new category, and what was removed, to bring it back.
import { onMounted, ref, watch } from 'vue';
import { apiGet, apiSend } from '../api.js';
import { t } from '../i18n.js';

const props = defineProps({
  state: { type: Object, required: true },               // from useReference()
  token: { type: String, required: true },
});

const removed = ref([]);
const name = ref(null);          // null: not naming a new category
const error = ref('');

async function load() {
  try {
    removed.value = (await apiGet('/gm/changes', props.token))?.removed ?? [];
  } catch {
    removed.value = [];
  }
}
onMounted(load);
watch(() => props.state.items, load);          // something was added or removed

async function run(action) {
  try {
    await action();
    error.value = '';
    await props.state.load();
    await load();
  } catch (e) {
    error.value = e.message;
  }
}

const create = () => run(async () => {
  if (!name.value.trim()) return;
  const made = await apiSend('POST', '/gm/changes/item', props.token, { kind: 'rule', title: name.value.trim() });
  name.value = null;
  await props.state.load();
  props.state.goTo({ key: made.key.split('/').pop() });
});

const restore = (key) => run(async () => {
  await apiSend('POST', `/gm/changes/restore?key=${encodeURIComponent(key)}`, props.token, {});
  const open = props.state.current;
  props.state.current = null;                  // the page open reads again when picked
  await props.state.load();
  props.state.current = open;
});
</script>

<template>
  <div class="rules-tools">
    <button v-if="name === null" type="button" class="tool" data-test="new-category" @click="name = ''">+ {{ t('New category') }}</button>
    <form v-else class="new" @submit.prevent="create">
      <input v-model="name" :placeholder="t('Name')" :aria-label="t('Name')" data-test="category-name" />
      <button type="submit" class="tool" data-test="category-save">{{ t('Add') }}</button>
      <button type="button" class="tool" @click="name = null">{{ t('Cancel') }}</button>
    </form>
    <details v-if="removed.length" data-test="removed">
      <summary>{{ t('Removed ({n})', { n: removed.length }) }}</summary>
      <ul>
        <li v-for="r in removed" :key="r.key">
          <span>{{ r.title }}</span>
          <button type="button" class="tool" data-test="restore-removed" @click="restore(r.key)">{{ t('Restore') }}</button>
        </li>
      </ul>
    </details>
    <p v-if="error" class="error">{{ error }}</p>
  </div>
</template>

<style scoped>
.rules-tools { display: flex; flex-direction: column; gap: 8px; padding: 10px 12px; font-size: 0.82rem; }
.tool { font: inherit; font-size: 0.78rem; padding: 3px 12px; border: 1px solid var(--line); border-radius: 20px; background: none; color: var(--muted); cursor: pointer; align-self: flex-start; }
.tool:hover { color: var(--ink); border-color: var(--ink); }
.new { display: flex; flex-wrap: wrap; gap: 6px; }
.new input { flex: 1 1 100%; font: inherit; padding: 4px 8px; border: 1px solid var(--line); border-radius: 6px; background: var(--field); color: var(--ink); }
summary { cursor: pointer; color: var(--muted); }
ul { list-style: none; margin: 6px 0 0; padding: 0; }
li { display: flex; justify-content: space-between; align-items: center; gap: 6px; padding: 2px 0; }
.error { color: var(--danger); margin: 0; }
</style>
