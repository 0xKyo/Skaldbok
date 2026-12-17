<script setup>
// The GM's homebrew: a pack of their own (named as they like, "Homebrew" by default) that holds what they make, and the Reference shows it like any
// other pack. A choice of what to make on top — creatures, or one of the kinds of data file of Core — and the editor of that kind below.
import { computed, inject, onMounted, ref, watch } from 'vue';
import { ApiError, apiGet, apiSend } from '../api.js';
import { t } from '../i18n.js';
import HomebrewCreatures from './HomebrewCreatures.vue';
import HomebrewAdventure from './HomebrewAdventure.vue';
import HomebrewEntries from './HomebrewEntries.vue';

const props = defineProps({
  token: { type: String, required: true },
  only: { type: String, default: '' },     // just this kind's form (the Rules' "Add"), with no choice of kinds or packs
});

const sections = ref([]);
const pack = ref({ id: 'homebrew', name: 'Homebrew' });
const kind = ref(props.only || 'creatures');
const nameDraft = ref('Homebrew');
const status = ref('');
const pending = ref(null);                // making a name for a field of another form: {from, key, form, openIndex, name}; after it we go back
const restore = ref(null);                // what the form we go back to is given: {form, openIndex, add}
const failed = ref(false);
const packs = ref([]);                    // the packs one can look into: [{id, name, editable}], the GM's own first, then Core and the others
const viewing = ref('');                  // the id of the pack being looked at; empty: the GM's own
const viewed = computed(() => packs.value.find((p) => p.id === viewing.value && !p.editable) ?? null);   // null: it is the GM's own

// what is open (the kind, and the pack being looked into) is one of the things the ◀ ▶ buttons remember
const nav = inject('nav', null);
function putBack() {
  const s = nav.slice('hb');
  if (!s) return;
  pending.value = null;
  restore.value = null;
  viewing.value = s.viewing ?? '';
  kind.value = s.kind ?? 'creatures';
}
if (nav?.restoring.value) putBack();                     // opened by going back to this tab
if (nav) {
  watch([kind, viewing], () => nav.record('hb', { kind: kind.value, viewing: viewing.value }), { immediate: true });
  watch(() => nav.tick.value, putBack);
}

const kinds = computed(() => [...(viewed.value ? [] : [{ id: 'creatures', label: t('Creatures') }]), ...sections.value.map((s) => ({ id: s.id, label: s.label })), ...(viewed.value ? [] : [{ id: 'adventure', label: t('Adventure') }])]);
// the kinds are many, so they come in groups (the row on top); a kind that is in none of them goes to "More"
const GROUPS = [
  { id: 'creatures', label: 'Creatures', kinds: ['creatures', 'weakness', 'fear'] },
  { id: 'characters', label: 'Characters', kinds: ['kin', 'professions', 'abilities', 'skills', 'age', 'appearance', 'memento'] },
  { id: 'magic', label: 'Magic', kinds: ['spells', 'magic', 'duration', 'mishaps'] },
  { id: 'equipment', label: 'Equipment', kinds: ['weapons', 'armor', 'gear', 'improvised-weapons'] },
  { id: 'combat', label: 'Combat', kinds: ['actions', 'damage-types', 'injuries', 'melee-demon-rolls', 'ranged-demon-rolls'] },
  { id: 'world', label: 'World', kinds: ['traps', 'terrain', 'treasure', 'hunting'] },
  { id: 'adventure', label: 'Adventure', kinds: ['adventure'] },       // the adventures the GM writes: not a kind of data file, but its own editor
];
const groups = computed(() => {
  const known = new Set(GROUPS.flatMap((g) => g.kinds));
  const all = [...GROUPS, { id: 'more', label: 'More', kinds: kinds.value.map((k) => k.id).filter((id) => !known.has(id)) }];
  return all.map((g) => ({ ...g, label: t(g.label), kinds: g.kinds.filter((id) => kinds.value.some((k) => k.id === id)) })).filter((g) => g.kinds.length);
});
const group = computed(() => groups.value.find((g) => g.kinds.includes(kind.value)) ?? groups.value[0] ?? null);
const section = computed(() => sections.value.find((s) => s.id === kind.value) ?? null);

