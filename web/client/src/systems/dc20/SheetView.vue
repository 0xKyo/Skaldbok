<script setup>
// A DC20 character sheet: what the player chose and what is left now, with every number the book works out from them (the server's:
// src/systems/dc20). On a wide screen (and printed) it is laid out as the book's character sheet, on one page; on a phone, the same blocks
// one after another.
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
const FLUENCY = ['', 'Limited', 'Fluent'];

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

// HP has a box of its own; the rest are the sheet's Resources
const hp = computed(() => pools.value.find((p) => p.key === 'hp'));
const resources = computed(() => pools.value.filter((p) => p.key !== 'hp'));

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
// the printed sheet's left column: Prime with the skills that use it, then each attribute with its own
const groups = computed(() => [{ key: 'prime' }, ...props.me.attributes.map((a) => ({ key: a.key, attribute: a }))]
  .map((g) => ({ ...g, skills: props.me.skills.filter((s) => s.attribute === g.key) })));
const tradeMastery = (tr) => (editing.value ? doc.value.trades?.[tr.id] ?? 0 : Math.max(0, MASTERY.indexOf(tr.masteryName)));
const pointsLine = (p) => `${p.spent} / ${p.total}`;
function addTrade(entry) { setMastery('trades', entry.name, Math.max(1, draft.value.trades?.[entry.name] ?? 0)); }
function addLanguage(entry) { draft.value.languages = { ...(draft.value.languages ?? {}), [entry.name]: Math.max(1, draft.value.languages?.[entry.name] ?? 0) }; }
const fluencyOf = (l) => (editing.value && l.id !== 'Common' ? draft.value.languages?.[l.id] ?? 0 : Math.max(0, FLUENCY.indexOf(l.fluency)));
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
  ancestry: 'ancestries', class: 'classes', magicitem: 'items' })[key?.split('/')?.[1]] ?? null;
function follow(key) {
  const type = typeOfKey(key);
  if (key && type) emit('goto-rules', { key, type });
}
const fieldOf = (item, label) => item?.fields?.find((f) => f.label === label)?.value ?? '';
function wear(slot, entry) { draft.value[slot] = entry ? { name: entry.name, key: entry.key ?? '' } : null; }

