<script setup>
// A DC20 character sheet: what the player chose and what is left now, with every number the book works out from them (the server's:
// src/systems/dc20). On a wide screen it is laid out like a printed sheet in three columns; on a phone, the same blocks one after another,
// in the order they are needed at the table.
//
// The player can change all of it but the class and the ancestries (the GM's). Changes go to the server a moment after they are made;
// what breaks a rule is allowed but shows in red until the GM approves it.
import { computed, onBeforeUnmount, ref, watch } from 'vue';
import { ApiError, apiSend } from '../../api.js';
import { t } from '../../i18n.js';
import { adopt, clone, diffDoc, issueFor } from '../../lib/sheetdoc.js';
import EntryPicker from '../../components/EntryPicker.vue';
import InlineCard from '../../components/InlineCard.vue';
import NumberField from '../../components/NumberField.vue';

const SAVE_DELAY_MS = 400;
const RETRY_MS = 3000;
const MASTERY = ['Untrained', 'Novice', 'Adept', 'Expert', 'Master', 'Grandmaster'];

const props = defineProps({
  me: { type: Object, required: true },
  token: { type: String, default: '' },
  patchPath: { type: String, default: '/me' }, // '/me' for a player, '/gm/characters/:id' for the GM
  readonly: { type: Boolean, default: false },  // only to look at (the creator's review)
});
const emit = defineEmits(['updated', 'goto-rules']);
const apiPrefix = computed(() => (props.patchPath.startsWith('/gm/') ? '/gm' : ''));

// ------------------------------------------------------------------------------------------------ editing (always on, like paper)
const lockedNow = ref(false);
const editing = computed(() => !props.readonly && !!props.me.doc && !props.me.locked && !lockedNow.value);
const draft = ref(props.me.doc ? clone(props.me.doc) : null);
const base = ref(props.me.doc ? clone(props.me.doc) : null);
const saveError = ref('');
let timer = null;
let saving = false;

watch(() => props.me.doc, (doc) => {
  if (!doc) return;
  draft.value = draft.value ? adopt(draft.value, base.value, doc) : clone(doc);
  base.value = clone(doc);
});
watch(draft, () => queueSave(), { deep: true });
onBeforeUnmount(() => clearTimeout(timer));

function queueSave(delay = SAVE_DELAY_MS) {
  if (!editing.value) return;
  clearTimeout(timer);
  timer = setTimeout(save, delay);
}

async function save() {
  if (saving || !editing.value || !draft.value) return;
  const sent = clone(draft.value);
  const set = diffDoc(base.value, sent);
  if (!Object.keys(set).length) return;
  saving = true;
  try {
    const fresh = await apiSend('PATCH', props.patchPath, props.token, { set });
    saveError.value = '';
    emit('updated', fresh);
    draft.value = adopt(draft.value, sent, fresh.doc);
    base.value = clone(fresh.doc);
  } catch (e) {
    if (e instanceof ApiError && e.status === 423) {
      lockedNow.value = true;
      saveError.value = e.message;
    } else if (e instanceof ApiError && e.status === 0) {
      saveError.value = t('Offline: your change will be sent when the connection is back.');
      queueSave(RETRY_MS);
    } else {
      saveError.value = e.message;            // the server said no: back to what it has
      draft.value = clone(props.me.doc);
      base.value = clone(props.me.doc);
    }
  } finally {
    saving = false;
  }
  if (editing.value && Object.keys(diffDoc(base.value, draft.value)).length) queueSave();
}

const num = (value, lo, hi) => Math.min(hi, Math.max(lo, Math.trunc(Number(value) || 0)));
const doc = computed(() => (editing.value ? draft.value : props.me.doc ?? {}));
const issues = computed(() => props.me.issues ?? []);
const flagged = (key) => !!issueFor(issues.value, key);
const signed = (v) => (v > 0 ? `+${v}` : `${v}`);

