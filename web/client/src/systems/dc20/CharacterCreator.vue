<script setup>
// The GM's DC20 character creator: the book's ten steps (Character Creation Rules), grouped as a player meets them: class, ancestry and
// traits, attributes, background (skills, trades, languages), maneuvers and spells, equipment, name; and the review, which shows the sheet
// the choices make. It only collects choices; what is allowed and the numbers are the server's (src/systems/dc20/creation.cpp).
import { computed, onMounted, reactive, ref, watch } from 'vue';
import { apiGet, apiSend } from '../../api.js';
import { t } from '../../i18n.js';
import PickDetail from './PickDetail.vue';
import PickSlots from './PickSlots.vue';
import SheetView from './SheetView.vue';

const props = defineProps({
  token: { type: String, required: true },
  random: { type: Boolean, default: false },       // open already filled with a random character, on the review step
});
const emit = defineEmits(['created', 'cancel']);

const STEPS = computed(() => [t('Class'), t('Ancestry'), t('Attributes'), t('Background'), t('Maneuvers & spells'), t('Equipment'), t('Name & details'), t('Review')]);
const LAST = 7;
const ARRAY = [3, 1, 0, -2];
const SCHOOLS = ['Astromancy', 'Conjuration', 'Divination', 'Elemental', 'Enchantment', 'Invocation', 'Nullification', 'Transmutation'];
const SOURCES = ['Arcane', 'Divine', 'Primal'];

const catalog = ref(null);
const loadError = ref('');
const step = ref(0);
const furthest = ref(0);
const note = ref('');
const busy = ref(false);
const preview = ref(null);

const blank = () => ({
  name: '', player: '', appearance: '', notes: '',
  method: 'array', attributes: { might: 0, agility: 0, charisma: 0, intelligence: 0 },
  ancestries: [], traits: [], class: '',
  skills: {}, trades: {}, languages: {},
  maneuvers: [], spells: [], spellList: [],
  weapons: [], armor: '', shield: '',
});
const cr = reactive(blank());
// how the attributes are being made: the value each one starts at (the array's or a roll's), and the points added
const start = reactive({ might: null, agility: null, charisma: null, intelligence: null });
const added = reactive({ might: 0, agility: 0, charisma: 0, intelligence: 0 });
const rolled = ref([]);

onMounted(async () => {
  try {
    catalog.value = await apiGet('/gm/creation', props.token);
    if (props.random) await randomize();
  } catch (e) {
    loadError.value = e.message;
  }
});

// ---- 1. class
const cls = computed(() => catalog.value?.classes.find((c) => c.key === cr.class) ?? null);
function chooseClass(key) {
  if (cr.class === key) return;
  cr.class = key;
  cr.maneuvers = [];
  cr.spells = [];
  cr.spellList = [];
}

// ---- 2. ancestries and traits
const ancestriesChosen = computed(() => (catalog.value?.ancestries ?? []).filter((a) => cr.ancestries.includes(a.key)));
function toggleAncestry(key) {
  const at = cr.ancestries.indexOf(key);
  if (at >= 0) {
    cr.ancestries.splice(at, 1);
    const gone = catalog.value.ancestries.find((a) => a.key === key);
    cr.traits = cr.traits.filter((tr) => !gone.traits.some((x) => x.key === tr.key));
  } else if (cr.ancestries.length < 2) {
    cr.ancestries.push(key);
  }
}
const traitTaken = (tr) => cr.traits.find((x) => x.key === tr.key);
function toggleTrait(tr) {
  const at = cr.traits.findIndex((x) => x.key === tr.key);
  if (at >= 0) cr.traits.splice(at, 1);
  else cr.traits.push(tr.choice ? { key: tr.key, choice: '' } : { key: tr.key });
}
const traitCard = (key) => catalog.value?.ancestries.flatMap((a) => a.traits).find((x) => x.key === key);
const ancestryPoints = computed(() => cr.traits.reduce((n, x) => n + (traitCard(x.key)?.cost ?? 0), 0));
const choicesFor = (kind) => (kind === 'attribute' ? catalog.value.attributes.map((a) => ({ value: a.id, name: a.name }))
  : kind === 'skill' ? catalog.value.skills.map((s) => ({ value: s.name, name: s.name }))
    : catalog.value.trades.map((x) => ({ value: x.name, name: `${x.name} (${x.category})` })));

