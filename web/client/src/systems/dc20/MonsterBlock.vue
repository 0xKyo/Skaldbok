<script setup>
// A DC20 monster as the Monster Starter Pack prints one: its numbers at the top (Health, the Defenses with their Heavy and Brutal Hit
// thresholds, the attributes with the saves it has Mastery in), then its features, actions (with their AP), enhancements, reactions and
// legendary actions. Its picture, when its pack has one (images/monsters/<id>.png), and the prompt to paint it with.
// The card's data comes from tools/dc20/monsters.py (props and lists of a card); its fields and text are what the search and the board use.
import { computed, ref } from 'vue';
import { t } from '../../i18n.js';
import MessageImage from '../../components/MessageImage.vue';
import RuleText from '../../components/RuleText.vue';

const props = defineProps({
  entry: { type: Object, required: true },         // a card of the Reference (publicCard): props, lists, image
  token: { type: String, required: true },
  gmPrefix: { type: String, default: '' },
});
const emit = defineEmits(['follow']);

const p = computed(() => props.entry.props ?? {});
const l = computed(() => props.entry.lists ?? {});
const n = (key) => Number(p.value[key] ?? 0);
const signed = (v) => (v >= 0 ? `+${v}` : `−${-v}`);

const ATTRS = [['might', 'MIG', 'Might'], ['agility', 'AGI', 'Agility'], ['charisma', 'CHA', 'Charisma'], ['intelligence', 'INT', 'Intelligence']];
const attributes = computed(() => ATTRS.map(([id, short, long]) => {
  const value = n(id);
  const mastered = (l.value.saves ?? []).includes(id);
  return { id, short, long, value, save: mastered ? value + n('combat_mastery') : null };
}));
const defenses = computed(() => [['pd', 'PD', 'Precision Defense'], ['ad', 'AD', 'Area Defense']].map(([id, label, long]) => ({ id, label, long, value: n(id) })));
const reductions = computed(() => [['pdr', 'PDR'], ['edr', 'EDR'], ['mdr', 'MDR']].filter(([id]) => n(id) > 0).map(([id, label]) => ({ label, value: n(id) })));
const movement = computed(() => [`${n('speed')}`, ...(l.value.movement ?? [])].join(', '));

// "(2) Tear Apart: Melee Attack ..." -> its cost, its name and its text; "Keen Smell: ADV ..." -> a name and a text
function parts(line) {
  const m = /^\((\+?\d+)\)\s*([^:]+):\s*(.*)$/.exec(line) ?? /^()([^:]{1,60}):\s*(.*)$/.exec(line);
  return m ? { cost: m[1], name: m[2].trim(), text: m[3] } : { cost: '', name: '', text: line };
}
const sections = computed(() => [
  ['features', t('Features')],
  ['actions', `${t('Actions')} (${n('ap')} AP)`],
  ['enhancements', t('Attack Enhancements')],
  ['reactions', t('Reactions')],
  ['legendary', `${t('Legendary Actions')} (${n('lap')} LAP)`],
].filter(([key]) => (l.value[key] ?? []).length).map(([key, title]) => ({ key, title, items: l.value[key].map(parts) })));

const lines = computed(() => [
  ['Skills', (l.value.skills ?? []).join(', ')],
  ['Senses', p.value.senses],
  ['Languages', p.value.languages],
  ['Resistances', (l.value.resistances ?? []).join(', ')],
  ['Vulnerabilities', (l.value.vulnerabilities ?? []).join(', ')],
  ['Immunities', (l.value.immunities ?? []).join(', ')],
  ['Condition Immunities', (l.value.condition_immunities ?? []).join(', ')],
  ['Habitat', (l.value.habitat ?? []).join(', ')],
].filter(([, v]) => v));

const imagePath = computed(() => (props.entry.image ? `${props.gmPrefix}${props.entry.image}` : ''));
const copied = ref(false);
async function copyPrompt() {
  try {
    await navigator.clipboard.writeText(p.value.art ?? '');
    copied.value = true;
    setTimeout(() => (copied.value = false), 1500);
  } catch { /* no clipboard (an old browser, no https): the text is there to select */ }
}
</script>