// ---- inventory and coins
function addItem() { draft.value.inventory = [...(draft.value.inventory ?? []), { name: '', count: 1 }]; }
function addMagicItem(entry) {
  if (entry?.name) draft.value.inventory = [...(draft.value.inventory ?? []), { name: entry.name, key: entry.key ?? '', count: 1 }];
}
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

    <!-- who: the band across the top of the printed sheet -->
    <header class="dc-head card">
      <div class="who">
        <div class="field-line">
          <span class="k">{{ t('Player') }}</span>
          <span class="v">{{ me.player || '—' }}</span>
        </div>
        <div class="field-line">
          <span class="k">{{ t('Name') }}</span>
          <input v-if="editing" v-model="draft.name" class="edit big" maxlength="80" :aria-label="t('Name')" data-test="name" />
          <h2 v-else data-test="name">{{ me.name }}</h2>
          <input v-if="editing" v-model="draft.nickname" class="edit nick" maxlength="80" :placeholder="t('Nickname')" :aria-label="t('Nickname')" />
          <span v-else-if="me.nickname" class="muted">"{{ me.nickname }}"</span>
        </div>
      </div>
      <span class="mark" aria-hidden="true">DC20</span>
      <div class="who" data-test="identity">
        <div class="field-line">
          <span class="k">{{ t('Class') }}</span>
          <span class="v">{{ me.class?.name }}</span>
          <template v-if="me.level >= 3 && me.subclasses?.length">
            <select v-if="editing" v-model="draft.subclass" :aria-label="t('Subclass')" data-test="subclass-select">
              <option value="">—</option>
              <option v-for="s in me.subclasses" :key="s" :value="s">{{ s }}</option>
            </select>
            <span v-else>{{ me.subclass || '—' }}</span>
          </template>
          <span v-if="me.class?.kind" class="chip">{{ me.class.kind }}</span>
        </div>
        <div class="field-line">
          <span class="k">{{ t('Ancestry') }}</span>
          <span class="v">{{ me.ancestries.map((a) => a.name).join(' / ') }}</span>
        </div>
      </div>
      <div class="rank">
        <span class="level-badge" data-test="level">
          <span class="k">{{ t('Level') }}</span>
          <select v-if="editing" :value="doc.level ?? 1" :aria-label="t('Level')" data-test="level-select" @change="setLevel($event.target.value)">
            <option v-for="l in levels" :key="l" :value="l">{{ l }}</option>
          </select>
          <b v-else>{{ me.level }}</b>
        </span>
        <span class="level-badge"><span class="k">{{ t('Combat Mastery') }}</span><b>{{ signed(me.combatMastery) }}</b></span>
      </div>
    </header>

    <div class="dc-page">
      <!-- left: the attributes, each with its skills; then trades, languages and notes -->
      <div class="left">
        <section class="card" data-test="attributes">
          <h3>{{ t('Attributes') }} <span :class="{ warn: flagged('points:skills') }">{{ t('Points') }} {{ pointsLine(me.points.skills) }}</span></h3>
          <div data-test="skills">
            <div v-for="g in groups" :key="g.key" class="group">
              <div class="attr" :class="{ prime: g.attribute?.prime, bad: g.attribute && flagged(`attr:${g.key}`) }" :data-test="g.attribute ? `attr-${g.key}` : undefined">
                <template v-if="g.attribute">
                  <span class="attr-short">{{ g.attribute.short }}</span>
                  <NumberField v-if="editing" :model-value="draft.attributes?.[g.key] ?? 0" :min="-5" :max="10" :aria-label="g.attribute.name" @update:model-value="(v) => setAttribute(g.key, v)" />
                  <b v-else class="attr-value">{{ signed(g.attribute.value) }}</b>
                  <span class="attr-name">{{ g.attribute.name }}</span>
                  <span class="attr-save">{{ t('Save') }} <b>{{ signed(g.attribute.save) }}</b></span>
                </template>
                <template v-else>
                  <span class="attr-short">{{ t('Prime') }}</span>
                  <b class="attr-value">{{ signed(me.prime.value) }}</b>
                  <span class="attr-name">{{ t('Highest Attribute') }}</span>
                </template>
              </div>
              <div v-for="s in g.skills" :key="s.id" class="ln" :class="{ bad: flagged(`skill:${s.id}`), dis: s.disadvantage }" :data-test="`skill-${s.id}`">
                <span class="pips" :title="MASTERY[editing ? masteryOf(s) : s.mastery]">
                  <component :is="editing ? 'button' : 'i'" v-for="i in 5" :key="i" :type="editing ? 'button' : undefined" class="pip" :class="{ on: i <= (editing ? masteryOf(s) : s.mastery) }"
                             :aria-label="editing ? `${s.name}: ${MASTERY[i]}` : undefined" :aria-pressed="editing ? i <= masteryOf(s) : undefined"
                             @click="editing && setMastery('skills', s.id, i === masteryOf(s) ? i - 1 : i)" />
                </span>
                <b class="bonus-value">{{ signed(editing ? skillBonus(s) : s.bonus) }}</b>
                <button type="button" class="link grow" @click="follow(s.key)">{{ s.name }}</button>
              </div>
            </div>
          </div>
        </section>

        <section class="card" data-test="trades">
          <h3>{{ t('Trades') }} <span>{{ t('Points') }} {{ pointsLine(me.points.trades) }}</span></h3>
          <p v-if="!me.trades.length" class="muted small">{{ t('None') }}</p>
          <div v-for="tr in me.trades" :key="tr.id" class="ln" :class="{ bad: flagged(`trade:${tr.id}`) }" :data-test="`trade-${tr.id}`">
            <span class="pips" :title="tr.masteryName">
              <component :is="editing ? 'button' : 'i'" v-for="i in 5" :key="i" :type="editing ? 'button' : undefined" class="pip" :class="{ on: i <= tradeMastery(tr) }"
                         :aria-label="editing ? `${tr.name}: ${MASTERY[i]}` : undefined" :aria-pressed="editing ? i <= tradeMastery(tr) : undefined"
                         @click="editing && setMastery('trades', tr.id, i === tradeMastery(tr) ? i - 1 : i)" />
            </span>
            <b class="bonus-value">{{ signed(tr.bonus) }}</b>
            <span class="grow" :title="tr.category">{{ tr.name }}</span>
          </div>
          <EntryPicker v-if="editing" :token="token" :prefix="apiPrefix" type="trades" :label="t('Add a trade')" @pick="addTrade" />
        </section>

        <section class="card" data-test="languages">
          <h3>{{ t('Languages') }} <span>{{ t('Points') }} {{ pointsLine(me.points.languages) }}</span></h3>
          <div v-for="l in me.languages" :key="l.id" class="ln" :data-test="`language-${l.id}`">
            <span class="pips" :title="l.fluency">
              <component :is="editing && l.id !== 'Common' ? 'button' : 'i'" v-for="i in 2" :key="i" :type="editing && l.id !== 'Common' ? 'button' : undefined" class="pip"
                         :class="{ on: i <= fluencyOf(l) }" :aria-label="editing && l.id !== 'Common' ? `${l.name}: ${FLUENCY[i]}` : undefined"
                         @click="editing && l.id !== 'Common' && setLanguage(l.id, i === fluencyOf(l) ? i - 1 : i)" />
            </span>
            <span class="grow">{{ l.name }}</span>
            <span class="muted">{{ l.fluency }}</span>
          </div>
          <EntryPicker v-if="editing" :token="token" :prefix="apiPrefix" type="languages" :label="t('Add a language')" @pick="addLanguage" />
        </section>

        <section class="card" data-test="about">
          <h3>{{ t('Notes') }}</h3>
          <textarea v-if="editing" v-model="draft.appearance" class="edit" rows="1" maxlength="1500" :placeholder="t('Appearance')" :aria-label="t('Appearance')"></textarea>
          <p v-else-if="me.about.appearance" class="pre">{{ me.about.appearance }}</p>
          <textarea v-if="editing" v-model="draft.notes" class="edit" rows="3" maxlength="4000" :placeholder="t('Notes')" :aria-label="t('Notes')"></textarea>
          <p v-else class="pre">{{ me.about.notes }}</p>
        </section>
      </div>

      <!-- right: what happens at the table -->
      <div class="right">
        <div class="vitals" data-test="pools">
          <section v-if="hp" class="card pool hp" :class="hpState?.id" data-test="pool-hp">
            <h3>{{ t('Health Points') }} <span v-if="hpState" class="hp-state" data-test="hp-state">{{ hpState.label }}</span></h3>
            <div class="hp-value"><b data-test="pool-now">{{ now('hp') }}</b> / {{ hp.max }}</div>
            <div class="bar"><div class="fill" :style="{ width: pct(hp) + '%' }"></div></div>
            <div v-if="editing" class="pool-edit">
              <button type="button" class="pm" :aria-label="t('Less')" @click="step(hp, -1)">−</button>
              <NumberField :model-value="now('hp')" :min="hp.min - 10" :max="999" :aria-label="hp.name" @update:model-value="(v) => setPool(hp, v)" />
              <button type="button" class="pm" :aria-label="t('More')" @click="step(hp, 1)">+</button>
              <button type="button" class="pm" :title="t('Full')" @click="fill(hp)">⟲</button>
            </div>
            <div class="pool-notes">
              <span v-if="editing || (doc.temp_hp ?? 0) > 0" class="temp">
                {{ t('Temp') }}
                <NumberField v-if="editing" v-model="draft.temp_hp" :min="0" :max="99" :aria-label="t('Temporary HP')" />
                <b v-else>{{ doc.temp_hp }}</b>
              </span>
              <span>{{ t('Bloodied') }} ≤ {{ me.hp.bloodied }}</span>
              <span>{{ t("Death's Door") }} {{ me.hp.deathThreshold }}</span>
            </div>
          </section>

          <section class="card" data-test="defenses">
            <h3>{{ t('Defenses') }}</h3>
            <div class="defenses">
              <div v-for="d in [['pd', 'PD', 'Precision'], ['ad', 'AD', 'Area']]" :key="d[0]" class="defense" :data-test="`def-${d[0]}`">
                <span class="def-label">{{ t(d[2]) }}</span>
                <b class="def-value">{{ me.defenses[d[0]].value }}</b>
                <span class="def-sub">Heavy {{ me.defenses[d[0]].heavy }}</span>
                <span class="def-sub">Brutal {{ me.defenses[d[0]].brutal }}</span>
              </div>
            </div>
            <div class="chips">
              <span v-for="r in [['pdr', 'PDR'], ['edr', 'EDR'], ['mdr', 'MDR']]" :key="r[0]" class="chip" :class="{ on: me.defenses[r[0]] }">{{ r[1] }}</span>
            </div>
          </section>

          <section class="card resources">
            <h3>{{ t('Resources') }}
              <button v-if="editing" type="button" class="btn small-btn" data-test="long-rest" @click="rest('long')">{{ t('Long Rest') }}</button>
            </h3>
            <div v-for="p in resources" :key="p.key" class="pool" :class="p.key" :data-test="`pool-${p.key}`">
              <div class="res">
                <span class="res-label">{{ p.name }}</span>
                <span class="res-value"><b data-test="pool-now">{{ now(p.key) }}</b> / {{ p.max }}</span>
                <template v-if="editing">
                  <button type="button" class="pm" :aria-label="`${p.name}: ${t('Less')}`" @click="step(p, -1)">−</button>
                  <button type="button" class="pm" :aria-label="`${p.name}: ${t('More')}`" @click="step(p, 1)">+</button>
                </template>
              </div>
              <div class="bar"><div class="fill" :style="{ width: pct(p) + '%' }"></div></div>
            </div>
          </section>
        </div>

        <div class="middle">
          <section class="card" data-test="checks">
            <h3>{{ t('Combat') }}</h3>
            <dl class="stats">
              <div><dt>Attack Check</dt><dd>{{ signed(me.checks.attack) }}</dd></div>
              <div><dt>Spell Check</dt><dd>{{ signed(me.checks.spell) }}</dd></div>
              <div><dt>Martial Check</dt><dd>{{ signed(me.checks.martial) }}</dd></div>
              <div><dt>Save DC</dt><dd data-test="save-dc">{{ me.checks.saveDc }}</dd></div>
              <div><dt>Initiative</dt><dd>{{ signed(me.checks.initiative) }}</dd></div>
            </dl>
            <p v-if="me.class?.combatTraining" class="muted training">{{ t('Combat Training') }}: {{ me.class.combatTraining }}</p>

            <h4>{{ t('Attacks') }}</h4>
            <div v-for="(w, i) in me.equipment.weapons" :key="w.key || w.name" class="attack" data-test="weapon">
              <div class="ln">
                <button type="button" class="link grow" @click="follow(w.key)">{{ w.name }}</button>
                <span v-if="fieldOf(w, 'Damage')" class="dmg" :title="t('Damage')">{{ fieldOf(w, 'Damage') }}</span>
                <button v-if="editing" type="button" class="x" :aria-label="t('Remove')" @click="removeCard('weapons', i)">×</button>
              </div>
              <div class="muted">{{ weaponLine(w) }}</div>
            </div>
            <div v-if="editing" class="adders">
              <EntryPicker :token="token" :prefix="apiPrefix" type="weapons" :label="t('Add a weapon')" @pick="(e) => addCard('weapons', e)" />
              <EntryPicker :token="token" :prefix="apiPrefix" type="focuses" :label="t('Add a spell focus')" @pick="(e) => addCard('weapons', e)" />
            </div>
          </section>

          <div class="stack">
            <section class="card" data-test="movement">
              <h3>{{ t('Movement') }}</h3>
              <dl class="stats one">
                <div><dt>Move Speed</dt><dd>{{ me.movement.speed }}</dd></div>
                <div><dt>Jump Distance</dt><dd>{{ me.movement.jump }}</dd></div>
              </dl>
              <p v-if="me.movement.agilityDisadvantage" class="warn">{{ t('Armor: DisADV on Agility Checks.') }}</p>
            </section>

            <section class="card" data-test="conditions">
              <h3>{{ t('Conditions') }}
                <button type="button" class="link" @click="showAllConditions = !showAllConditions">{{ showAllConditions ? t('Hide') : t('All') }}</button>
              </h3>
              <p v-if="!activeConditions.length && !showAllConditions" class="muted">{{ t('None') }}</p>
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
        </div>

        <section class="card">
          <h3>{{ t('Features') }}</h3>
          <div class="features">
            <div class="feature-list" data-test="features">
              <h4>{{ t('Class Features') }}</h4>
              <InlineCard v-for="f in me.features" :key="f.key" :entry="f" type="features" :token="token" :prefix="apiPrefix" @follow="follow" />
              <p v-if="!me.features.length" class="muted">{{ t('None') }}</p>
            </div>
            <div class="feature-list" data-test="traits">
              <h4>{{ t('Ancestry Traits') }} <span :class="{ warn: flagged('points:ancestry') }">{{ pointsLine(me.points.ancestry) }}</span></h4>
              <div v-for="tr in me.traits" :key="tr.key || tr.name" class="with-note">
                <InlineCard :entry="tr" type="traits" :token="token" :prefix="apiPrefix" @follow="follow" />
                <span v-if="tr.choice" class="muted note">({{ tr.choice }})</span>
              </div>
              <p v-if="!me.traits.length" class="muted">{{ t('None') }}</p>
            </div>
            <template v-for="list in [['maneuvers', 'Maneuvers', me.known.maneuvers], ['spells', 'Spells', me.known.spells], ['talents', 'Talents', 0]]" :key="list[0]">
              <div v-if="editing || me[list[0]].length || list[2]" class="feature-list" :data-test="list[0]">
                <h4>{{ t(list[1]) }} <span :class="{ warn: list[2] && me[list[0]].length > list[2] }">{{ knownLine(me[list[0]].length, list[2]) }}</span></h4>
                <div v-for="(c, i) in me[list[0]]" :key="c.key || c.name" class="with-remove">
                  <InlineCard :entry="c" :type="list[0]" :token="token" :prefix="apiPrefix" @follow="follow" />
                  <button v-if="editing" type="button" class="x" :aria-label="t('Remove')" @click="removeCard(list[0], i)">×</button>
                </div>
                <EntryPicker v-if="editing" :token="token" :prefix="apiPrefix" :type="list[0]" :label="t('Add')" @pick="(e) => addCard(list[0], e)" />
              </div>
            </template>
          </div>
        </section>

        <section class="card" data-test="equipment">
          <h3>{{ t('Equipment') }}</h3>
          <div class="kit">
            <div>
              <div v-for="slot in [['armor', 'Armor', 'armor'], ['shield', 'Shield', 'shields']]" :key="slot[0]" class="ln worn" :data-test="`worn-${slot[0]}`">
                <span class="k">{{ t(slot[1]) }}</span>
                <span class="grow">
                  <button v-if="me.equipment[slot[0]]" type="button" class="link" @click="follow(me.equipment[slot[0]].key)">{{ me.equipment[slot[0]].name }}</button>
                  <span v-else class="muted">—</span>
                </span>
                <EntryPicker v-if="editing" :token="token" :prefix="apiPrefix" :type="slot[2]" :label="t('Change')" @pick="(e) => wear(slot[0], e)" />
                <button v-if="editing && me.equipment[slot[0]]" type="button" class="x" :aria-label="t('Remove')" @click="wear(slot[0], null)">×</button>
              </div>
              <div class="coins">
                <label v-for="c in COINS" :key="c[0]" class="coin">
                  <span class="k">{{ c[1] }}</span>
                  <NumberField v-if="editing" :model-value="draft.coins?.[c[0]] ?? 0" :min="0" :max="999999" :aria-label="c[0]" @update:model-value="(v) => setCoin(c[0], v)" />
                  <b v-else>{{ me.equipment.coins?.[c[0]] ?? 0 }}</b>
                </label>
              </div>
            </div>
            <div>
              <h4>{{ t('Inventory') }}</h4>
              <div v-for="(it, i) in (editing ? draft.inventory : me.equipment.inventory)" :key="i" class="ln item" data-test="item">
                <template v-if="editing">
                  <button v-if="it.key" type="button" class="link grow" @click="follow(it.key)">{{ it.name }}</button>
                  <input v-else v-model="it.name" class="edit grow" maxlength="80" :aria-label="t('Item')" />
                  <NumberField v-model="it.count" :min="1" :max="9999" :aria-label="t('Count')" />
                  <button type="button" class="x" :aria-label="t('Remove')" @click="removeItem(i)">×</button>
                </template>
                <template v-else>
                  <button v-if="it.key" type="button" class="link grow" @click="follow(it.key)">{{ it.name }}</button>
                  <span v-else class="grow">{{ it.name }}</span><span v-if="(it.count ?? 1) > 1" class="muted">×{{ it.count }}</span></template>
              </div>
              <div v-if="editing" class="adders">
                <button type="button" class="btn small-btn" data-test="add-item" @click="addItem">{{ t('Add an item') }}</button>
                <EntryPicker :token="token" :prefix="apiPrefix" type="items" :label="t('Add a magic item')" @pick="addMagicItem" />
              </div>
            </div>
          </div>
        </section>
      </div>
    </div>
  </section>
