<script setup>
// GM interface: tabs along the top, like the player's page. Character (a dropdown of every character, with its sheet), Chat, Rules
// (the Reference, the same the players have) and Homebrew (only the GM has it: what the GM makes).
import { computed, inject, onBeforeUnmount, onMounted, provide, ref, watch } from 'vue';
import { ApiError, apiGet, apiSend } from '../api.js';
import { t } from '../i18n.js';
import ChatView from './ChatView.vue';
import AdventuresView from './AdventuresView.vue';
import HomebrewView from './HomebrewView.vue';
import MasterView from './MasterView.vue';
import ReferenceView from './ReferenceView.vue';
import { useBoard } from '../board.js';
import { useCampaigns } from '../campaigns.js';
import { useReference } from '../reference.js';
import { useSessions } from '../sessions.js';
import { creatorFor, describeCharacter, sheetFor } from '../systems/index.js';

const POLL_MS = 3000;
const nav = inject('nav', null);        // back and forward between what was looked at (App provides it)

const props = defineProps({
  token: { type: String, required: true },
});

// ---- state ----
const characters = ref([]);
const threads = ref([]);
const system = ref(null);           // the game system that runs ({id, name, ruleset, creator}): what "New character" makes
const creatorView = computed(() => (system.value?.creator === false ? null : creatorFor(system.value)));

const TABS = ['character', 'chat', 'rules', 'adventures', 'master', 'homebrew'];
const tab = ref(TABS.includes(window.location.hash.slice(1).split('/')[0]) ? window.location.hash.slice(1).split('/')[0] : 'character');       // the tab is in the address (#master), so a reload comes back to it
const selectedId = ref(null);       // the character the Character and Chat tabs show
const sheet = ref(null);
const chat = ref({ messages: [], gmRead: '', playerRead: '' });
const reference = useReference(props.token, '/gm');
const board = useBoard(() => props.token);      // the Master tab's canvas; a 📌 anywhere in the app adds to it
provide('board', board);
const sessions = useSessions(() => props.token, board.say);      // a board for each game played; the Screen sends copies to the active one
provide('sessions', sessions);
const campaigns = useCampaigns(() => props.token, board.say);      // a name and the characters that play it; each has its sessions
provide('campaigns', campaigns);
provide('characters', characters);                                   // for assigning them to a campaign

const offline = ref(false);
const problem = ref('');
const creator = ref(null);          // null, or the creator is open: 'wizard' from the first step, 'random' already filled in
const confirmingCharDelete = ref(false);
let timer = null;

const selected = computed(() => characters.value.find((c) => c.id === selectedId.value) ?? null);
const unreadOf = (id) => threads.value.find((th) => th.characterId === id)?.unread ?? 0;
const totalUnread = computed(() => threads.value.reduce((n, th) => n + (th.unread ?? 0), 0));

const tabs = computed(() => [
  { id: 'character', label: t('Character') },
  { id: 'chat', label: totalUnread.value > 0 && tab.value !== 'chat' ? t('Chat ({n})', { n: totalUnread.value }) : t('Chat') },
  { id: 'rules', label: t('Rules') },
  { id: 'adventures', label: t('Adventures') },
  { id: 'master', label: t('Master') },
  { id: 'homebrew', label: t('Homebrew') },
]);

// ---- data loading ----
async function loadCharacterList() {
  const data = await apiGet('/gm/characters', props.token);
  characters.value = (data.characters ?? []).sort((a, b) => a.name.localeCompare(b.name));
  // the game system was switched (here, or from another window): everything on this page is the other one's now
  if (data.system && system.value && data.system.id !== system.value.id) window.location.reload();
  if (data.system) system.value = data.system;
}

async function loadSelected() {
  if (!selectedId.value) return;
  const id = selectedId.value;
  const [sheetData, chatData] = await Promise.all([
    apiGet(`/gm/characters/${id}`, props.token),
    apiGet(`/gm/chat/${id}`, props.token).catch(() => null),
  ]);
  if (id !== selectedId.value) return;                 // another character was picked meanwhile
  sheet.value = sheetData;
  if (chatData) chat.value = chatData;
}

async function loadThreadSummaries() {
  const data = await apiGet('/gm/chat', props.token);
  threads.value = data.threads ?? [];
}

async function refresh() {
  try {
    await Promise.all([loadCharacterList(), loadThreadSummaries()]);
    // the dropdown always has a character picked while there is one
    if (!characters.value.some((c) => c.id === selectedId.value)) {
      selectedId.value = null;
      sheet.value = null;
      if (characters.value.length && !creator.value) await selectCharacter(characters.value[0].id);
    }
    if (selectedId.value) await loadSelected();
    offline.value = false;
    problem.value = '';
  } catch (e) {
    if (e instanceof ApiError && e.status === 401) {
      problem.value = e.message;
    } else {
      offline.value = true;
    }
  }
}

