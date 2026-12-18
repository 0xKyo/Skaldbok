<script setup>
// Combo boxes to choose things with: one for each a class knows (maneuvers, spells) or one carries (weapons...). Beside them, the card of
// the one last chosen or clicked; with `bare` there is no card here: whoever holds several of these shows one for all (`look`).
import { computed, ref } from 'vue';
import { t } from '../../i18n.js';
import PickDetail from './PickDetail.vue';

const props = defineProps({
  picks: { type: Array, required: true },        // the key chosen in each box ('' for none yet)
  slots: { type: Number, required: true },
  items: { type: Array, required: true },        // what there is to choose: {key, name, group, hint}
  all: { type: Array, required: true },          // every one of its kind (a box keeps showing its own, offered now or not)
  type: { type: String, required: true },        // the Reference page of the cards: "spells"
  label: { type: String, required: true },       // "Maneuver"
  testid: { type: String, required: true },      // "maneuver"
  token: { type: String, default: '' },
  bare: { type: Boolean, default: false },
  numbered: { type: Boolean, default: true },    // "Maneuver 1", "Maneuver 2"
  none: { type: String, default: '' },           // what the empty choice says ("None"); else "Choose…"
});
const emit = defineEmits(['update', 'look']);

const boxes = computed(() => Array.from({ length: props.slots }, (_, i) => props.picks[i] ?? ''));
// a box offers what no other box has
function groupsFor(i) {
  const mine = boxes.value[i];
  const list = props.items.filter((x) => x.key === mine || !boxes.value.includes(x.key));
  if (mine && !list.some((x) => x.key === mine)) list.push(...props.all.filter((x) => x.key === mine));
  const groups = {};
  for (const x of list) (groups[x.group] ??= []).push(x);
  return Object.entries(groups);
}

const shown = ref(boxes.value.find(Boolean) ?? '');
function look(key) {
  if (!key) return;
  shown.value = key;
  emit('look', { type: props.type, key });
}
function choose(i, key) {
  emit('update', boxes.value.map((k, at) => (at === i ? key : k)));
  look(key);
}
</script>

<template>
  <div class="pick-slots" :class="{ bare }">
    <div>
      <label v-for="(key, i) in boxes" :key="i" class="pick-box">
        <span v-if="numbered">{{ label }} {{ i + 1 }}</span>
        <select :value="key" :aria-label="label" :data-test="`${testid}-slot-${i}`" @change="choose(i, $event.target.value)" @focus="look(key)" @click="look(key)">
          <option value="">{{ none || t('Choose…') }}</option>
          <optgroup v-for="[group, list] in groupsFor(i)" :key="group" :label="group">
            <option v-for="x in list" :key="x.key" :value="x.key" :data-test="`${testid}-${x.name}`">{{ x.name }}{{ x.hint ? ` · ${x.hint}` : '' }}</option>
          </optgroup>
        </select>
      </label>
    </div>
    <PickDetail v-if="!bare" :pick-key="shown" :type="type" :token="token" :data-test="`${testid}-detail`" />
  </div>
</template>

<style scoped>
.pick-slots { display: grid; grid-template-columns: minmax(0, 1fr) minmax(0, 1.4fr); gap: 16px; align-items: start; }
.pick-slots.bare { display: block; }
.pick-box { display: flex; flex-direction: column; gap: 3px; margin-bottom: 8px; font-weight: 600; font-size: 0.88rem; }
.pick-box select { width: 100%; background: var(--field); border: 1px solid var(--line); border-radius: 8px; color: var(--ink); font: inherit; font-weight: 400; padding: 7px 10px; }
@media (max-width: 700px) { .pick-slots { grid-template-columns: 1fr; } }
</style>