// ---- resources: what is left now, against the maximum the sheet works out
const pools = computed(() => [
  { key: 'hp', label: 'HP', name: t('Health Points'), max: props.me.hp.max, min: props.me.hp.deathThreshold, show: true },
  { key: 'sp', label: 'SP', name: t('Stamina Points'), max: props.me.sp.max, min: 0, show: props.me.sp.max > 0 || (doc.value.sp ?? 0) > 0 },
  { key: 'mp', label: 'MP', name: t('Mana Points'), max: props.me.mp.max, min: 0, show: props.me.mp.max > 0 || (doc.value.mp ?? 0) > 0 },
  { key: 'rest_points', label: 'RP', name: t('Rest Points'), max: props.me.rest.max, min: 0, show: true },
  { key: 'grit', label: 'GP', name: t('Grit Points'), max: props.me.grit.max, min: 0, show: true },
].filter((p) => p.show));
const now = (key) => doc.value?.[key] ?? 0;
const setPool = (p, value) => (draft.value[p.key] = num(value, p.min - 10, 999));
const step = (p, by) => setPool(p, now(p.key) + by);
const fill = (p) => setPool(p, p.max);
const pct = (p) => (p.max > 0 ? Math.max(0, Math.min(100, (now(p.key) / p.max) * 100)) : 0);
// the state of the character's HP: whole, Bloodied, Well-Bloodied, on Death's Door, dead
const hpState = computed(() => {
  const hp = now('hp');
  const h = props.me.hp;
  if (hp <= h.deathThreshold) return { id: 'dead', label: t('Dead') };
  if (hp <= 0) return { id: 'door', label: t("Death's Door") };
  if (hp <= h.wellBloodied) return { id: 'well', label: t('Well-Bloodied') };
  if (hp <= h.bloodied) return { id: 'bloodied', label: t('Bloodied') };
  return null;
});
function rest(kind) {
  // a Long Rest (the whole of it): everything back. The Rest Points that heal are spent by hand, as the table decides.
  if (kind !== 'long') return;
  for (const p of pools.value) draft.value[p.key] = p.max;
  draft.value.temp_hp = 0;
}

// ---- level, subclass
const levels = computed(() => Array.from({ length: props.me.limits?.level ?? 10 }, (_, i) => i + 1));
const setLevel = (v) => (draft.value.level = num(v, 1, props.me.limits?.level ?? 10));

// ---- attributes and skills
const setAttribute = (key, v) => (draft.value.attributes[key] = num(v, -5, 10));
const masteryOf = (s) => doc.value?.skills?.[s.id] ?? 0;
const setMastery = (field, id, v) => {
  draft.value[field] = { ...(draft.value[field] ?? {}), [id]: num(v, 0, 5) };
};
const skillBonus = (s) => {
  const attr = s.attribute === 'prime' ? props.me.prime.value : (props.me.attributes.find((a) => a.key === s.attribute)?.value ?? 0);
  return attr + 2 * masteryOf(s);
};
const pointsLine = (p) => `${p.spent} / ${p.total}`;
function addTrade(entry) { setMastery('trades', entry.name, Math.max(1, draft.value.trades?.[entry.name] ?? 0)); }
function addLanguage(entry) { draft.value.languages = { ...(draft.value.languages ?? {}), [entry.name]: Math.max(1, draft.value.languages?.[entry.name] ?? 0) }; }
const setLanguage = (id, v) => (draft.value.languages = { ...(draft.value.languages ?? {}), [id]: num(v, 0, 2) });

// ---- conditions: on or off; the ones that stack ("Bleeding X") carry their number
const activeConditions = computed(() => props.me.conditions.filter((c) => (doc.value?.conditions?.[c.id] ?? 0) > 0));
const conditionValue = (c) => doc.value?.conditions?.[c.id] ?? 0;
function setCondition(c, v) {
  const next = { ...(draft.value.conditions ?? {}) };
  const n = num(v, 0, 20);
  if (n > 0) next[c.id] = c.stacks ? n : 1;
  else delete next[c.id];
  draft.value.conditions = next;
}
const toggleCondition = (c) => setCondition(c, conditionValue(c) > 0 ? 0 : 1);
const showAllConditions = ref(false);

// ---- lists of cards: maneuvers, spells, talents, weapons
function addCard(list, entry) {
  if (!entry?.name) return;
  const items = draft.value[list] ?? [];
  if (items.some((r) => (r.key && r.key === entry.key) || r.name === entry.name)) return;
  draft.value[list] = [...items, { name: entry.name, key: entry.key ?? '' }];
}
function removeCard(list, i) {
  const items = [...(draft.value[list] ?? [])];
  items.splice(i, 1);
  draft.value[list] = items;
}
const typeOfKey = (key) => ({ spell: 'spells', maneuver: 'maneuvers', talent: 'talents', feature: 'features', trait: 'traits', weapon: 'weapons',
  focus: 'focuses', armor: 'armor', shield: 'shields', condition: 'conditions', skill: 'skills', trade: 'trades', language: 'languages',
  ancestry: 'ancestries', class: 'classes' })[key?.split('/')?.[1]] ?? null;
function follow(key) {
  const type = typeOfKey(key);
  if (key && type) emit('goto-rules', { key, type });
}
const fieldOf = (item, label) => item?.fields?.find((f) => f.label === label)?.value ?? '';
function wear(slot, entry) { draft.value[slot] = entry ? { name: entry.name, key: entry.key ?? '' } : null; }