function take(schema) {
  sections.value = schema.sections ?? [];
  pack.value = schema.pack ?? pack.value;
  nameDraft.value = pack.value.name;
}

onMounted(async () => {
  try {
    take(await apiGet('/gm/homebrew', props.token));
  } catch {
    sections.value = [];                                   // the creatures editor still works
  }
  try {
    packs.value = (await apiGet('/gm/homebrew/packs', props.token)).packs ?? [];
  } catch {
    packs.value = [];
  }
});

// looking into another pack (Core, a tome of the user's): its entries are read only; a house rule or a copy goes to the GM's own pack
function look(id) {
  pending.value = null;
  restore.value = null;
  viewing.value = id === pack.value.id ? '' : id;
  if (viewing.value && kind.value === 'creatures') kind.value = sections.value[0]?.id ?? 'creatures';
}

// a kind may have just got a new choice (a duration made on its own tab is a choice of the spells), so the kinds are asked again
async function pick(id) {
  pending.value = null;
  restore.value = null;
  kind.value = id;
  try {
    const schema = await apiGet('/gm/homebrew', props.token);
    sections.value = schema.sections ?? sections.value;
  } catch {
    /* the kinds we have still work */
  }
}

// "+ New…" in a pick-list: go to that kind to make it; saving (or cancelling) comes back to the form that asked, as it was
const labelOf = (id) => sections.value.find((s) => s.id === id)?.label ?? id;
function makeFor(request) {
  pending.value = { ...request, from: kind.value };
  restore.value = null;
  kind.value = request.section;
}
function comeBack(name) {
  const p = pending.value;
  pending.value = null;
  restore.value = { form: p.form, openIndex: p.openIndex, add: name ? { key: p.key, name } : null };
  kind.value = p.from;
}
const prefill = computed(() => (pending.value?.from === 'kin' && pending.value.name ? { type: 'kin', kin: pending.value.name } : null));

async function rename() {
  failed.value = false;
  try {
    take(await apiSend('PUT', '/gm/homebrew/pack', props.token, { name: nameDraft.value }));
    viewing.value = '';
    try {
      packs.value = (await apiGet('/gm/homebrew/packs', props.token)).packs ?? packs.value;
    } catch {
      /* the list we have still works */
    }
    status.value = t('What you make now goes in «{name}».', { name: pack.value.name });
  } catch (e) {
    failed.value = true;
    status.value = e instanceof ApiError ? e.message : t('Could not change the name.');
  }
}
</script>