// ---- 3. attributes: the Standard Array, Point Buy or a roll; then the traits change them
const extraPoints = computed(() => (cr.method === 'pointbuy' ? 12 : 2));
const usedPoints = computed(() => Object.values(added).reduce((a, b) => a + b, 0));
const startOf = (id) => (cr.method === 'pointbuy' ? -2 : start[id]);
const valueOf = (id) => (startOf(id) ?? 0) + added[id];
function setMethod(m) {
  cr.method = m;
  for (const id of Object.keys(start)) { start[id] = null; added[id] = 0; }
  rolled.value = m === 'roll' ? Array.from({ length: 4 }, () => Math.floor(Math.random() * 6) + 1 - 3) : [];
}
// the values not yet given to an attribute (each value of the array or of the roll goes to one)
const pool = computed(() => (cr.method === 'array' ? ARRAY : cr.method === 'roll' ? rolled.value : []));
function freeValues(id) {
  const left = [...pool.value];
  for (const [other, v] of Object.entries(start)) {
    if (other === id || v === null) continue;
    const at = left.indexOf(v);
    if (at >= 0) left.splice(at, 1);
  }
  return [...new Set(left)].sort((a, b) => b - a);
}
function setStart(id, v) { start[id] = v === '' ? null : Number(v); }
function addPoint(id, by) {
  const next = added[id] + by;
  if (next < 0 || (by > 0 && usedPoints.value >= extraPoints.value) || valueOf(id) + by > (catalog.value?.limits.attribute ?? 3)) return;
  added[id] = next;
}
watch([() => cr.method, () => ({ ...start }), () => ({ ...added })], () => {
  for (const a of catalog.value?.attributes ?? []) cr.attributes[a.id] = valueOf(a.id);
}, { deep: true });
const attributesReady = computed(() => (cr.method === 'pointbuy' || Object.values(start).every((v) => v !== null)) && usedPoints.value === extraPoints.value);
// what the traits change, to show the values the sheet will have
const traitChange = (id) => cr.traits.reduce((n, x) => {
  const card = traitCard(x.key);
  const target = card?.attribute === 'choice' ? x.choice : card?.attribute;
  return n + (card && target === id ? card.change : 0);
}, 0);
const finalOf = (id) => valueOf(id) + traitChange(id);
const prime = computed(() => Math.max(...(catalog.value?.attributes ?? []).map((a) => finalOf(a.id))));

// ---- 4. background: skills, trades and languages, with the points of each (trades take skill points 1 for 2, languages trade points)
const skillTotal = computed(() => (catalog.value?.points.skills ?? 5) + finalOf('intelligence'));
const sum = (o) => Object.values(o).reduce((a, b) => a + (Number(b) || 0), 0);
const used = computed(() => {
  const langs = sum(cr.languages);
  const trades = sum(cr.trades) + Math.ceil(Math.max(0, langs - catalog.value.points.languages) / 2);
  const skills = sum(cr.skills) + Math.ceil(Math.max(0, trades - catalog.value.points.trades) / 2);
  return { skills, trades, langs };
});
const toggleLevel = (field, name, max = 1) => {
  const now = cr[field][name] ?? 0;
  const next = now >= max ? 0 : now + 1;
  if (next) cr[field][name] = next;
  else delete cr[field][name];
};
const expertiseOf = (kind, name) => cr.traits.some((x) => traitCard(x.key)?.choice === kind && x.choice === name);
function setLanguage(name, value) {
  const n = Number(value) || 0;
  if (n > 0) cr.languages[name] = n;
  else delete cr.languages[name];
}
const tradeGroups = computed(() => {
  const groups = {};
  for (const tr of catalog.value?.trades ?? []) (groups[tr.category] ??= []).push(tr);
  return groups;
});