<template>
  <div class="monster" data-test="monster-block">
    <div class="m-top">
      <div class="m-head">
        <p class="m-kind" data-test="monster-kind">{{ p.size }} {{ p.type }} · {{ t('Level') }} {{ p.level }} {{ p.role }}
          <span class="tier" :class="String(p.tier).toLowerCase()" data-test="monster-tier">{{ p.tier }}</span>
        </p>
        <p v-if="p.lore" class="m-lore">{{ p.lore }}</p>
      </div>
      <MessageImage v-if="imagePath" :key="imagePath" class="m-image" :token="token" :path="imagePath" :alt="entry.name" />
    </div>

    <div class="m-stats">
      <div class="m-box hp" :title="t('Health Points')"><span class="k">HP</span><b data-test="monster-hp">{{ p.hp }}</b></div>
      <div v-for="d in defenses" :key="d.id" class="m-box" :title="t(d.long)" :data-test="`monster-${d.id}`">
        <span class="k">{{ d.label }}</span><b>{{ d.value }}</b><small>{{ d.value + 5 }} / {{ d.value + 10 }}</small>
      </div>
      <div v-for="r in reductions" :key="r.label" class="m-box dr"><span class="k">{{ r.label }}</span><b>{{ r.value }}</b></div>
    </div>

    <div class="m-attrs">
      <div v-for="a in attributes" :key="a.id" class="m-attr" :class="{ save: a.save !== null }" :title="a.long" :data-test="`monster-${a.id}`">
        <span class="k">{{ a.short }}</span><b>{{ signed(a.value) }}</b>
        <small v-if="a.save !== null" :title="t('Save')">({{ signed(a.save) }})</small>
      </div>
    </div>

    <dl class="m-line">
      <div><dt>{{ t('Attack') }}</dt><dd data-test="monster-attack">{{ signed(n('attack')) }}</dd></div>
      <div><dt>{{ t('Save DC') }}</dt><dd data-test="monster-dc">{{ p.save_dc }}</dd></div>
      <div><dt>{{ t('Speed') }}</dt><dd>{{ movement }}</dd></div>
      <div><dt>AP</dt><dd>{{ p.ap }}<template v-if="n('lap')"> · LAP {{ p.lap }}</template><template v-if="n('boss_points')"> · {{ t('Boss Points') }} {{ p.boss_points }}</template></dd></div>
    </dl>

    <dl class="m-props">
      <template v-for="[k, v] in lines" :key="k">
        <dt>{{ t(k) }}</dt><dd>{{ v }}</dd>
      </template>
    </dl>

    <section v-for="s in sections" :key="s.key" class="m-section" :data-test="`monster-${s.key}`">
      <h3>{{ s.title }}</h3>
      <p v-for="(it, i) in s.items" :key="i" class="m-item">
        <span v-if="it.cost" class="cost">{{ it.cost.startsWith('+') ? it.cost : `${it.cost}` }}</span>
        <b v-if="it.name">{{ it.name }}.</b>{{ ' ' }}
        <RuleText :text="it.text" @follow="(k) => emit('follow', k)" />
      </p>
    </section>

    <section v-if="p.tactics" class="m-section">
      <h3>{{ t('Tactics') }}</h3>
      <p class="m-item">{{ p.tactics }}</p>
    </section>

    <details v-if="p.art" class="m-art" data-test="monster-art">
      <summary>{{ t('Art prompt') }}</summary>
      <p class="prompt">{{ p.art }}</p>
      <button type="button" class="btn secondary small" @click="copyPrompt">{{ copied ? t('Copied') : t('Copy') }}</button>
      <p v-if="!entry.image" class="muted small">{{ t('Save its picture as') }} <code>images/monsters/{{ entry.key.split('/').pop() }}.png</code> {{ t('in its pack.') }}</p>
    </details>
  </div>
</template>

<style scoped>
.monster { display: grid; gap: 12px; margin-top: 8px; }
.m-top { display: flex; gap: 16px; align-items: flex-start; }
.m-head { flex: 1; min-width: 0; }
.m-kind { margin: 0; font-style: italic; color: var(--muted); }
.m-lore { margin: 6px 0 0; }
.m-image { flex: none; width: min(220px, 40%); border-radius: 8px; }
.tier { font-style: normal; font-size: 0.75rem; padding: 1px 8px; border-radius: 999px; border: 1px solid var(--line); margin-left: 6px; }
.tier.high, .tier.boss { border-color: var(--red); color: var(--red-dark); }
.tier.solo { background: var(--red); border-color: var(--red-dark); color: #fff; }
.tier.minion, .tier.low { color: var(--muted); }
.m-stats, .m-attrs { display: flex; flex-wrap: wrap; gap: 8px; }
.m-box, .m-attr { display: grid; justify-items: center; min-width: 4.4rem; padding: 6px 10px; border: 1px solid var(--line); border-radius: 8px; background: rgba(255, 255, 255, 0.35); }
.m-box b, .m-attr b { font-size: 1.35rem; line-height: 1.1; }
.m-box small, .m-attr small { color: var(--muted); font-size: 0.75rem; }
.m-box.hp { border-color: var(--red); }
.m-box .k, .m-attr .k { font-size: 0.75rem; letter-spacing: 0.08em; color: var(--muted); font-weight: 700; }
.m-attr.save { border-color: var(--green); }
.m-line { display: flex; flex-wrap: wrap; gap: 4px 18px; margin: 0; padding: 6px 0; border-top: 1px solid var(--line); border-bottom: 1px solid var(--line); }
.m-line div { display: flex; gap: 6px; align-items: baseline; }
.m-line dt { color: var(--muted); font-size: 0.85rem; }
.m-line dd { margin: 0; font-weight: 700; }
.m-props { display: grid; grid-template-columns: max-content 1fr; gap: 2px 12px; margin: 0; }
.m-props dt { color: var(--muted); font-size: 0.85rem; }
.m-props dd { margin: 0; }
.m-section h3 { margin: 4px 0; font-size: 0.95rem; letter-spacing: 0.08em; text-transform: uppercase; color: var(--red-dark); border-bottom: 1px solid var(--line); }
.m-item { margin: 4px 0; }
.cost { display: inline-block; min-width: 1.6em; padding: 0 5px; margin-right: 4px; border-radius: 6px; background: var(--green-dark); color: #fff; font-size: 0.8rem; font-weight: 700; text-align: center; }
.m-art summary { cursor: pointer; color: var(--muted); }
.m-art .prompt { font-family: ui-monospace, monospace; font-size: 0.8rem; background: rgba(255, 255, 255, 0.5); padding: 8px; border-radius: 6px; user-select: all; }
@media (max-width: 560px) { .m-top { flex-direction: column-reverse; } .m-image { width: 100%; } }
</style>
