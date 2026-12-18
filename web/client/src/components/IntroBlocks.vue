<script setup>
// The intro of a page: its text, its named sections and the tables the text did not place. With `fold`, each named section starts
// folded under its name (one more level under a folded intro), and the one `asked` for by name starts open.
import { computed } from 'vue';
import DataTable from './DataTable.vue';
import TextBlocks from './TextBlocks.vue';
import { unplacedTables } from '../lib/ruletables.js';

const props = defineProps({
  intro: { type: Object, required: true },           // {body, sections: [{title, body}], tables}
  fold: { type: Boolean, default: false },
  asked: { type: String, default: '' },
});
const isAsked = (s) => !!props.asked && [s.title, s.canon].some((n) => n?.toLowerCase() === props.asked.toLowerCase());
const emit = defineEmits(['follow']);

const sections = computed(() => props.intro.sections ?? []);
const loose = computed(() => unplacedTables([props.intro.body, ...sections.value.map((s) => s.body)], props.intro.tables ?? []));
</script>

<template>
  <TextBlocks :text="intro.body" :tables="intro.tables" intro @follow="emit('follow', $event)" />
  <component :is="fold ? 'details' : 'div'" v-for="(s, si) in sections" :key="s.title + si" class="intro-section" :open="fold ? isAsked(s) : null">
    <component :is="fold ? 'summary' : 'p'" class="intro-section-name">{{ s.title }}</component>
    <TextBlocks :text="s.body" :tables="intro.tables" intro @follow="emit('follow', $event)" />
  </component>
  <DataTable v-for="tb in loose" :key="tb.title" :table="tb" />
</template>

<style scoped>
details.intro-section > summary { cursor: pointer; }
details.intro-section { margin-left: 10px; }
</style>