// ---- 5. maneuvers and spells: as many as the class knows; spells from its list
const spellChoice = computed(() => cls.value?.spellList.choice ?? '');
const spellChoiceCount = computed(() => Number(spellChoice.value.split(':')[1] ?? 0));
const spellChoiceOptions = computed(() => (spellChoice.value.startsWith('source') ? SOURCES : SCHOOLS));
function toggleSpellList(x) {
  const at = cr.spellList.indexOf(x);
  if (at >= 0) cr.spellList.splice(at, 1);
  else if (cr.spellList.length < spellChoiceCount.value) cr.spellList.push(x);
}
function spellFits(s) {
  const list = cls.value?.spellList;
  if (!list) return false;
  if (list.sources.some((x) => s.sources.includes(x))) return true;
  if (list.schools.includes(s.school)) return true;
  if (list.tags.some((x) => s.tags.includes(x))) return true;
  if (spellChoice.value.startsWith('source')) return cr.spellList.some((x) => s.sources.includes(x));
  if (spellChoice.value.startsWith('schools')) return cr.spellList.includes(s.school);
  return false;
}
const spellsOffered = computed(() => (catalog.value?.spells ?? []).filter(spellFits));
const maneuverTypes = computed(() => [...new Set((catalog.value?.maneuvers ?? []).map((m) => m.type))]);
// (maneuvers and spells are chosen in boxes of their own: an empty one is a '' in the list, which does not count)
const chosen = (list) => list.filter(Boolean);
const fieldLine = (c) => (c.fields ?? []).filter((f) => ['Cost', 'Range', 'Duration', 'School'].includes(f.label)).map((f) => `${f.label} ${f.value}`).join(' · ');
const offered = (list, groupOf, hintOf) => list.map((x) => ({ key: x.key, name: x.name, group: groupOf(x), hint: hintOf(x) }));
const maneuverItems = computed(() => offered(catalog.value?.maneuvers ?? [], (m) => m.type, fieldLine));
const spellItems = (list) => offered(list, (s) => s.school, fieldLine);
// ---- 6. equipment
const training = computed(() => cls.value?.combatTraining ?? '');
// weapons and spell focuses are carried together, up to 6: each kind has its boxes, and one more while there is room
const CARRIED = 6;
const statLine = (c) => (c.fields ?? []).filter((f) => f.label !== 'Type').map((f) => `${f.label} ${f.value}`).join(' · ');
const gearItems = (list, hintOf) => offered(list ?? [], (x) => x.subtitle || t('Weapons'), hintOf);
const weaponItems = computed(() => gearItems(catalog.value?.weapons, (w) => ['Damage', 'Properties'].map((l) => fieldValue(w, l)).filter(Boolean).join(' · ')));
const focusItems = computed(() => gearItems(catalog.value?.focuses, (f) => fieldValue(f, 'Properties')));
const armorItems = computed(() => gearItems(catalog.value?.armor, statLine));
const shieldItems = computed(() => gearItems(catalog.value?.shields, statLine));
const fieldValue = (c, label) => c?.fields?.find((f) => f.label === label)?.value ?? '';
const carried = (items) => cr.weapons.filter((k) => items.some((x) => x.key === k));
const carriedSlots = (items) => carried(items).length + (cr.weapons.length < CARRIED ? 1 : 0);
function carry(items, keys) {
  cr.weapons = [...cr.weapons.filter((k) => !items.some((x) => x.key === k)), ...chosen(keys)];
}
const looked = ref(null);                              // {type, key}: the piece of equipment whose card is shown

// ---- moving between steps
const stepDone = (i) => {
  if (!catalog.value) return false;
  if (i === 0) return !!cr.class;
  if (i === 1) return cr.ancestries.length > 0 && ancestryPoints.value <= catalog.value.points.ancestry && cr.traits.every((x) => !traitCard(x.key)?.choice || x.choice);
  if (i === 2) return attributesReady.value || furthest.value === LAST;
  if (i === 3) return used.value.skills <= skillTotal.value;
  if (i === 4) return chosen(cr.maneuvers).length <= (cls.value?.maneuversKnown ?? 0) && chosen(cr.spells).length <= (cls.value?.spellsKnown ?? 0);
  if (i === 6) return cr.name.trim().length > 0;
  return true;
};
const reached = (i) => i <= furthest.value;
function goto(i) { if (reached(i)) step.value = i; }
function next() {
  if (!stepDone(step.value)) return;
  step.value += 1;
  furthest.value = Math.max(furthest.value, step.value);
}

// ---- the server
async function randomize() {
  busy.value = true;
  try {
    const r = await apiSend('POST', '/gm/creation/random', props.token, {});
    Object.assign(cr, blank(), r, { name: cr.name || r.name || '' });
    // the random attributes come as values: shown as the array they are made of (the highest gets the 3, and so on) and the points added
    cr.method = 'array';
    const ranked = Object.keys(start).sort((a, b) => r.attributes[b] - r.attributes[a]);
    ranked.forEach((id, i) => {
      start[id] = ARRAY[i];
      added[id] = r.attributes[id] - ARRAY[i];
    });
    // the book has no names to roll: without one, it opens where the name is written
    furthest.value = LAST;
    step.value = cr.name.trim() ? LAST : LAST - 1;
    note.value = cr.name.trim() ? t('A random character. Change anything, or create it.') : t('A random character: give it a name, then review it.');
  } catch (e) {
    note.value = e.message ?? t('Could not roll a character.');
  } finally {
    busy.value = false;
  }
}

const request = () => ({ ...cr, maneuvers: chosen(cr.maneuvers), spells: chosen(cr.spells) });