</template>

<style scoped>
/* The book's character sheet on one page, drawn flat: what goes where is the printed sheet's (page 1, with page 2 folded into Equipment).
   The colours are the theme's. */
.dc-sheet {
  --display: system-ui, -apple-system, 'Segoe UI', Roboto, sans-serif;
  --card: var(--field);
  --tint: color-mix(in srgb, var(--green) 7%, var(--field));
  --tint-strong: color-mix(in srgb, var(--green) 14%, var(--field));
  --rule: color-mix(in srgb, var(--line) 45%, transparent);
  display: flex; flex-direction: column; gap: 8px; width: 100%; max-width: 1000px; margin: 0 auto; min-width: 0; box-sizing: border-box;
  font-family: var(--display); font-size: 0.82rem; line-height: 1.3; font-variant-numeric: tabular-nums;
}

/* ---- controls (the pickers and the cards inside the sheet too) */
.dc-sheet :deep(:where(input:not([type='checkbox']):not([type='radio']), select, textarea)) {
  background-color: var(--tint); border: 1px solid transparent; border-radius: 6px; color: var(--ink); font: inherit; padding: 2px 6px; }
.dc-sheet :deep(:where(select)) { appearance: none; -webkit-appearance: none; cursor: pointer; padding-right: 20px;
  background-image: linear-gradient(45deg, transparent 50%, var(--muted) 50%), linear-gradient(135deg, var(--muted) 50%, transparent 50%);
  background-position: calc(100% - 11px) 50%, calc(100% - 7px) 50%; background-size: 4px 4px; background-repeat: no-repeat; }
