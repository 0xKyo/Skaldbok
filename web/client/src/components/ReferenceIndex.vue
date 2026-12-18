<script setup>
// The reference index list (Abilities, Armor, World, …). `state` comes from useReference(). The open entry that has several pages
// (Equipment: Armor, Shields...) lists them under itself; the first is the one it opens on.
const props = defineProps({ state: { type: Object, required: true } });
const open = (r) => props.state.current?.type === r.type && props.state.current?.mode === r.mode;
</script>

<template>
  <ul class="ref-list">
    <template v-for="r in state.items" :key="r.mode + r.type">
      <li class="ref-item" :class="{ active: open(r) }" @click="state.select(r)">
        <span class="ref-name">{{ r.label }}</span>
        <span v-if="r.count !== null" class="ref-count">{{ r.count }}</span>
      </li>
      <li v-if="open(r) && state.current.tabs.length > 1" class="ref-subs">
        <ul class="ref-list">
          <li v-for="(tb, i) in state.current.tabs" :key="tb.type + tb.mode" class="ref-item ref-sub" :class="{ active: state.current.tab === i }"
              data-test="ref-sub" @click="state.current.tab = i">
            <span class="ref-name">{{ tb.label }}</span>
            <span v-if="tb.count != null" class="ref-count">{{ tb.count }}</span>
          </li>
        </ul>
      </li>
    </template>
  </ul>
</template>

<style scoped>
.ref-list { list-style: none; margin: 0; padding: 0; }
.ref-item {
  display: flex;
  align-items: center;
  padding: 5px 12px;
  cursor: pointer;
  border-left: 3px solid transparent;
}
.ref-item:hover { background: var(--hover-bg, #f5f5f5); }
.ref-item.active { background: var(--active-bg); border-left-color: var(--accent); }
.ref-name { flex: 1; font-size: 0.88rem; font-weight: 500; }
.ref-count { font-size: 0.75rem; color: var(--muted); margin-left: 4px; }
.ref-sub { padding-left: 26px; }
.ref-sub .ref-name { font-weight: 400; }
.ref-sub.active .ref-name { font-weight: 700; }
</style>
