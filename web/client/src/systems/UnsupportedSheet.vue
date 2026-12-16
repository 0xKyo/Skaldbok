<script setup>
// A character of a game system this page has no sheet for (systems/index.js): who the character is, and that the rest cannot be shown.
// The file keeps everything; nothing here changes it.
import { t } from '../i18n.js';

defineProps({
  me: { type: Object, required: true },
  token: { type: String, default: '' },
  patchPath: { type: String, default: '/me' },
});
defineEmits(['updated', 'goto-rules']);
</script>

<template>
  <section class="sheet unsupported" data-test="unsupported-sheet">
    <h2>{{ me.name || t('(unnamed)') }}<small v-if="me.nickname"> “{{ me.nickname }}”</small></h2>
    <p v-if="me.player" class="muted">{{ t('Player') }}: {{ me.player }}</p>
    <p class="muted">{{ me.message || t('This program has no character sheet for this game system.') }} ({{ me.system }})</p>
  </section>
</template>