// ---- characters ----
async function selectCharacter(id) {
  creator.value = null;
  confirmingCharDelete.value = false;
  selectedId.value = id || null;
  sheet.value = null;
  chat.value = { messages: [], gmRead: '', playerRead: '' };
  if (id) await loadSelected();
}

watch(tab, (id) => window.history.replaceState(window.history.state, '', `${window.location.pathname}${window.location.search}#${id}`));

// the tab and the character picked are two of the things the ◀ ▶ buttons remember
watch([tab, selectedId], ([, now], old) => nav?.record('gm', { tab: tab.value, char: selectedId.value }, old?.[1] === null && now !== null && !!nav?.slice('gm')), { immediate: true });
watch(() => nav?.tick.value, async () => {
  const s = nav.slice('gm');
  if (!s) return;
  if (s.tab) tab.value = s.tab;
  if (s.char && s.char !== selectedId.value && characters.value.some((c) => c.id === s.char)) await selectCharacter(s.char);
});

async function openCreator(mode) {
  tab.value = 'character';
  if (creatorView.value) {
    creator.value = mode;
    return;
  }
  // a game system without a creator: a blank sheet, to fill in by hand
  try {
    const made = await apiSend('POST', '/gm/characters', props.token, {});
    await characterCreated(made.id);
  } catch (e) {
    problem.value = e instanceof ApiError ? e.message : t('Could not create the character.');
  }
}

async function characterCreated(id) {
  creator.value = null;
  await refresh();
  tab.value = 'character';
  await selectCharacter(id);
}

// Deleting a character removes its file; it asks first.
async function deleteCharacter() {
  const id = selectedId.value;
  if (!id) return;
  try {
    await apiSend('DELETE', `/gm/characters/${id}`, props.token);
  } catch { confirmingCharDelete.value = false; return; }
  confirmingCharDelete.value = false;
  selectedId.value = null;
  sheet.value = null;
  await refresh();
}

// If the sheet links to a rule, open it in the Rules tab
function goToRules(target) {
  tab.value = 'rules';
  reference.goTo(target);
}

function schedule() {
  clearTimeout(timer);
  timer = setTimeout(async () => {
    if (!document.hidden) await refresh();
    schedule();
  }, POLL_MS);
}

// the tabs live in the header row of App (next to the name); on their own they stay here
const tabsSlot = ref(null);
onMounted(async () => {
  tabsSlot.value = document.getElementById('gm-tabs');
  await Promise.all([refresh(), reference.load().catch(() => {}), board.load(), sessions.refresh(), campaigns.refresh()]);
  schedule();
});
onBeforeUnmount(() => clearTimeout(timer));
</script>