let timer = null;
watch([step, () => JSON.stringify(cr)], () => {
  clearTimeout(timer);
  if (!catalog.value || step.value !== LAST) return;
  timer = setTimeout(async () => {
    try {
      preview.value = await apiSend('POST', '/gm/creation/preview', props.token, request());
    } catch { /* the review shows nothing until the server answers */ }
  }, 150);
});
const previewSheet = computed(() => (preview.value ? { ...preview.value.sheet, issues: [] } : null));

async function create() {
  if (busy.value) return;
  busy.value = true;
  try {
    const made = await apiSend('POST', '/gm/characters', props.token, { creation: request() });
    emit('created', made.id);
  } catch (e) {
    note.value = e.message ?? t('Could not create the character.');
  } finally {
    busy.value = false;
  }
}

const signed = (v) => (v > 0 ? `+${v}` : `${v}`);
const short = (text, max = 160) => (text && text.length > max ? `${text.slice(0, max)}…` : text ?? '');
</script>

<template>
  <div class="creator" data-test="creator">
    <p v-if="loadError" class="error pad">{{ loadError }}</p>
    <p v-else-if="!catalog" class="muted pad">{{ t('Loading…') }}</p>
    <template v-else>
      <h2 class="title">{{ t('New character') }} · DC20</h2>
      <nav class="steps">
        <button v-for="(name, i) in STEPS" :key="i" type="button" class="pill" :class="{ current: step === i, done: reached(i) && i !== step && stepDone(i) }"
                :disabled="!reached(i)" data-test="creator-step" @click="goto(i)">{{ i + 1 }}. {{ name }}</button>
      </nav>

      <section class="body">
        <div class="step-body">
          <h3>{{ STEPS[step] }}</h3>

          <!-- 1. Class -->
          <template v-if="step === 0">
            <p class="muted">{{ t('Your class: how you fight, with weapons, with magic or both. It gives your HP, your Stamina or Mana Points and your first features.') }}</p>
            <div class="cards">
              <button v-for="c in catalog.classes" :key="c.key" type="button" class="pick-card" :class="{ on: cr.class === c.key }" :data-test="`class-${c.name}`" @click="chooseClass(c.key)">
                <b>{{ c.name }}</b> <span class="kind">{{ c.kind }}</span>
                <span class="nums">HP {{ c.hp }}<template v-if="c.sp"> · SP {{ c.sp }}</template><template v-if="c.mp"> · MP {{ c.mp }}</template></span>
                <span class="small muted">{{ short(c.subtitle, 90) }}</span>
              </button>
            </div>
            <div v-if="cls" class="detail" data-test="class-detail">
              <h4>{{ cls.name }}</h4>
              <p class="small">
                <b>HP</b> {{ cls.hp }}<template v-if="cls.sp"> · <b>SP</b> {{ cls.sp }} · <b>{{ t('Maneuvers') }}</b> {{ cls.maneuversKnown }}</template>
                <template v-if="cls.mp"> · <b>MP</b> {{ cls.mp }} · <b>{{ t('Spells') }}</b> {{ cls.spellsKnown }}</template>
              </p>
              <p class="small"><b>{{ t('Combat Training') }}:</b> {{ cls.combatTraining }}</p>
              <p class="small muted">{{ t('Level 1 features') }}</p>
              <details v-for="f in cls.features" :key="f.key" class="feature"><summary>{{ f.name }}</summary><p class="pre small">{{ f.description }}</p></details>
            </div>
          </template>

          <!-- 2. Ancestry and traits -->
          <template v-else-if="step === 1">
            <p class="muted">{{ t('Choose 1 or 2 ancestries, then spend 5 Ancestry Points on their traits. A trait with a negative cost gives points back.') }}</p>
            <div class="cards small-cards">
              <button v-for="a in catalog.ancestries" :key="a.key" type="button" class="pick-card" :class="{ on: cr.ancestries.includes(a.key) }"
                      :disabled="!cr.ancestries.includes(a.key) && cr.ancestries.length >= 2" :data-test="`ancestry-${a.name}`" @click="toggleAncestry(a.key)">
                <b>{{ a.name }}</b>
              </button>
            </div>
            <p class="budget" :class="{ over: ancestryPoints > catalog.points.ancestry }" data-test="ancestry-points">{{ t('Ancestry Points') }}: {{ ancestryPoints }} / {{ catalog.points.ancestry }}</p>
            <div v-for="a in ancestriesChosen" :key="a.key" class="traits">
              <h4>{{ a.name }}</h4>
              <template v-for="kind in ['Default', 'Expanded', 'Beast']" :key="kind">
                <div v-if="a.traits.some((x) => x.type === kind)" class="trait-group">
                  <p class="small muted">{{ kind }}</p>
                  <div v-for="tr in a.traits.filter((x) => x.type === kind)" :key="tr.key" class="trait" :class="{ on: traitTaken(tr) }">
                    <label class="trait-head">
                      <input type="checkbox" :checked="!!traitTaken(tr)" :data-test="`trait-${tr.name}`" @change="toggleTrait(tr)" />
                      <span class="cost" :class="{ neg: tr.cost < 0 }">{{ tr.cost }}</span>
                      <b>{{ tr.name }}</b>
                    </label>
                    <span class="small">{{ tr.description }}</span>
                    <select v-if="traitTaken(tr) && tr.choice" v-model="traitTaken(tr).choice" class="choice-select" :data-test="`trait-choice-${tr.name}`">
                      <option value="">{{ t('Choose…') }}</option>
                      <option v-for="o in choicesFor(tr.choice)" :key="o.value" :value="o.value">{{ o.name }}</option>
                    </select>
                  </div>
                </div>
              </template>
            </div>
          </template>

          <!-- 3. Attributes -->
          <template v-else-if="step === 2">
            <div class="methods">
              <label v-for="m in [['array', t('Standard Array'), '3, 1, 0, -2 + 2'], ['pointbuy', t('Point Buy'), '-2 + 12'], ['roll', t('Roll'), '1d6-3 ×4 + 2']]" :key="m[0]" class="method">
                <input type="radio" name="method" :checked="cr.method === m[0]" :data-test="`method-${m[0]}`" @change="setMethod(m[0])" /> {{ m[1] }} <span class="muted small">({{ m[2] }})</span>
              </label>
            </div>
            <p v-if="cr.method === 'roll'" class="small">{{ t('Rolled') }}: <b>{{ rolled.join(', ') }}</b> <button type="button" class="btn small" @click="setMethod('roll')">{{ t('Roll again') }}</button></p>
            <p class="budget" data-test="attribute-points">{{ t('Points to add') }}: {{ extraPoints - usedPoints }} <span class="muted small">({{ t('up to') }} {{ catalog.limits.attribute }})</span></p>
            <table class="attrs">
              <tr><th></th><th v-if="cr.method !== 'pointbuy'">{{ t('Value') }}</th><th>{{ t('Points') }}</th><th>{{ t('Traits') }}</th><th>{{ t('Total') }}</th></tr>
              <tr v-for="a in catalog.attributes" :key="a.id" :data-test="`attr-row-${a.id}`">
                <th>{{ a.name }}</th>
                <td v-if="cr.method !== 'pointbuy'">
                  <select :value="start[a.id] ?? ''" :data-test="`start-${a.id}`" @change="setStart(a.id, $event.target.value)">
                    <option value="">—</option>
                    <option v-if="start[a.id] !== null" :value="start[a.id]">{{ start[a.id] }}</option>
                    <option v-for="v in freeValues(a.id).filter((x) => x !== start[a.id])" :key="v" :value="v">{{ v }}</option>
                  </select>
                </td>
                <td class="plus">
                  <button type="button" class="btn small" @click="addPoint(a.id, -1)">−</button>
                  <span class="count">{{ added[a.id] }}</span>
                  <button type="button" class="btn small" :data-test="`add-${a.id}`" @click="addPoint(a.id, 1)">+</button>
                </td>
                <td class="muted">{{ traitChange(a.id) ? signed(traitChange(a.id)) : '' }}</td>
                <td><b :class="{ prime: finalOf(a.id) === prime }">{{ signed(finalOf(a.id)) }}</b></td>
              </tr>
            </table>
            <p class="small muted">{{ t('Your Prime Modifier is your highest Attribute: you want a 3 in one of them.') }} Prime: <b>{{ signed(prime) }}</b></p>
          </template>

          <!-- 4. Background -->
          <template v-else-if="step === 3">
            <p class="muted">{{ t('Your background: 5 Skill Points (plus your Intelligence), 3 Trade Points and 2 Language Points. At level 1 nothing goes above Novice. 1 Skill Point makes 2 Trade Points, 1 Trade Point 2 Language Points.') }}</p>
            <p class="budget" :class="{ over: used.skills > skillTotal }" data-test="skill-points">
              {{ t('Skill Points') }} {{ used.skills }} / {{ skillTotal }} · {{ t('Trade Points') }} {{ used.trades }} / {{ catalog.points.trades }} · {{ t('Language Points') }} {{ used.langs }} / {{ catalog.points.languages }}
            </p>
            <div class="cols three">
              <div>
                <h4>{{ t('Skills') }}</h4>
                <label v-for="s in catalog.skills" :key="s.key" class="check" :title="short(s.description, 300)">
                  <input type="checkbox" :checked="(cr.skills[s.name] ?? 0) > 0" :data-test="`skill-${s.name}`" @change="toggleLevel('skills', s.name)" />
                  {{ s.name }} <span class="muted small">{{ s.attribute }}</span>
                  <span v-if="expertiseOf('skill', s.name)" class="small accent">+1 {{ t('(trait)') }}</span>
                </label>
              </div>
              <div>
                <h4>{{ t('Trades') }}</h4>
                <details v-for="(list, group) in tradeGroups" :key="group" :open="list.some((x) => cr.trades[x.name])">
                  <summary>{{ group }}</summary>
                  <label v-for="tr in list" :key="tr.key" class="check">
                    <input type="checkbox" :checked="(cr.trades[tr.name] ?? 0) > 0" :data-test="`trade-${tr.name}`" @change="toggleLevel('trades', tr.name)" /> {{ tr.name }}
                    <span v-if="expertiseOf('trade', tr.name)" class="small accent">+1 {{ t('(trait)') }}</span>
                  </label>
                </details>
              </div>
              <div>
                <h4>{{ t('Languages') }}</h4>
                <p class="small muted">{{ t('Common: fluent.') }}</p>
                <div v-for="l in catalog.languages.filter((x) => x.name !== 'Common')" :key="l.key" class="lang">
                  <span class="grow">{{ l.name }} <span class="muted small">{{ l.group }}</span></span>
                  <select :value="cr.languages[l.name] ?? 0" :data-test="`language-${l.name}`" @change="setLanguage(l.name, $event.target.value)">
                    <option :value="0">—</option><option :value="1">Limited</option><option :value="2">Fluent</option>
                  </select>
                </div>
              </div>
            </div>
          </template>

          <!-- 5. Maneuvers and spells -->
          <template v-else-if="step === 4">
            <template v-if="cls?.maneuversKnown">
              <p class="budget" data-test="maneuver-count">{{ t('Maneuvers') }}: {{ chosen(cr.maneuvers).length }} / {{ cls.maneuversKnown }}</p>
              <PickSlots :key="cr.class" :picks="cr.maneuvers" :slots="cls.maneuversKnown" :items="maneuverItems" :all="maneuverItems" type="maneuvers"
                         :label="t('Maneuver')" testid="maneuver" :token="token" @update="cr.maneuvers = $event" />
            </template>
            <template v-if="cls?.spellsKnown">
              <div v-if="spellChoice" class="spell-list" data-test="spell-list">
                <b>{{ spellChoice.startsWith('source') ? t('Choose your Spell Source') : t('Choose your Spell Schools') }}</b> ({{ cr.spellList.length }} / {{ spellChoiceCount }})
                <div class="chips">
                  <button v-for="x in spellChoiceOptions" :key="x" type="button" class="chip" :class="{ on: cr.spellList.includes(x) }" :data-test="`list-${x}`" @click="toggleSpellList(x)">{{ x }}</button>
                </div>
              </div>
              <p class="budget" data-test="spell-count">{{ t('Spells') }}: {{ chosen(cr.spells).length }} / {{ cls.spellsKnown }} <span class="muted small">({{ spellsOffered.length }} {{ t('on your list') }})</span></p>
              <PickSlots :key="cr.class" :picks="cr.spells" :slots="cls.spellsKnown" :items="spellItems(spellsOffered)" :all="spellItems(catalog.spells)" type="spells"
                         :label="t('Spell')" testid="spell" :token="token" @update="cr.spells = $event" />
            </template>
            <p v-if="!cls?.maneuversKnown && !cls?.spellsKnown" class="muted">{{ t('Your class learns no maneuvers or spells at level 1.') }}</p>
          </template>

          <!-- 6. Equipment -->
          <template v-else-if="step === 5">
            <p class="muted">{{ t('Combat Training') }}: <b>{{ training }}</b></p>
            <div class="equip">
              <div>
                <h4>{{ t('Weapons') }}</h4>
                <PickSlots bare :numbered="false" :picks="carried(weaponItems)" :slots="carriedSlots(weaponItems)" :items="weaponItems" :all="weaponItems" type="weapons"
                           :label="t('Weapon')" testid="weapon" :none="t('None')" @update="carry(weaponItems, $event)" @look="looked = $event" />
                <h4>{{ t('Spell Focuses') }}</h4>
                <PickSlots bare :numbered="false" :picks="carried(focusItems)" :slots="carriedSlots(focusItems)" :items="focusItems" :all="focusItems" type="focuses"
                           :label="t('Spell Focus')" testid="focus" :none="t('None')" @update="carry(focusItems, $event)" @look="looked = $event" />
                <h4>{{ t('Armor') }}</h4>
                <PickSlots bare :numbered="false" :picks="[cr.armor]" :slots="1" :items="armorItems" :all="armorItems" type="armor"
                           :label="t('Armor')" testid="armor" :none="t('None')" @update="cr.armor = $event[0]" @look="looked = $event" />
                <h4>{{ t('Shield') }}</h4>
                <PickSlots bare :numbered="false" :picks="[cr.shield]" :slots="1" :items="shieldItems" :all="shieldItems" type="shields"
                           :label="t('Shield')" testid="shield" :none="t('None')" @update="cr.shield = $event[0]" @look="looked = $event" />
              </div>
              <PickDetail :pick-key="looked?.key ?? ''" :type="looked?.type ?? ''" :token="token" data-test="equipment-detail" />
            </div>
          </template>

          <!-- 7. Name and details -->
          <template v-else-if="step === 6">
            <div class="details-form">
              <label>{{ t('Name') }}<input v-model="cr.name" maxlength="80" data-test="creator-name" /></label>
              <label>{{ t('Player') }}<input v-model="cr.player" maxlength="80" /></label>
              <label class="wide">{{ t('Appearance') }}<textarea v-model="cr.appearance" rows="3" maxlength="1500"></textarea></label>
              <label class="wide">{{ t('Notes') }}<textarea v-model="cr.notes" rows="6" maxlength="4000"></textarea></label>
            </div>
          </template>

          <!-- 8. Review: the sheet the choices make -->
          <template v-else>
            <template v-if="preview?.problems.length">
              <p class="error">{{ t('Not finished yet:') }}</p>
              <ul><li v-for="p in preview.problems" :key="p" data-test="problem">{{ p }}</li></ul>
            </template>
            <p v-else-if="preview" class="muted">{{ t('This is how the sheet will start. You can change anything on it afterwards.') }}</p>
            <p v-else class="muted">{{ t('Checking…') }}</p>
            <SheetView v-if="previewSheet" :me="previewSheet" :token="token" patch-path="/gm/preview" readonly data-test="preview-sheet" />
          </template>
        </div>

        <footer class="foot">
          <button type="button" class="btn" :disabled="step === 0" data-test="creator-back" @click="step -= 1">&lt; {{ t('Back') }}</button>
          <button v-if="step < LAST" type="button" class="btn" :disabled="!stepDone(step)" :title="stepDone(step) ? '' : t('Finish this step first')" data-test="creator-next" @click="next">{{ t('Next') }} &gt;</button>
          <button v-else type="button" class="btn primary" :disabled="!preview || preview.problems.length > 0 || busy" data-test="creator-create" @click="create">{{ t('Create character') }}</button>
          <button type="button" class="btn" data-test="creator-random" :disabled="busy" @click="randomize">{{ t('Random character') }}</button>
          <button type="button" class="btn ghost" data-test="creator-cancel" @click="emit('cancel')">{{ t('Cancel') }}</button>
          <span class="muted note">{{ note }}</span>
        </footer>
      </section>
    </template>
  </div>
