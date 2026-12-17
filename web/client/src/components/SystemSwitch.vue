<script setup>
// The game system the table plays (GM only): its rules, its Reference, its sheets. Switching reads everything again on the server; the
// page reloads, as it does for a language, and the players' pages follow by themselves. Campaigns are of no system: they stay, and the
// characters of the other system wait in them.
import { onMounted, ref } from 'vue';
import { apiGet, apiSend } from '../api.js';
import { t } from '../i18n.js';
import { followSystem } from '../theme.js';

const props = defineProps({ token: { type: String, required: true } });

const systems = ref([]);
const active = ref('');
const busy = ref(false);
const error = ref('');

onMounted(async () => {
  try {
    const data = await apiGet('/gm/systems', props.token);
    systems.value = data.systems ?? [];
    active.value = data.active ?? '';
    followSystem(active.value);
  } catch { /* an older server: no selector */ }
});

async function choose(id) {
  if (!id || id === active.value || busy.value) return;
  busy.value = true;
  error.value = '';
  try {
    await apiSend('PUT', '/gm/system', props.token, { id });
    followSystem(id);
    window.location.reload();
  } catch (e) {
    error.value = e?.message ?? t('Could not switch the game system.');
    busy.value = false;
  }
}
</script>

<template>
  <select
    v-if="systems.length > 1"
    class="system"
    :value="active"
    :disabled="busy"
    :aria-label="t('Game system')"
    :title="error || t('Game system')"
    data-test="system-switch"
    @change="choose($event.target.value)"
  >
    <option v-for="s in systems" :key="s.id" :value="s.id">{{ s.name }}</option>
  </select>
</template>

<style scoped>
.system { font: inherit; font-size: 0.72rem; padding: 1px 2px; border: 1px solid var(--line); border-radius: 6px; background: transparent; color: inherit; max-width: 6.5rem; }
</style>