<template>
  <div class="gm-view">
    <Teleport :to="tabsSlot" :disabled="!tabsSlot">
      <nav class="tabs" role="tablist">
        <button v-for="tb in tabs" :key="tb.id" role="tab" :aria-selected="tab === tb.id" data-test="gm-tab" @click="tab = tb.id">{{ tb.label }}</button>
      </nav>
    </Teleport>

    <p v-if="problem" class="error" style="padding: 1rem;">{{ problem }}</p>
    <p v-else-if="offline" class="error" style="padding: 0 0 1rem;">{{ t('Cannot reach the server. Trying again…') }}</p>

    <template v-if="!problem">
      <!-- the character picked in the dropdown: Character shows its sheet, Chat its conversation -->
      <div v-if="(tab === 'character' && !creator) || tab === 'chat'" class="pick-bar">
        <select :value="selectedId ?? ''" :aria-label="t('Character')" data-test="character-select" :disabled="!characters.length" @change="selectCharacter($event.target.value)">
          <option v-if="!characters.length" value="">{{ t('No characters yet') }}</option>
          <option v-for="c in characters" :key="c.id" :value="c.id">{{ c.name || c.id }}{{ unreadOf(c.id) ? ` (${unreadOf(c.id)})` : '' }}{{ describeCharacter(c) ? ` · ${describeCharacter(c)}` : '' }}</option>
        </select>
        <template v-if="tab === 'character'">
          <button type="button" class="pick-btn" data-test="new-character" @click="openCreator('wizard')">{{ t('+ New character') }}</button>
          <button v-if="creatorView" type="button" class="pick-btn" data-test="new-random" @click="openCreator('random')">{{ t('Random') }}</button>
          <span v-if="selected" class="char-actions">
            <a v-if="selected.link" :href="selected.link" target="_blank" class="player-link">{{ t('Player link ↗') }}</a>
            <button v-if="!confirmingCharDelete" type="button" class="del-btn" data-test="delete-character" @click="confirmingCharDelete = true">{{ t('Delete character') }}</button>
            <span v-else class="confirm" data-test="char-delete-confirm">{{ t('Delete «{name}»? This cannot be undone.', { name: selected.name }) }}
              <button type="button" class="del-btn sure" data-test="char-delete-yes" @click="deleteCharacter">{{ t('Delete') }}</button>
              <button type="button" class="del-btn" data-test="char-delete-no" @click="confirmingCharDelete = false">{{ t('Cancel') }}</button>
            </span>
          </span>
        </template>
      </div>

      <!-- Character -->
      <template v-if="tab === 'character'">
        <component :is="creatorView" v-if="creator && creatorView" :key="creator" :token="token" :random="creator === 'random'" @created="characterCreated" @cancel="creator = null" />
        <template v-else-if="selected">
          <component
            :is="sheetFor(sheet)"
            v-if="sheet"
            :me="sheet"
            :token="token"
            :patch-path="`/gm/characters/${selectedId}`"
            @updated="(fresh) => { sheet = fresh; loadCharacterList(); }"
            @goto-rules="goToRules"
          />
          <p v-else class="muted" style="padding: 1rem;">{{ t('Loading…') }}</p>
        </template>
        <p v-else class="muted" style="padding: 1rem;">{{ t('There are no characters yet. Use “+ New character” or “Random”.') }}</p>
      </template>

      <!-- Chat: for now the player's own view, of the character picked above -->
      <template v-else-if="tab === 'chat'">
        <ChatView
          v-if="selectedId"
          :key="selectedId"
          :thread="chat"
          :token="token"
          :send-path="`/gm/chat/${selectedId}`"
          :read-path="`/gm/chat/${selectedId}/read`"
          :as-gm="true"
          @sent="loadSelected"
        />
        <p v-else class="muted" style="padding: 1rem;">{{ t('There are no characters to talk to yet.') }}</p>
      </template>

      <!-- Rules: the Reference, exactly the players' -->
      <ReferenceView v-else-if="tab === 'rules'" :state="reference" :token="token" gm-prefix="/gm" />

      <!-- Adventures: the packs that have an adventure.yaml, to read -->
      <AdventuresView v-else-if="tab === 'adventures'" :token="token" />
      <!-- Master: the board where the GM pins things from anywhere, writes notes and links them -->
      <MasterView v-else-if="tab === 'master'" :token="token" />
      <!-- Homebrew: the GM's own creatures -->
      <HomebrewView v-else-if="tab === 'homebrew'" :token="token" />
    </template>

    <p v-if="board.notice.value" class="board-toast" role="status" data-test="board-toast">{{ board.notice.value }}</p>
  </div>
</template>

<style scoped>
.pick-bar { display: flex; align-items: center; gap: 8px; flex-wrap: wrap; margin-bottom: 12px; }
.pick-bar select { flex: 1 1 260px; max-width: 460px; font: inherit; padding: 6px 10px; border: 1px solid var(--line); border-radius: 8px; background: #fbf6e6; color: var(--ink); }
.pick-btn { padding: 5px 14px; border: 1px solid var(--green-dark); border-radius: 20px; background: none; color: var(--green-dark); font: inherit; font-size: 0.85rem; font-weight: 600; cursor: pointer; }
.pick-btn:hover:not(:disabled) { background: var(--green-dark); color: #f3ead2; }
.pick-btn:disabled { opacity: 0.45; cursor: default; }

.char-actions { margin-left: auto; display: inline-flex; align-items: center; gap: 12px; flex-wrap: wrap; justify-content: flex-end; }
.player-link { font-size: 0.85rem; color: var(--green-dark); }
.player-link:hover { text-decoration: underline; }
.del-btn { padding: 3px 12px; border: 1px solid var(--line); border-radius: 20px; background: none; color: var(--muted); font: inherit; font-size: 0.8rem; cursor: pointer; }
.del-btn:hover { color: var(--danger, #c0392b); border-color: var(--danger, #c0392b); }
.del-btn.sure { background: var(--danger, #c0392b); border-color: var(--danger, #c0392b); color: #fff; }
.confirm { display: inline-flex; align-items: center; gap: 8px; flex-wrap: wrap; font-size: 0.85rem; color: var(--danger, #c0392b); }

.board-toast { position: fixed; z-index: 9000; left: 50%; bottom: 22px; transform: translateX(-50%); margin: 0; padding: 8px 18px; border-radius: 22px; background: var(--green-dark); color: #f3ead2; font-size: 0.88rem; box-shadow: 0 3px 12px rgba(0, 0, 0, 0.3); }

.muted { color: var(--muted); }
</style>