// ---- inventory and coins
function addItem() { draft.value.inventory = [...(draft.value.inventory ?? []), { name: '', count: 1 }]; }
function removeItem(i) {
  const items = [...draft.value.inventory];
  items.splice(i, 1);
  draft.value.inventory = items;
}
const COINS = [['platinum', 'PP'], ['gold', 'GP'], ['silver', 'SP'], ['copper', 'CP']];
// a weapon's kind and properties in one line: the subtitle's parts the properties say already are left out
function weaponLine(w) {
  const props = fieldOf(w, 'Properties');
  const listed = props.split(',').map((x) => x.trim().toLowerCase());
  const kind = (w.subtitle ?? '').split('·').map((x) => x.trim()).filter((x) => x && !listed.includes(x.toLowerCase()));
  return [...kind, props, fieldOf(w, 'Range') && `${t('Range')} ${fieldOf(w, 'Range')}`].filter(Boolean).join(' · ');
}
const setCoin = (key, v) => (draft.value.coins = { ...(draft.value.coins ?? {}), [key]: num(v, 0, 999999) });

const knownLine = (have, can) => (can > 0 ? `${have} / ${can}` : `${have}`);
const identity = computed(() => [props.me.ancestries.map((a) => a.name).join(' / '), props.me.class?.name].filter(Boolean).join(' · '));
</script>