.dc-sheet :deep(:where(input, select, textarea):hover) { background-color: var(--tint-strong); }
.dc-sheet :deep(:is(input, select, textarea, button, summary):focus-visible) { outline: 2px solid var(--green); outline-offset: 1px; }
.dc-sheet :deep(input[type='number']) { -moz-appearance: textfield; appearance: textfield; text-align: center; }
.dc-sheet :deep(input[type='number']::-webkit-inner-spin-button) { -webkit-appearance: none; }
.dc-sheet :deep(input[type='checkbox']) { accent-color: var(--green); }
.dc-sheet :deep(.btn) { background: var(--tint); border: 0; color: var(--green-dark); border-radius: 6px; font-family: inherit; font-weight: 600;
  font-size: 0.72rem; letter-spacing: 0; text-transform: none; padding: 3px 9px; }
.dc-sheet :deep(.btn:hover:not(:disabled)) { background: var(--tint-strong); }

.dc-tools, .dc-issues { display: flex; flex-direction: column; gap: 4px; }
.issue { background: var(--bad-bg); border-radius: 8px; padding: 5px 10px; }
.issue.rejected { background: var(--issue-strong-2); }

.card { min-width: 0; overflow-wrap: anywhere; background: var(--card); border-radius: 10px; padding: 8px 10px; }
.card h3 { margin: 0 0 6px; display: flex; justify-content: space-between; align-items: center; gap: 6px; font-family: inherit; font-size: 0.68rem;
  font-weight: 700; letter-spacing: 0.08em; text-transform: uppercase; color: var(--green-dark); }
