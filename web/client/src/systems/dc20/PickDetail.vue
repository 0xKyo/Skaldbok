<script setup>
// The card of the thing last chosen or clicked, beside the combo boxes.
import { ref, watch } from 'vue';
import IncludedCard from '../../components/IncludedCard.vue';
import { t } from '../../i18n.js';
import { cardOf } from '../../lib/cards.js';

const props = defineProps({
  pickKey: { type: String, default: '' },
  type: { type: String, default: '' },           // the Reference page of the card: "spells"
  token: { type: String, default: '' },
});
const card = ref(null);
watch(() => [props.type, props.pickKey], async ([type, key]) => {
  const found = key ? await cardOf('/gm', props.token, type, key) : null;
  if (props.pickKey === key) card.value = found;
}, { immediate: true });
</script>

<template>
  <div class="pick-detail">
    <IncludedCard v-if="card && pickKey" :key="card.key" :card="card" :closable="false" />
    <p v-else class="muted small">{{ t('Choose one to see what it does.') }}</p>
  </div>
</template>

<style scoped>
.pick-detail :deep(.included) { margin-top: 0; }
</style>