<template>
  <section class="dc-sheet" :class="{ editing }" :aria-label="t('Character sheet')" data-test="dc20-sheet">
    <div v-if="me.locked || lockedNow || saveError" class="dc-tools">
      <span v-if="me.locked || lockedNow" class="locked-note" data-test="locked">{{ t('Your GM has locked your sheet.') }}</span>
      <span v-if="saveError" class="error small" data-test="save-error">{{ saveError }}</span>
    </div>
    <div v-if="issues.length" class="dc-issues" data-test="issues">
      <div v-for="i in issues" :key="i.key" class="issue" :class="i.status" data-test="issue">
        <b>{{ i.status === 'rejected' ? t('Your GM says no') : t('Rule check') }}</b> {{ i.message }}
        <span class="muted small">{{ i.status === 'rejected' ? t(' — change it back yourself.') : t(' — your GM will look at it.') }}</span>
      </div>
    </div>

    <!-- who -->
    <header class="dc-head">
      <div class="dc-name">
        <input v-if="editing" v-model="draft.name" class="edit big" maxlength="80" :aria-label="t('Name')" data-test="name" />
        <h2 v-else data-test="name">{{ me.name }}</h2>
        <input v-if="editing" v-model="draft.nickname" class="edit" maxlength="80" :placeholder="t('Nickname')" :aria-label="t('Nickname')" />
        <span v-else-if="me.nickname" class="muted">"{{ me.nickname }}"</span>
      </div>
      <div class="dc-ident">
        <span class="level-badge" data-test="level">
          {{ t('Level') }}
          <select v-if="editing" :value="doc.level ?? 1" :aria-label="t('Level')" data-test="level-select" @change="setLevel($event.target.value)">
            <option v-for="l in levels" :key="l" :value="l">{{ l }}</option>
          </select>
          <b v-else>{{ me.level }}</b>
        </span>
        <span class="ident" data-test="identity">{{ identity }}</span>
        <span v-if="me.class?.kind" class="chip">{{ me.class.kind }}</span>
        <label v-if="me.level >= 3 && me.subclasses?.length" class="subclass">
          {{ t('Subclass') }}
          <select v-if="editing" v-model="draft.subclass" data-test="subclass-select">
            <option value="">—</option>
            <option v-for="s in me.subclasses" :key="s" :value="s">{{ s }}</option>
          </select>
          <b v-else>{{ me.subclass || '—' }}</b>
        </label>
        <span v-if="me.player" class="muted small">{{ t('Player') }}: {{ me.player }}</span>
      </div>
    </header>

    <!-- what is left: HP, SP, MP, Rest and Grit Points -->
    <div class="dc-pools" data-test="pools">
      <div v-for="p in pools" :key="p.key" class="pool" :class="[p.key, p.key === 'hp' && hpState ? hpState.id : '']" :data-test="`pool-${p.key}`">
        <div class="pool-top">
          <span class="pool-label" :title="p.name">{{ p.label }}</span>
          <span class="pool-value"><b data-test="pool-now">{{ now(p.key) }}</b> / {{ p.max }}</span>
        </div>
        <div class="bar"><div class="fill" :style="{ width: pct(p) + '%' }"></div></div>
        <div v-if="editing" class="pool-edit">
          <button type="button" class="pm" :aria-label="t('Less')" @click="step(p, -1)">−</button>
          <NumberField :model-value="now(p.key)" :min="p.min - 10" :max="999" :aria-label="p.name" @update:model-value="(v) => setPool(p, v)" />
          <button type="button" class="pm" :aria-label="t('More')" @click="step(p, 1)">+</button>
          <button type="button" class="pm fill-btn" :title="t('Full')" @click="fill(p)">⟲</button>
        </div>
        <div v-if="p.key === 'hp'" class="pool-notes small">
          <span v-if="hpState" class="hp-state" data-test="hp-state">{{ hpState.label }}</span>
          <span>{{ t('Bloodied') }} ≤ {{ me.hp.bloodied }}</span>
          <span>{{ t("Death's Door") }} {{ me.hp.deathThreshold }}</span>
          <span v-if="editing || (doc.temp_hp ?? 0) > 0" class="temp">
            {{ t('Temp') }}
            <NumberField v-if="editing" v-model="draft.temp_hp" :min="0" :max="99" :aria-label="t('Temporary HP')" />
            <b v-else>{{ doc.temp_hp }}</b>
          </span>
        </div>
      </div>
      <button v-if="editing" type="button" class="btn secondary small-btn long-rest" data-test="long-rest" @click="rest('long')">{{ t('Long Rest') }}</button>
    </div>

    <div class="dc-grid">
      <!-- column 1: attributes, defenses, checks -->
      <div class="col">
        <section class="block" data-test="attributes">
          <h3>{{ t('Attributes') }} <span class="muted small">{{ t('Prime') }} {{ signed(me.prime.value) }} · CM {{ signed(me.combatMastery) }}</span></h3>
          <div class="attrs">
            <div v-for="a in me.attributes" :key="a.key" class="attr" :class="{ prime: a.prime, bad: flagged(`attr:${a.key}`) }" :data-test="`attr-${a.key}`">
              <span class="attr-short">{{ a.short }}</span>
              <NumberField v-if="editing" :model-value="draft.attributes?.[a.key] ?? 0" :min="-5" :max="10" :aria-label="a.name" @update:model-value="(v) => setAttribute(a.key, v)" />
              <span v-else class="attr-value">{{ signed(a.value) }}</span>
              <span class="attr-name">{{ a.name }}</span>
              <span class="attr-save" :title="t('Save')">{{ t('Save') }} {{ signed(a.save) }}</span>
            </div>
          </div>
        </section>

        <section class="block" data-test="defenses">
          <h3>{{ t('Defenses') }}</h3>
          <div class="defenses">
            <div v-for="d in [['pd', 'PD', 'Precision Defense'], ['ad', 'AD', 'Area Defense']]" :key="d[0]" class="defense" :data-test="`def-${d[0]}`">
              <span class="def-label" :title="d[2]">{{ d[1] }}</span>
              <span class="def-value">{{ me.defenses[d[0]].value }}</span>
              <span class="def-sub small">Heavy {{ me.defenses[d[0]].heavy }} · Brutal {{ me.defenses[d[0]].brutal }}</span>
              <label v-if="editing" class="bonus small">{{ t('Bonus') }}
                <NumberField v-model="draft[`${d[0]}_bonus`]" :min="-99" :max="99" :aria-label="`${d[1]} ${t('Bonus')}`" />
              </label>
            </div>
          </div>
          <div class="chips">
            <span v-for="r in [['pdr', 'PDR'], ['edr', 'EDR'], ['mdr', 'MDR']]" :key="r[0]" class="chip" :class="{ on: me.defenses[r[0]] }">{{ r[1] }}</span>
          </div>
        </section>

        <section class="block" data-test="checks">
          <h3>{{ t('Combat') }}</h3>
          <dl class="stats">
            <div><dt>Attack Check</dt><dd>{{ signed(me.checks.attack) }}</dd></div>
            <div><dt>Spell Check</dt><dd>{{ signed(me.checks.spell) }}</dd></div>
            <div><dt>Martial Check</dt><dd>{{ signed(me.checks.martial) }}</dd></div>
            <div><dt>Save DC</dt><dd data-test="save-dc">{{ me.checks.saveDc }}</dd></div>
            <div><dt>Initiative</dt><dd>{{ signed(me.checks.initiative) }}</dd></div>
            <div><dt>Speed</dt><dd>{{ me.movement.speed }}</dd></div>
            <div><dt>Jump</dt><dd>{{ me.movement.jump }}</dd></div>
            <div><dt>Combat Mastery</dt><dd>{{ signed(me.combatMastery) }}</dd></div>
          </dl>
          <p v-if="me.movement.agilityDisadvantage" class="small warn">{{ t('Armor: DisADV on Agility Checks.') }}</p>
          <p v-if="me.class?.combatTraining" class="small muted">{{ t('Combat Training') }}: {{ me.class.combatTraining }}</p>
        </section>

        <section class="block" data-test="conditions">
          <h3>{{ t('Conditions') }}
            <button type="button" class="link small" @click="showAllConditions = !showAllConditions">{{ showAllConditions ? t('Hide') : t('All') }}</button>
          </h3>
          <p v-if="!activeConditions.length && !showAllConditions" class="muted small">{{ t('None') }}</p>
          <div class="conditions">
            <template v-for="c in (showAllConditions ? me.conditions : activeConditions)" :key="c.id">
              <span class="cond" :class="{ on: conditionValue(c) > 0 }" :data-test="`cond-${c.name}`">
                <button v-if="editing" type="button" class="cond-toggle" :aria-pressed="conditionValue(c) > 0" @click="toggleCondition(c)">{{ c.name }}</button>
                <span v-else>{{ c.name }}</span>
                <template v-if="c.stacks && conditionValue(c) > 0">
                  <NumberField v-if="editing" :model-value="conditionValue(c)" :min="0" :max="20" :aria-label="c.name" @update:model-value="(v) => setCondition(c, v)" />
                  <b v-else>{{ conditionValue(c) }}</b>
                </template>
                <button type="button" class="info" :aria-label="t('Rules')" @click="follow(c.key)">?</button>
              </span>
            </template>
          </div>
        </section>
      </div>

      <!-- column 2: skills, trades, languages -->
      <div class="col">
        <section class="block" data-test="skills">
          <h3>{{ t('Skills') }} <span class="small" :class="{ warn: flagged('points:skills') }">{{ t('Points') }} {{ pointsLine(me.points.skills) }}</span></h3>
          <table class="skills">
            <tbody>
              <tr v-for="s in me.skills" :key="s.id" :class="{ bad: flagged(`skill:${s.id}`), dis: s.disadvantage }" :data-test="`skill-${s.id}`">
                <td class="s-name"><button type="button" class="link" @click="follow(s.key)">{{ s.name }}</button> <span class="muted small">{{ s.attributeShort }}</span></td>
                <td class="s-mastery">
                  <select v-if="editing" :value="masteryOf(s)" :aria-label="`${s.name}: ${t('Mastery')}`" @change="setMastery('skills', s.id, $event.target.value)">
                    <option v-for="(m, i) in MASTERY" :key="m" :value="i">{{ m }}</option>
                  </select>
                  <span v-else class="pips" :title="s.masteryName"><i v-for="i in 5" :key="i" :class="{ on: i <= s.mastery }"></i></span>
                </td>
                <td class="s-bonus">{{ signed(editing ? skillBonus(s) : s.bonus) }}</td>
              </tr>
            </tbody>
          </table>
        </section>

        <section class="block" data-test="trades">
          <h3>{{ t('Trades') }} <span class="small">{{ t('Points') }} {{ pointsLine(me.points.trades) }}</span></h3>
          <p v-if="!me.trades.length" class="muted small">{{ t('None') }}</p>
          <div v-for="tr in me.trades" :key="tr.id" class="row" :class="{ bad: flagged(`trade:${tr.id}`) }" :data-test="`trade-${tr.id}`">
            <span class="grow">{{ tr.name }} <span class="muted small">{{ tr.category }}</span></span>
            <select v-if="editing" :value="draft.trades?.[tr.id] ?? 0" :aria-label="tr.name" @change="setMastery('trades', tr.id, $event.target.value)">
              <option v-for="(m, i) in MASTERY" :key="m" :value="i">{{ i ? m : t('Remove') }}</option>
            </select>
            <span v-else class="muted small">{{ tr.masteryName }}</span>
            <b>{{ signed(tr.bonus) }}</b>
          </div>
          <EntryPicker v-if="editing" :token="token" :prefix="apiPrefix" type="trades" :label="t('Add a trade')" @pick="addTrade" />
        </section>

        <section class="block" data-test="languages">
          <h3>{{ t('Languages') }} <span class="small">{{ t('Points') }} {{ pointsLine(me.points.languages) }}</span></h3>
          <div v-for="l in me.languages" :key="l.id" class="row" :data-test="`language-${l.id}`">
            <span class="grow">{{ l.name }}</span>
            <select v-if="editing && l.id !== 'Common'" :value="draft.languages?.[l.id] ?? 0" :aria-label="l.name" @change="setLanguage(l.id, $event.target.value)">
              <option :value="0">{{ t('Remove') }}</option>
              <option :value="1">Limited</option>
              <option :value="2">Fluent</option>
            </select>
            <span v-else class="muted small">{{ l.fluency }}</span>
          </div>
          <EntryPicker v-if="editing" :token="token" :prefix="apiPrefix" type="languages" :label="t('Add a language')" @pick="addLanguage" />
        </section>
      </div>

      <!-- column 3: what the character can do, and carries -->
      <div class="col">
        <section class="block" data-test="features">
          <h3>{{ t('Class Features') }}</h3>
          <InlineCard v-for="f in me.features" :key="f.key" :entry="f" type="features" :token="token" :prefix="apiPrefix" @follow="follow" />
          <p v-if="!me.features.length" class="muted small">{{ t('None') }}</p>
        </section>

        <section class="block" data-test="traits">
          <h3>{{ t('Ancestry Traits') }} <span class="small" :class="{ warn: flagged('points:ancestry') }">{{ t('Points') }} {{ pointsLine(me.points.ancestry) }}</span></h3>
          <div v-for="tr in me.traits" :key="tr.key || tr.name" class="with-note">
            <InlineCard :entry="tr" type="traits" :token="token" :prefix="apiPrefix" @follow="follow" />
            <span v-if="tr.choice" class="muted small note">({{ tr.choice }})</span>
          </div>
          <p v-if="!me.traits.length" class="muted small">{{ t('None') }}</p>
        </section>

        <section v-for="list in [['maneuvers', 'Maneuvers', me.known.maneuvers], ['spells', 'Spells', me.known.spells], ['talents', 'Talents', 0]]" :key="list[0]" class="block"
                 :data-test="list[0]">
          <template v-if="list[0] !== 'maneuvers' || me.known.maneuvers || me.maneuvers.length || editing">
            <h3>{{ t(list[1]) }} <span class="small" :class="{ warn: list[2] && me[list[0]].length > list[2] }">{{ knownLine(me[list[0]].length, list[2]) }}</span></h3>
            <div v-for="(c, i) in me[list[0]]" :key="c.key || c.name" class="with-remove">
              <InlineCard :entry="c" :type="list[0]" :token="token" :prefix="apiPrefix" @follow="follow" />
              <button v-if="editing" type="button" class="x" :aria-label="t('Remove')" @click="removeCard(list[0], i)">×</button>
            </div>
            <EntryPicker v-if="editing" :token="token" :prefix="apiPrefix" :type="list[0]" :label="t('Add')" @pick="(e) => addCard(list[0], e)" />
          </template>
        </section>

        <section class="block" data-test="equipment">
          <h3>{{ t('Equipment') }}</h3>
          <div v-for="(w, i) in me.equipment.weapons" :key="w.key || w.name" class="weapon" data-test="weapon">
            <div class="row">
              <button type="button" class="link grow" @click="follow(w.key)">{{ w.name }}</button>
              <span v-if="fieldOf(w, 'Damage')" class="dmg" :title="t('Damage')">{{ fieldOf(w, 'Damage') }}</span>
              <button v-if="editing" type="button" class="x" :aria-label="t('Remove')" @click="removeCard('weapons', i)">×</button>
            </div>
            <div class="muted small">{{ weaponLine(w) }}</div>
          </div>
          <EntryPicker v-if="editing" :token="token" :prefix="apiPrefix" type="weapons" :label="t('Add a weapon')" @pick="(e) => addCard('weapons', e)" />
          <EntryPicker v-if="editing" :token="token" :prefix="apiPrefix" type="focuses" :label="t('Add a spell focus')" @pick="(e) => addCard('weapons', e)" />
          <div v-for="slot in [['armor', 'Armor', 'armor'], ['shield', 'Shield', 'shields']]" :key="slot[0]" class="row worn" :data-test="`worn-${slot[0]}`">
            <span class="k">{{ t(slot[1]) }}</span>
            <span class="grow">
              <button v-if="me.equipment[slot[0]]" type="button" class="link" @click="follow(me.equipment[slot[0]].key)">{{ me.equipment[slot[0]].name }}</button>
              <span v-else class="muted">—</span>
            </span>
            <EntryPicker v-if="editing" :token="token" :prefix="apiPrefix" :type="slot[2]" :label="t('Change')" @pick="(e) => wear(slot[0], e)" />
            <button v-if="editing && me.equipment[slot[0]]" type="button" class="x" :aria-label="t('Remove')" @click="wear(slot[0], null)">×</button>
          </div>

          <h4>{{ t('Inventory') }}</h4>
          <div v-for="(it, i) in (editing ? draft.inventory : me.equipment.inventory)" :key="i" class="row item" data-test="item">
            <template v-if="editing">
              <input v-model="it.name" class="edit grow" maxlength="80" :aria-label="t('Item')" />
              <NumberField v-model="it.count" :min="1" :max="9999" :aria-label="t('Count')" />
              <button type="button" class="x" :aria-label="t('Remove')" @click="removeItem(i)">×</button>
            </template>
            <template v-else><span class="grow">{{ it.name }}</span><span v-if="(it.count ?? 1) > 1" class="muted">×{{ it.count }}</span></template>
          </div>
          <button v-if="editing" type="button" class="btn secondary small-btn" data-test="add-item" @click="addItem">{{ t('Add an item') }}</button>
          <div class="coins">
            <span v-for="c in COINS" :key="c[0]" class="coin">
              <span class="k">{{ c[1] }}</span>
              <NumberField v-if="editing" :model-value="draft.coins?.[c[0]] ?? 0" :min="0" :max="999999" :aria-label="c[0]" @update:model-value="(v) => setCoin(c[0], v)" />
              <b v-else>{{ me.equipment.coins?.[c[0]] ?? 0 }}</b>
            </span>
          </div>
        </section>

        <section class="block" data-test="about">
          <h3>{{ t('Notes') }}</h3>
          <label class="small muted">{{ t('Appearance') }}</label>
          <textarea v-if="editing" v-model="draft.appearance" class="edit" rows="2" maxlength="1500"></textarea>
          <p v-else class="pre">{{ me.about.appearance }}</p>
          <label class="small muted">{{ t('Notes') }}</label>
          <textarea v-if="editing" v-model="draft.notes" class="edit" rows="4" maxlength="4000"></textarea>
          <p v-else class="pre">{{ me.about.notes }}</p>
          <details v-if="editing" class="adjust">
            <summary class="small">{{ t('Adjustments') }}</summary>
            <div class="adjust-grid small">
              <label v-for="b in [['hp_bonus', 'Max HP'], ['sp_bonus', 'Max SP'], ['mp_bonus', 'Max MP'], ['speed_bonus', 'Speed']]" :key="b[0]">
                {{ b[1] }} <NumberField v-model="draft[b[0]]" :min="-99" :max="99" :aria-label="b[1]" />
              </label>
              <label v-for="b in [['pdr', 'PDR'], ['edr', 'EDR'], ['mdr', 'MDR']]" :key="b[0]">
                <input type="checkbox" :checked="(draft[b[0]] ?? 0) > 0" @change="draft[b[0]] = $event.target.checked ? 1 : 0" /> {{ b[1] }}
              </label>
            </div>
          </details>
        </section>
      </div>
    </div>
  </section>