<template>
  <section class="homebrew" data-test="homebrew">
    <form v-if="!only" class="pack panel" data-test="pack-form" @submit.prevent="rename">
      <label>{{ t('Pack') }} <input v-model="nameDraft" maxlength="40" :aria-label="t('Pack name')" data-test="pack-name" /></label>
      <button type="submit" class="pill" :disabled="!nameDraft.trim() || nameDraft.trim() === pack.name" data-test="pack-save">{{ t('Use this name') }}</button>
      <span v-if="status" class="status" :class="{ error: failed }" data-test="pack-status">{{ status }}</span>
    </form>

    <label v-if="!only && packs.length > 1" class="looking">{{ t('Looking at') }}
      <select :value="viewed ? viewed.id : pack.id" :aria-label="t('Pack to look at')" data-test="pack-view" @change="look($event.target.value)">
        <option v-for="p in packs" :key="p.id" :value="p.id">{{ p.name }}{{ p.editable ? t(' (yours)') : t(' (read only)') }}</option>
      </select>
    </label>
    <p v-if="viewed" class="looking-note panel" data-test="looking-note">
      🔒 {{ t('You are looking into {name}: it cannot be changed. Open an entry to make a house rule out of it (it replaces the original in the Rules, marked as changed by your pack) or to copy it.', { name: viewed.name }) }}
      <button type="button" class="pill" data-test="back-to-mine" @click="look(pack.id)">{{ t('Back to my pack') }}</button>
    </p>

    <nav v-if="!only" class="groups" role="tablist" :aria-label="t('Kinds of homebrew')">
      <button v-for="g in groups" :key="g.id" type="button" role="tab" class="group" :aria-selected="group?.id === g.id" :data-test="`group-${g.id}`" @click="pick(g.kinds[0])">{{ g.label }}</button>
    </nav>
    <nav v-show="!only && group && group.kinds.length > 1" class="kinds" :aria-label="t('What to make')">
      <template v-for="g in groups" :key="g.id">
        <button v-for="id in g.kinds" v-show="group?.id === g.id" :key="id" type="button" class="chip" :class="{ active: kind === id }" :data-test="`kind-${id}`" @click="pick(id)">{{ kinds.find((k) => k.id === id).label }}</button>
      </template>
    </nav>

    <p v-if="pending" class="making panel" data-test="making">
      {{ t('Making a new entry for «{name}» ({kind}): save it and you come back to where you were.', { name: pending.name || labelOf(pending.from), kind: labelOf(pending.from) }) }}
      <button type="button" class="pill" data-test="making-cancel" @click="comeBack(null)">{{ t('Cancel, go back') }}</button>
    </p>
    <HomebrewCreatures v-if="kind === 'creatures'" :token="token" />
    <HomebrewAdventure v-else-if="kind === 'adventure'" :token="token" />
    <HomebrewEntries v-else-if="section" :key="section.id + (viewed ? '@' + viewed.id : '') + (pending ? '-making' : '') + (restore ? '-back' : '')" :token="token" :section="section" :restore="restore" :pack="viewed ? viewed.id : ''" :pack-name="viewed ? viewed.name : ''"
                     :start-new="!!pending" :prefill="prefill" @request-new="makeFor" @made="comeBack" />
  </section>
</template>

<style scoped>
.pack { display: flex; align-items: center; gap: 10px; flex-wrap: wrap; padding: 8px 12px; margin-bottom: 10px; }
.pack label { display: flex; align-items: center; gap: 8px; font-size: 0.85rem; color: var(--muted); }
.pack input { font: inherit; color: var(--ink); padding: 4px 10px; border: 1px solid var(--line); border-radius: 8px; background: var(--field); }
.groups { display: flex; flex-wrap: wrap; gap: 4px; border-bottom: 2px solid var(--green-dark); margin-bottom: 10px; }
.group { background: none; border: 0; border-bottom: 4px solid transparent; padding: 8px 14px; font: inherit; font-family: var(--display); font-weight: 700; font-size: 0.85rem; letter-spacing: 0.04em; text-transform: uppercase; color: var(--muted); cursor: pointer; }
.group[aria-selected='true'] { color: var(--green-dark); border-bottom-color: var(--red); }
.kinds { display: flex; flex-wrap: wrap; gap: 6px; margin-bottom: 10px; }
.chip, .pill { padding: 4px 14px; border: 1px solid var(--green-dark); border-radius: 20px; background: none; color: var(--green-dark); font: inherit; font-size: 0.85rem; font-weight: 600; cursor: pointer; white-space: nowrap; }
.chip:hover, .pill:hover:not(:disabled) { background: var(--parchment); }
.chip.active { background: var(--green-dark); color: var(--on-accent); }
.pill:disabled { opacity: 0.45; cursor: default; }
.looking { display: flex; align-items: center; gap: 8px; font-size: 0.85rem; color: var(--muted); margin-bottom: 10px; }
.looking select { font: inherit; color: var(--ink); padding: 4px 10px; border: 1px solid var(--line); border-radius: 8px; background: var(--field); }
.looking-note { padding: 8px 12px; margin-bottom: 10px; font-size: 0.9rem; display: flex; align-items: center; gap: 10px; flex-wrap: wrap; border-left: 3px solid var(--brown); }
.making { padding: 8px 12px; margin-bottom: 10px; display: flex; align-items: center; gap: 10px; flex-wrap: wrap; font-size: 0.9rem; }
.status { font-size: 0.85rem; color: var(--green-dark); }
.status.error { color: var(--danger); }
</style>
