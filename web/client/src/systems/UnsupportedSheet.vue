<script setup>
// A character this page cannot draw a sheet for: one of a game system the program has no sheet for, or one of a system that is not the one
// the table plays now ("asleep": it waits in its campaigns until the GM switches back). Who the character is, and why the rest is not here.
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
    <template v-if="me.asleep">
      <p data-test="asleep">{{ t('{name} is a character of {system}.', { name: me.name || t('(unnamed)'), system: me.systemName || me.system }) }}</p>
      <p class="muted">{{ t('The table is playing {running} now. The sheet comes back when the GM switches to {system}.', { running: me.running?.name ?? '', system: me.systemName || me.system }) }}</p>
    </template>
    <p v-else class="muted">{{ me.message || t('This program has no character sheet for this game system.') }} ({{ me.systemName || me.system }})</p>
  </section>
</template>