</template>

<style scoped>
.dc-sheet { display: flex; flex-direction: column; gap: 12px; min-width: 0; max-width: 100%; box-sizing: border-box; }
.dc-tools, .dc-issues { display: flex; flex-direction: column; gap: 6px; }
.issue { background: var(--bad-bg); border: 1px solid var(--red); border-radius: 8px; padding: 6px 10px; }
.issue.rejected { background: var(--issue-strong-2); }
.dc-head { display: flex; flex-wrap: wrap; justify-content: space-between; align-items: flex-end; gap: 8px; border-bottom: 2px solid var(--brown); padding-bottom: 8px; }
.dc-name { display: flex; align-items: baseline; gap: 10px; flex-wrap: wrap; }
.dc-name h2 { margin: 0; font-family: var(--display); font-size: 1.8rem; color: var(--brown); }
.dc-name .big { font-family: var(--display); font-size: 1.4rem; min-width: 12ch; }
.dc-ident { display: flex; align-items: center; gap: 8px; flex-wrap: wrap; }
.level-badge { background: var(--brown); color: var(--cream); border-radius: 999px; padding: 3px 10px; font-family: var(--display); }
.level-badge select { background: transparent; color: var(--cream); border: none; font: inherit; }
.level-badge select option { color: var(--ink); }
.ident { font-family: var(--display); font-size: 1.1rem; }
.chip { border: 1px solid var(--line); border-radius: 999px; padding: 1px 8px; font-size: 0.75rem; text-transform: capitalize; color: var(--muted); }
.chip.on { background: var(--green); color: var(--cream); border-color: var(--green-dark); }
.subclass { font-size: 0.85rem; }