.card h3 > span, .card h4 > span { color: var(--muted); font-weight: 500; letter-spacing: 0; text-transform: none; }
.card h3 > span.warn, .card h4 > span.warn { color: var(--red-dark); }
.card h4 { margin: 8px 0 2px; font-size: 0.65rem; font-weight: 700; color: var(--muted); text-transform: uppercase; letter-spacing: 0.08em; }
.card p { margin: 2px 0; }
.k { font-size: 0.62rem; font-weight: 700; letter-spacing: 0.08em; text-transform: uppercase; color: var(--muted); }

/* ---- who */
.dc-head { display: flex; flex-wrap: wrap; align-items: center; gap: 8px 14px; }
.who { flex: 1 1 220px; display: flex; flex-direction: column; gap: 4px; min-width: 0; }
.field-line { display: flex; align-items: center; gap: 6px; min-height: 24px; border-bottom: 1px solid var(--rule); }
.field-line .k { min-width: 56px; }
.field-line h2 { margin: 0; font-family: inherit; font-size: 1rem; font-weight: 700; color: var(--ink); text-transform: none; letter-spacing: 0; }
.field-line .v { font-weight: 600; }
.field-line .big { flex: 1; min-width: 0; font-weight: 700; }
.field-line .nick { width: 9em; }
.mark { font-weight: 900; font-size: 1.5rem; letter-spacing: -0.03em; color: var(--green); }
.rank { display: flex; gap: 6px; }
.level-badge { display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 2px; min-width: 62px; padding: 4px 8px; border-radius: 8px; background: var(--tint-strong); text-align: center; }
.level-badge .k { font-size: 0.55rem; }
.level-badge b { font-size: 1.3rem; line-height: 1.1; }
.dc-sheet .level-badge select { font-size: 1.1rem; font-weight: 700; padding-top: 0; padding-bottom: 0; background-color: var(--card); }
.chip { border: 0; border-radius: 999px; padding: 1px 8px; font-size: 0.68rem; font-weight: 600; text-transform: capitalize; color: var(--muted); background: var(--tint); }
.chip.on { background: var(--green); color: var(--on-accent); }

