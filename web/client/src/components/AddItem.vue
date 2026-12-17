<script setup>
// "Add" of a page of the Rules. Where the game system has a form of its own for that kind (Dragonbane's spells, weapons, creatures...,
// web/web_homebrew.h), that form; anything else, the general editor.
import { onMounted, ref } from 'vue';
import { apiGet } from '../api.js';
import { t } from '../i18n.js';
import HomebrewView from './HomebrewView.vue';
import ItemEditor from './ItemEditor.vue';

const props = defineProps({
  token: { type: String, required: true },
  draft: { type: Object, required: true },               // {kind, parent?, tab?, section?: the form's kind, if the system has one}
});
const emit = defineEmits(['saved', 'cancel']);

const own = ref(null);        // true: the form of that kind; false: the general editor; null: still asking
onMounted(async () => {
  if (!props.draft.section) {
    own.value = false;
    return;
  }
  if (props.draft.section === 'creatures') {
    own.value = true;
    return;
  }
  try {
    own.value = !!(await apiGet('/gm/homebrew', props.token)).sections?.some((s) => s.id === props.draft.section);
  } catch {
    own.value = false;
  }
});
</script>

<template>
  <div v-if="own" data-test="add-form">
    <button type="button" class="link" data-test="add-done" @click="emit('saved', null)">← {{ t('Done') }}</button>
    <HomebrewView :token="token" :only="draft.section" />
  </div>
  <ItemEditor v-else-if="own === false" :token="token" :draft="draft" @saved="(k) => emit('saved', k)" @cancel="emit('cancel')" />
</template>