.dc-pools { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(150px, 45%), 1fr)); gap: 8px; align-items: stretch; }
.pool { background: var(--cream); border: 1px solid var(--line); border-radius: var(--radius); padding: 8px 10px; display: flex; flex-direction: column; gap: 4px; }
.pool-top { display: flex; justify-content: space-between; align-items: baseline; }
.pool-label { font-family: var(--display); font-weight: bold; color: var(--brown); }
.pool-value b { font-size: 1.4rem; }
.bar { height: 6px; background: var(--parchment-dark); border-radius: 3px; overflow: hidden; }
.fill { height: 100%; background: var(--green); transition: width 0.2s; }
.pool.hp .fill { background: var(--red); }
.pool.mp .fill { background: var(--mp); }
.pool.sp .fill { background: var(--yellow); }
.pool.bloodied, .pool.well { border-color: var(--red); }
.pool.door, .pool.dead { border-color: var(--red-dark); background: var(--bad-strong); }
.pool-edit { display: flex; gap: 4px; align-items: center; }
.pool-edit :deep(input) { width: 4em; text-align: center; }
.pm { min-width: 28px; border: 1px solid var(--line); background: var(--parchment); border-radius: 6px; cursor: pointer; }
.pool-notes { display: flex; flex-wrap: wrap; gap: 4px 10px; color: var(--muted); }
.hp-state { color: var(--red-dark); font-weight: bold; }
.temp :deep(input) { width: 3em; }
.long-rest { align-self: center; justify-self: start; }