</template>

<style scoped>
.creator { display: flex; flex-direction: column; gap: 10px; padding: 12px 14px; height: 100%; box-sizing: border-box; min-height: 0; }
.pad { padding: 1rem; }
.title { margin: 0; text-align: center; font-size: 1.1rem; color: var(--green-dark); font-family: var(--display); }
.steps { flex: none; display: flex; flex-wrap: wrap; gap: 6px; }
.pill { background: var(--parchment); color: var(--muted); border: 1px solid var(--line); border-radius: 999px; padding: 5px 12px; font: inherit; white-space: nowrap; cursor: pointer; }
.pill:disabled { cursor: default; opacity: 0.6; }
.pill.done { color: var(--ink); }
.pill.current { color: #fff; background: var(--green); border-color: var(--green-dark); }
.body { flex: 1; min-width: 0; min-height: 0; display: flex; flex-direction: column; }
.step-body { flex: 1; overflow-y: auto; padding: 4px 2px 12px; }
.step-body h3 { margin: 0 0 8px; font-size: 1.25rem; font-weight: 500; }
.step-body h4 { margin: 12px 0 4px; color: var(--brown); }
.foot { display: flex; align-items: center; gap: 8px; flex-wrap: wrap; padding: 8px 12px; border-top: 1px solid var(--line); }
.note { margin-left: 12px; }
.btn { padding: 4px 14px; border: 1px solid var(--line); border-radius: 6px; background: var(--button-bg); color: var(--ink); font: inherit; cursor: pointer; }
.btn:disabled { opacity: 0.45; cursor: default; }
.btn.small { padding: 0 8px; font-size: 0.85rem; }
.btn.ghost { background: none; }
.btn.primary { background: var(--green-dark); border-color: var(--green-dark); color: var(--on-accent); font-weight: 600; }
.cards { display: grid; grid-template-columns: repeat(auto-fill, minmax(190px, 1fr)); gap: 8px; }
.small-cards { grid-template-columns: repeat(auto-fill, minmax(120px, 1fr)); }
.pick-card { display: flex; flex-direction: column; align-items: flex-start; gap: 2px; padding: 8px 10px; border: 1px solid var(--line); border-radius: 8px; background: var(--cream); font: inherit; color: var(--ink); text-align: left; cursor: pointer; }
.pick-card:disabled { opacity: 0.5; cursor: default; }
.pick-card.on { border: 2px solid var(--green); background: var(--pick-bg); }
.kind { font-size: 0.75rem; text-transform: capitalize; color: var(--muted); }
.nums { font-size: 0.85rem; font-weight: 600; }
.detail { margin-top: 12px; padding: 10px 12px; border: 1px solid var(--line); border-radius: 8px; background: var(--cream); }
.detail h4 { margin-top: 0; font-family: var(--display); }
.feature summary { cursor: pointer; font-weight: 600; }
.pre { white-space: pre-wrap; }
.budget { font-weight: 600; margin: 8px 0; }
.budget.over { color: var(--red-dark); }
.traits h4 { font-family: var(--display); }
.trait { display: grid; grid-template-columns: 1fr; gap: 2px; padding: 6px 8px; border-bottom: 1px dotted var(--line); }
.trait.on { background: var(--pick-bg); }
.trait-head { display: flex; align-items: center; gap: 6px; cursor: pointer; }
.cost { display: inline-block; min-width: 1.6em; text-align: center; border-radius: 999px; background: var(--brown); color: var(--cream); font-size: 0.8rem; }
.cost.neg { background: var(--red-dark); }
.choice-select { justify-self: start; }
.methods { display: flex; gap: 16px; flex-wrap: wrap; }
.attrs { border-collapse: collapse; margin-top: 8px; }
.attrs th, .attrs td { padding: 4px 14px 4px 0; text-align: left; }
.plus { white-space: nowrap; }
.count { display: inline-block; min-width: 1.5rem; text-align: center; }
.prime { color: var(--green-dark); }
.cols { display: grid; grid-template-columns: 1fr 1fr; gap: 20px; }
.cols.three { grid-template-columns: repeat(3, minmax(0, 1fr)); }
.check { display: block; padding: 1px 0; }
.lang { display: flex; gap: 8px; align-items: center; padding: 1px 0; }
.grow { flex: 1; }
.accent { color: var(--green-dark); }
.pick-row.on { background: var(--pick-bg); }
.spell-list { padding: 8px 12px; border: 2px solid var(--green-dark); border-radius: var(--radius); background: var(--cream); margin-bottom: 8px; }
.chips { display: flex; gap: 6px; flex-wrap: wrap; margin-top: 6px; }
.chip { border: 1px solid var(--line); border-radius: 999px; padding: 2px 10px; background: var(--parchment); cursor: pointer; font: inherit; }
.chip.on { background: var(--green); color: #fff; border-color: var(--green-dark); }
.field { display: flex; flex-direction: column; gap: 3px; margin-top: 10px; max-width: 340px; }
.equip { display: grid; grid-template-columns: minmax(0, 1fr) minmax(0, 1.4fr); gap: 16px; align-items: start; }
.details-form { display: grid; grid-template-columns: 1fr 1fr; gap: 12px; }
.details-form label { display: flex; flex-direction: column; gap: 4px; font-weight: 600; }
.details-form .wide { grid-column: 1 / -1; }
.details-form :is(input, textarea) { width: 100%; box-sizing: border-box; background: var(--field); border: 1px solid var(--line); border-radius: 8px; color: var(--ink); font: inherit; font-weight: 400; padding: 7px 10px; }
@media (max-width: 700px) { .equip, .details-form { grid-template-columns: 1fr; } }
.field input, .field textarea, select { font: inherit; padding: 4px 8px; border: 1px solid var(--line); border-radius: 6px; background: var(--field); color: var(--ink); }
.muted { color: var(--muted); }
.error { color: var(--red-dark); }
@media (max-width: 700px) { .cols, .cols.three { grid-template-columns: 1fr; } }
</style>
