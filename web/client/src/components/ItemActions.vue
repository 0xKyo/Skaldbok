<script setup>
// What the GM can do with the thing open in the Rules: edit it, copy it, take an edit back, remove it (asked twice).
import { ref, watch } from 'vue';
import { apiSend } from '../api.js';
import { t } from '../i18n.js';

const props = defineProps({
  token: { type: String, required: true },
  itemKey: { type: String, required: true },
  edited: { type: Boolean, default: false },
  copy: { type: Boolean, default: true },
  remove: { type: Boolean, default: true },
});
const emit = defineEmits(['edit', 'copy', 'changed']);

const confirming = ref(false);
const error = ref('');
watch(() => props.itemKey, () => { confirming.value = false; error.value = ''; });

async function send(method, path) {
  try {
    await apiSend(method, `${path}?key=${encodeURIComponent(props.itemKey)}`, props.token, {});
    confirming.value = false;
    emit('changed');
  } catch (e) {
    error.value = e.message;
  }
}
</script>

<template>
  <span class="item-actions">
    <button type="button" data-test="item-edit" @click="emit('edit')">{{ t('Edit') }}</button>
    <button v-if="copy" type="button" data-test="item-copy" @click="emit('copy')">{{ t('Duplicate') }}</button>
    <button v-if="edited" type="button" data-test="item-restore" @click="send('POST', '/gm/changes/restore')">{{ t('Restore original') }}</button>
    <template v-if="remove">
      <button v-if="!confirming" type="button" class="danger" data-test="item-remove" @click="confirming = true">{{ t('Remove') }}</button>
      <template v-else>
        <button type="button" class="danger sure" data-test="item-remove-yes" @click="send('DELETE', '/gm/changes/item')">{{ t('Yes, remove') }}</button>
        <button type="button" @click="confirming = false">{{ t('Cancel') }}</button>
      </template>
    </template>
    <span v-if="error" class="error">{{ error }}</span>
  </span>
</template>

<style scoped>
.item-actions { display: inline-flex; gap: 6px; flex-wrap: wrap; align-items: center; }
button { font: inherit; font-size: 0.78rem; padding: 2px 10px; border: 1px solid var(--line); border-radius: 20px; background: none; color: var(--muted); cursor: pointer; }
button:hover { color: var(--ink); border-color: var(--ink); }
button.danger:hover { color: var(--danger); border-color: var(--danger); }
button.sure, button.sure:hover { background: var(--danger); border-color: var(--danger); color: #fff; }
.error { color: var(--danger); font-size: 0.78rem; }
</style>