.dc-grid { display: grid; grid-template-columns: minmax(0, 1fr); gap: 12px; }
@media (min-width: 900px) { .dc-grid { grid-template-columns: minmax(0, 1fr) minmax(0, 1fr) minmax(0, 1.2fr); } }
.col { display: flex; flex-direction: column; gap: 12px; min-width: 0; }
.block :deep(.entry-link) { flex-wrap: wrap; white-space: normal; text-align: left; }
.block :deep(.entry-link-sub) { white-space: normal; }
.block { min-width: 0; overflow-wrap: anywhere; background: var(--cream); border: 1px solid var(--line); border-radius: var(--radius); padding: 10px 12px; }
.block h3 { margin: 0 0 8px; font-family: var(--display); font-size: 1rem; color: var(--brown); display: flex; justify-content: space-between; align-items: baseline; gap: 6px; }
.block h4 { margin: 10px 0 4px; font-size: 0.85rem; color: var(--muted); text-transform: uppercase; letter-spacing: 0.05em; }

.attrs { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 8px; }
.attr { border: 1px solid var(--line); border-radius: 8px; padding: 6px; display: grid; grid-template-columns: auto 1fr; grid-template-areas: 'short value' 'name name' 'save save'; align-items: center; background: var(--paper); }
.attr.prime { border: 2px solid var(--green); }
.attr.bad { border-color: var(--red); background: var(--bad-bg); }
.attr-short { grid-area: short; font-family: var(--display); font-weight: bold; color: var(--brown); }
.attr-value, .attr :deep(input) { grid-area: value; font-size: 1.5rem; font-weight: bold; text-align: right; }
.attr :deep(input) { width: 3em; justify-self: end; font-size: 1.1rem; }
.attr-name { grid-area: name; font-size: 0.75rem; color: var(--muted); }
.attr-save { grid-area: save; font-size: 0.8rem; }