/* ---- the page */
.dc-page { display: grid; grid-template-columns: minmax(0, 1fr); gap: 8px; align-items: start; }
.left, .right, .stack { display: flex; flex-direction: column; gap: 8px; min-width: 0; }
.vitals, .middle, .features, .kit { display: grid; grid-template-columns: minmax(0, 1fr); gap: 8px; }
.features, .kit { gap: 0 16px; }
@media (min-width: 560px) {
  .features, .kit { grid-template-columns: repeat(2, minmax(0, 1fr)); }
}
.right { order: -1; }                                        /* one column (a phone): what is used at the table first */
@media print, (min-width: 820px) {
  .right { order: 0; }
  .dc-page { grid-template-columns: 250px minmax(0, 1fr); }
  .vitals { grid-template-columns: minmax(0, 1fr) minmax(0, 1.15fr) minmax(0, 1.25fr); }
  .middle { grid-template-columns: minmax(0, 1.75fr) minmax(0, 1fr); align-items: start; }
  .features, .kit { grid-template-columns: repeat(2, minmax(0, 1fr)); }
}

/* ---- attributes with their skills */
.group + .group { margin-top: 7px; }
.attr { display: grid; grid-template-columns: 40px 40px minmax(0, 1fr) auto; align-items: center; gap: 6px; border-radius: 6px; padding: 3px 6px; margin-bottom: 2px; background: var(--tint); }
.attr.prime { background: var(--tint-strong); box-shadow: inset 3px 0 0 var(--green); }
.attr.bad { background: var(--bad-bg); }
.attr-short { white-space: nowrap; font-size: 0.72rem; font-weight: 800; letter-spacing: 0.05em; text-transform: uppercase; }
.attr-value { font-size: 1.05rem; text-align: center; }
.dc-sheet .attr :deep(input) { width: 100%; min-width: 0; box-sizing: border-box; font-size: 1rem; font-weight: 700; background-color: var(--card); }
.attr-name { font-size: 0.7rem; color: var(--muted); }
.attr-save { font-size: 0.72rem; }
.ln { display: flex; align-items: center; gap: 6px; padding: 1px 0; border-bottom: 1px solid var(--rule); min-height: 20px; }
.ln.bad { background: var(--bad-bg); }
.ln.dis .bonus-value { color: var(--red-dark); }
.grow { flex: 1; min-width: 0; }
.bonus-value { min-width: 2em; text-align: right; }
.pips { display: inline-flex; gap: 3px; flex: 0 0 auto; }
.pip { width: 10px; height: 10px; padding: 0; border: 0; border-radius: 50%; background: var(--tint-strong); box-shadow: inset 0 0 0 1px var(--line); }
button.pip { cursor: pointer; }
.pip.on { background: var(--green); box-shadow: none; }

/* ---- health, defenses, resources */
.hp-value { text-align: center; color: var(--muted); }
.hp-value b { font-size: 2rem; line-height: 1.1; color: var(--ink); }
.bar { height: 3px; background: var(--tint-strong); border-radius: 999px; overflow: hidden; }
.fill { height: 100%; background: var(--green); border-radius: 999px; transition: width 0.2s; }
.pool.hp .fill { background: var(--red); }
.pool.mp .fill { background: var(--mp); }
.pool.sp .fill { background: var(--yellow); }
.card.pool.bloodied, .card.pool.well { background: var(--bad-bg); }
.card.pool.door, .card.pool.dead { background: var(--bad-strong); box-shadow: inset 0 0 0 2px var(--red-dark); }
.pool-edit { display: flex; justify-content: center; gap: 4px; align-items: center; margin-top: 6px; }
.pool-edit :deep(input) { width: 3.4em; min-width: 0; }
.pm { min-width: 24px; height: 22px; padding: 0; border: 0; background: var(--tint); color: var(--green-dark); border-radius: 6px; font: inherit; cursor: pointer; }
.pm:hover { background: var(--tint-strong); }
.pool-notes { display: flex; flex-wrap: wrap; justify-content: center; align-items: center; gap: 2px 8px; margin-top: 4px; color: var(--muted); font-size: 0.68rem; }
.card h3 > span.hp-state { color: var(--red-dark); font-weight: 700; }
.temp :deep(input) { width: 3em; }
.defenses { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 6px; }
.defense { display: flex; flex-direction: column; align-items: center; border-radius: 8px; padding: 4px; background: var(--tint); }
.def-label { font-size: 0.62rem; font-weight: 700; letter-spacing: 0.06em; text-transform: uppercase; color: var(--muted); }
.def-value { font-size: 1.8rem; line-height: 1.1; }
.def-sub { color: var(--muted); font-size: 0.66rem; }
.chips { display: flex; justify-content: center; gap: 4px; margin-top: 6px; }
.resources .pool { padding: 2px 0 3px; }
.res { display: flex; align-items: center; gap: 4px; margin-bottom: 2px; }
.res-label { flex: 1; min-width: 0; color: var(--muted); font-size: 0.72rem; }
.res-value b { font-size: 1rem; }