.defenses { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 8px; }
.defense { display: flex; flex-direction: column; align-items: center; border: 1px solid var(--line); border-radius: 8px; padding: 6px; background: var(--paper); }
.def-label { font-family: var(--display); color: var(--brown); font-weight: bold; }
.def-value { font-size: 1.8rem; font-weight: bold; line-height: 1.1; }
.def-sub { color: var(--muted); }
.bonus :deep(input) { width: 3em; }
.chips { display: flex; gap: 6px; margin-top: 8px; }

.stats { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 2px 12px; margin: 0; }
.stats div { display: flex; justify-content: space-between; border-bottom: 1px dotted var(--line); padding: 2px 0; }
.stats dt { color: var(--muted); font-size: 0.85rem; }
.stats dd { margin: 0; font-weight: bold; }
.warn { color: var(--red-dark); }

.conditions { display: flex; flex-wrap: wrap; gap: 6px; }
.cond { display: inline-flex; align-items: center; gap: 4px; border: 1px solid var(--line); border-radius: 999px; padding: 1px 4px 1px 8px; font-size: 0.85rem; background: var(--paper); }
.cond.on { background: var(--bad-strong); border-color: var(--red); }
.cond-toggle { border: none; background: none; cursor: pointer; font: inherit; padding: 0; }
.cond :deep(input) { width: 2.6em; }
.info { border: none; background: var(--parchment-dark); border-radius: 50%; width: 18px; height: 18px; font-size: 0.7rem; cursor: pointer; }

.skills { width: 100%; border-collapse: collapse; }
.skills td { padding: 3px 2px; border-bottom: 1px dotted var(--line); }
.skills tr.bad td { background: var(--bad-bg); }
.skills tr.dis .s-bonus { color: var(--red-dark); }
.s-bonus { text-align: right; font-weight: bold; width: 3em; }
.s-mastery { text-align: center; }
.s-mastery select, .row select { max-width: 7.5em; }
.pool { min-width: 0; }
.pool-edit :deep(input) { min-width: 0; }
.pips { display: inline-flex; gap: 3px; }
.pips i { width: 9px; height: 9px; border-radius: 50%; border: 1px solid var(--brown); }
.pips i.on { background: var(--brown); }

.row { display: flex; align-items: center; gap: 6px; padding: 2px 0; }
.row.bad { background: var(--bad-bg); }
.grow { flex: 1; min-width: 0; }
.link { background: none; border: none; padding: 0; color: var(--green-dark); cursor: pointer; font: inherit; text-align: left; }
.x { border: none; background: none; color: var(--red-dark); font-size: 1.1rem; cursor: pointer; }
.with-remove, .with-note { display: flex; align-items: flex-start; gap: 4px; }
.with-remove > :first-child, .with-note > :first-child { flex: 1; min-width: 0; }
.note { padding-top: 6px; }
.weapon { border-bottom: 1px dotted var(--line); padding: 4px 0; }
.dmg { font-weight: bold; }
.worn .k, .coin .k { font-size: 0.8rem; color: var(--muted); }
.worn .k { min-width: 4em; }
.item :deep(input[type='number']), .item :deep(.number-field) { width: 4em; }
.coins { display: flex; gap: 6px 18px; flex-wrap: wrap; margin-top: 8px; }
.coin { display: inline-flex; align-items: center; gap: 4px; }
.coin :deep(input) { width: 5em; }
.pre { white-space: pre-wrap; margin: 2px 0 8px; }
textarea.edit { width: 100%; box-sizing: border-box; }
.adjust { margin-top: 8px; }
.adjust-grid { display: grid; grid-template-columns: 1fr 1fr; gap: 6px; margin-top: 6px; }
.adjust-grid :deep(input) { width: 3.5em; }
</style>