/* ---- combat, movement, conditions */
.stats { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 0 12px; margin: 0; }
.stats.one { grid-template-columns: minmax(0, 1fr); }
.stats div { display: flex; justify-content: space-between; border-bottom: 1px solid var(--rule); padding: 2px 0; }
.stats dt { color: var(--muted); }
.stats dd { margin: 0; font-weight: 700; white-space: nowrap; }
.card p.training { margin-top: 4px; }
.attack { padding: 2px 0; }
.dmg { font-weight: 700; background: var(--tint); border-radius: 5px; padding: 0 6px; }
.adders { display: flex; flex-wrap: wrap; align-items: flex-start; gap: 6px; margin-top: 6px; }
.warn { color: var(--red-dark); }
.conditions { display: flex; flex-wrap: wrap; gap: 4px; }
.cond { display: inline-flex; align-items: center; gap: 4px; border-radius: 999px; padding: 2px 3px 2px 8px; font-size: 0.75rem; background: var(--tint); }
.cond.on { background: var(--bad-strong); color: var(--red-dark); font-weight: 600; }
.cond-toggle { border: none; background: none; cursor: pointer; font: inherit; color: inherit; padding: 0; }
.cond :deep(input) { width: 2.6em; }
.info { border: none; background: var(--card); color: var(--muted); border-radius: 50%; width: 16px; height: 16px; font-size: 0.65rem; cursor: pointer; }
.link { background: none; border: none; padding: 0; color: var(--ink); text-decoration: none; cursor: pointer; font: inherit; text-align: left; }
.link:hover { color: var(--green); text-decoration: underline; }
h3 .link { color: var(--green); letter-spacing: 0; text-transform: none; }
.x { flex: 0 0 auto; border: none; background: none; color: var(--muted); width: 1.4rem; height: 1.4rem; border-radius: 6px; font-size: 1rem; line-height: 1; cursor: pointer; }
.x:hover { background: var(--bad-bg); color: var(--red-dark); }

/* ---- features and equipment */
.feature-list { min-width: 0; align-self: start; }
.feature-list h4 { margin-top: 4px; }
.feature-list :deep(.entry-link) { flex-wrap: wrap; white-space: normal; text-align: left; padding: 2px 0; border-bottom: 1px solid var(--rule); min-height: 0; font-size: inherit; }
.feature-list :deep(.entry-link-sub) { display: none; }
.with-remove, .with-note { display: flex; align-items: flex-start; gap: 4px; }
.with-remove > :first-child, .with-note > :first-child { flex: 1; min-width: 0; }
.note { padding-top: 3px; }
.kit h4 { margin-top: 2px; }
.worn .k { min-width: 4em; }
.item :deep(input[type='number']) { width: 3.5em; }
.coins { display: flex; flex-wrap: wrap; gap: 4px 10px; margin-top: 6px; }
.coin { display: inline-flex; align-items: center; gap: 4px; }
.coin :deep(input) { width: 3.6em; }
.pre { white-space: pre-wrap; }
textarea.edit { width: 100%; box-sizing: border-box; margin: 0 0 4px; }
</style>

<!-- printing: the sheet and nothing else, on one page -->
<style>
@media print {
  @page { margin: 8mm; }
  html, body { background: none !important; min-height: 0 !important; height: auto !important; }
  body:has(.dc-sheet) *:not(:has(.dc-sheet)):not(.dc-sheet):not(.dc-sheet *) { display: none !important; }
  body:has(.dc-sheet) *:has(.dc-sheet) { margin: 0 !important; padding: 0 !important; max-width: none !important; min-height: 0 !important; background: none !important; box-shadow: none !important; border: 0 !important; }
  body .dc-sheet { zoom: 0.8; max-width: none; print-color-adjust: exact; -webkit-print-color-adjust: exact; }
  body .dc-sheet :is(.dc-tools, .dc-issues, .pm, .x, .btn, .picker, .info, .adjust) { display: none !important; }
  body .dc-sheet .card { box-shadow: inset 0 0 0 1px #bbb; break-inside: avoid; }
}
</style>
