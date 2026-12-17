// The GM's changes to the Rules (changes.yaml of a pack; written by the GM page, web/web_changes.h): what was added, edited and removed,
// laid over what the packs loaded. Core's files are never touched, so taking a change back is deleting it from this file.
//
//   {"removed": {"<key>": "<title>"}, "changed": {"<key>": item}, "added": [item]}
//   item: {key, title, subtitle, fields: [{label, value}], body, sections: [{title, body}], tables: [{title, dice, columns, rows: [{roll, cells}]}],
//          props: {name: text}, lists: {name: [text]}, parent (a rule's key), tab (a rule's)}
// Keys: a card's or a creature's ("<pack>/<kind>/<id>"), a rule's ("<pack>/rule/<id>"), a page's intro ("intro/<kind>").
#include <algorithm>

#include "parsing/content.h"
#include "parsing/fsutil.h"
#include "parsing/jsonutil.h"
#include "parsing/yamlutil.h"

namespace gm {

namespace {

std::string last(const std::string& key) { return key.substr(key.find_last_of('/') + 1); }

bool kindOfKey(const std::string& key, Kind& k) {
    const size_t a = key.find('/'), b = a == std::string::npos ? a : key.find('/', a + 1);
    return b != std::string::npos && kindFromKey(key.substr(a + 1, b - a - 1), k);
}

std::vector<Field> fieldsFrom(const json& list) {
    std::vector<Field> out;
    if (list.is_array())
        for (const json& f : list)
            if (f.is_object() && !jsonStr(f, "label").empty()) out.push_back({jsonStr(f, "label"), jsonStr(f, "value")});
    return out;
}

std::vector<RuleNode::Section> sectionsFrom(const json& list) {
    std::vector<RuleNode::Section> out;
    if (list.is_array())
        for (const json& s : list)
            if (s.is_object()) out.push_back({jsonStr(s, "title"), jsonStr(s, "body"), jsonStr(s, "title")});
    return out;
}

void tableFrom(const json& o, DataTable& t) {
    t.title = t.canon = jsonStr(o, "title");
    t.dice = jsonStr(o, "dice");
    t.columns.clear();
    t.rows.clear();
    if (const json* c = jsonFind(o, "columns"); c && c->is_array())
        for (const json& v : *c) t.columns.push_back(jsonText(v));
    const json* rows = jsonFind(o, "rows");
    if (!rows || !rows->is_array()) return;
    int index = 0;
    for (const json& r : *rows) {
        ++index;
        TableRow row;
        row.rollText = jsonStr(r, "roll");
        if (const json* cells = jsonFind(r, "cells"); cells && cells->is_array())
            for (const json& v : *cells) row.cells.push_back(jsonText(v));
        if (!t.dice.empty()) {                                  // what the die has to show for this row: "3", "4-6"
            const size_t dash = row.rollText.find_first_of("-–");
            row.rollMin = std::atoi(row.rollText.c_str());
            row.rollMax = dash == std::string::npos ? row.rollMin : std::atoi(row.rollText.c_str() + row.rollText.find_first_of("0123456789", dash));
            if (row.rollMin <= 0) row.rollMin = row.rollMax = index;
        }
        t.rows.push_back(std::move(row));
    }
}

void applyToCard(const json& item, Entry& e) {
    if (item.contains("title")) {
        const std::string title = jsonStr(item, "title");
        if (title != e.title) e.title = e.canon = title;
    }
    if (item.contains("subtitle")) e.subtitle = jsonStr(item, "subtitle");
    if (item.contains("fields")) e.fields = fieldsFrom(item["fields"]);
    if (item.contains("body")) e.body = jsonStr(item, "body");
    if (const json* t = jsonFind(item, "tables"); t && t->is_array()) {
        e.tables.clear();
        int index = 0;
        for (const json& o : *t) {
            DataTable table;
            table.key = e.key + "#" + std::to_string(++index);
            table.sourceId = e.sourceId;
            table.browse = false;
            tableFrom(o, table);
            e.tables.push_back(std::move(table));
        }
    }
    if (const json* p = jsonFind(item, "props"); p && p->is_object()) {
        e.props.clear();
        for (const auto& [name, value] : p->items()) e.props[name] = jsonText(value);
    }
    if (const json* l = jsonFind(item, "lists"); l && l->is_object()) {
        e.lists.clear();
        for (const auto& [name, values] : l->items()) {
            if (!values.is_array()) continue;
            for (const json& v : values) e.lists[name].push_back(jsonText(v));
        }
    }
}

// A creature of the books (name, category, description; its first stat block's fields; its abilities as sections; its attacks as a table).
void applyToCreature(const json& item, Monster& m) {
    if (item.contains("title")) {
        const std::string title = jsonStr(item, "title");
        if (title != m.name) m.name = m.canon = title;
    }
    if (item.contains("subtitle")) m.category = jsonStr(item, "subtitle");
    if (item.contains("body")) m.description = jsonStr(item, "body");
    if (item.contains("fields")) {
        if (m.blocks.empty()) m.blocks.emplace_back();
        m.blocks.front().fields = fieldsFrom(item["fields"]);
    }
    if (const json* s = jsonFind(item, "sections"); s && s->is_array()) {
        std::vector<NamedText> abilities;
        for (const json& o : *s) {
            NamedText a;
            a.name = jsonStr(o, "title");
            a.text = jsonStr(o, "body");
            for (const NamedText& old : m.abilities)
                if (old.name == a.name) a.kind = old.kind;
            abilities.push_back(std::move(a));
        }
        m.abilities = std::move(abilities);
    }
    if (const json* t = jsonFind(item, "tables"); t && t->is_array()) {
        m.attacks.clear();
        if (!t->empty()) {
            DataTable table;
            table.dice = "D";                                    // (only to have the rolls read)
            tableFrom(t->front(), table);
            table.dice = "D";
            for (const TableRow& r : table.rows) {
                Attack a;
                a.rollText = r.rollText;
                a.rollMin = r.rollMin;
                a.rollMax = r.rollMax;
                a.name = r.cells.size() > 0 ? r.cells[0] : std::string();
                a.text = r.cells.size() > 1 ? r.cells[1] : std::string();
                m.attacks.push_back(std::move(a));
            }
        }
    }
}

}  // namespace

// The source of what the GM adds with a pack: the pack's first one, made if it has none.
int ContentStore::homebrewSource(PackInfo& pk) {
    for (int id : pk.sourceIds)
        if (const SourceInfo* s = source(id); s && s->homebrew) return id;
    SourceInfo s;
    s.id = static_cast<int>(sources_.size()) + 1;
    s.key = "homebrew";
    s.packId = pk.id;
    s.title = pk.name;
    s.label = "Homebrew · " + pk.name;
    s.homebrew = true;
    sources_.push_back(s);
    pk.sourceIds.push_back(s.id);
    return s.id;
}

// Before anything refers to what was loaded by number: what was added goes in, what was removed goes out.
void ContentStore::addAndRemove() {
    for (PackInfo& pk : packs_) {
        if (!pk.loaded) continue;
        const std::string path = pk.dir + "/changes.yaml";
        if (!fs::isFile(path)) continue;
        const auto root = jsonLoad(path);
        if (!root || !root->is_object()) {
            pk.warnings.push_back("changes.yaml: could not be read");
            continue;
        }
        if (const json* r = jsonFind(*root, "removed"); r && r->is_object())
            for (const auto& [key, title] : r->items()) removed_[key] = jsonText(title);
        if (const json* c = jsonFind(*root, "changed"); c && c->is_object())
            for (const auto& [key, item] : c->items())
                if (item.is_object()) changed_[key] = item;
        const json* added = jsonFind(*root, "added");
        if (!added || !added->is_array()) continue;
        const int src = homebrewSource(pk);
        for (const json& item : *added) {
            const std::string key = item.is_object() ? jsonStr(item, "key") : std::string();
            Kind k{};
            if (key.find("/rule/") != std::string::npos) {
                if (ruleByKey_.count(key)) continue;
                RuleNode n;
                n.key = key;
                n.title = n.canon = jsonStr(item, "title");
                n.body = jsonStr(item, "body");
                n.sections = sectionsFrom(item.value("sections", json::array()));
                n.sourceId = src;
                const auto parent = ruleByKey_.find(jsonStr(item, "parent"));
                if (parent != ruleByKey_.end()) n.parent = parent->second;
                else if (jsonStr(item, "parent").empty()) n.props["nav"] = "Reference";        // a new category of its own
                else continue;                                                                 // what it was under is gone
                n.level = n.parent ? rules_[static_cast<size_t>(n.parent) - 1].level + 1 : 1;
                if (const std::string tab = jsonStr(item, "tab"); !tab.empty()) n.props["tab"] = tab;
                n.id = static_cast<int>(rules_.size()) + 1;
                ruleByKey_[n.key] = n.id;
                const int id = n.id;
                rules_.push_back(std::move(n));
                if (const json* tables = jsonFind(item, "tables"); tables && tables->is_array())
                    for (const json& o : *tables) {
                        DataTable t;
                        t.id = kPackTableBase + static_cast<int>(tables_.size()) + 1;
                        t.key = key + "#" + std::to_string(t.id);
                        t.sourceId = src;
                        t.rule = id;
                        tableFrom(o, t);
                        tables_.push_back(std::move(t));
                    }
            } else if (kindOfKey(key, k)) {
                if (byKey_[static_cast<int>(k)].count(key)) continue;
                if (k == Kind::Monster) {
                    Monster m;
                    m.id = static_cast<int>(monsters_.size()) + 1;
                    m.key = key;
                    m.kind = "monster";
                    m.sourceId = src;
                    applyToCreature(item, m);
                    byKey_[static_cast<int>(k)][key] = m.id;
                    monsters_.push_back(std::move(m));
                } else {
                    Entry e;
                    e.kind = k;
                    e.id = static_cast<int>(entries_[static_cast<int>(k)].size()) + 1;
                    e.key = key;
                    e.sourceId = src;
                    applyToCard(item, e);
                    byKey_[static_cast<int>(k)][key] = e.id;
                    entries_[static_cast<int>(k)].push_back(std::move(e));
                    ++pk.counts[static_cast<int>(k)];
                }
            } else {
                continue;
            }
            added_.insert(key);
        }
    }
    if (removed_.empty()) return;

    // cards and creatures: taken out and numbered again
    const auto prune = [&](auto& list, Kind k) {
        const auto gone = [&](const auto& x) { return removed_.count(x.key) > 0; };
        if (std::none_of(list.begin(), list.end(), gone)) return;
        std::erase_if(list, gone);
        auto& byKey = byKey_[static_cast<int>(k)];
        byKey.clear();
        for (size_t i = 0; i < list.size(); ++i) {
            list[i].id = static_cast<int>(i) + 1;
            byKey[list[i].key] = list[i].id;
        }
    };
    for (int k = 0; k < kKindCount; ++k) {
        prune(entries_[k], static_cast<Kind>(k));
        if (removed_.count("intro/" + std::string(kindKey(static_cast<Kind>(k))))) intros_[k] = Intro();
    }
    prune(monsters_, Kind::Monster);

    // rules: a removed one takes what hangs from it (parents come before their children)
    std::vector<int> now(rules_.size() + 1, 0);                  // old id -> new id, 0: removed
    std::vector<RuleNode> kept;
    for (RuleNode& n : rules_) {
        if (removed_.count(n.key) || (n.parent && !now[static_cast<size_t>(n.parent)])) continue;
        const int old = n.id;
        n.id = static_cast<int>(kept.size()) + 1;
        if (n.parent) n.parent = now[static_cast<size_t>(n.parent)];
        now[static_cast<size_t>(old)] = n.id;
        kept.push_back(std::move(n));
    }
    if (kept.size() != now.size() - 1) {
        for (DataTable& t : tables_) {
            if (!t.rule) continue;
            t.rule = now[static_cast<size_t>(t.rule)];
            if (!t.rule) t.browse = false;                       // gone with its rule: not listed anywhere else
        }
        if (actionsChapter_) actionsChapter_ = now[static_cast<size_t>(actionsChapter_)];
        ruleByKey_.clear();
        for (const RuleNode& n : kept) ruleByKey_[n.key] = n.id;
    }
    rules_ = std::move(kept);
}

// Once the links are resolved (so that what was edited is what was shown): the edits.
void ContentStore::applyEdits() {
    for (const auto& [key, item] : changed_) {
        Kind k{};
        if (key.starts_with("intro/")) {
            const std::string what = key.substr(6);
            for (int i = 0; i < kKindCount; ++i) {
                Intro& in = intros_[i];
                if (what != kindKey(static_cast<Kind>(i)) || in.empty()) continue;
                if (item.contains("body")) in.body = jsonStr(item, "body");
                if (item.contains("sections")) in.sections = sectionsFrom(item["sections"]);
                if (const json* t = jsonFind(item, "tables"); t && t->is_array()) {
                    const int src = in.tables.empty() ? 0 : in.tables.front().sourceId;
                    in.tables.clear();
                    for (const json& o : *t) {
                        DataTable table;
                        table.key = key + "#" + std::to_string(in.tables.size() + 1);
                        table.sourceId = src;
                        table.browse = false;
                        tableFrom(o, table);
                        in.tables.push_back(std::move(table));
                    }
                }
            }
        } else if (const auto rule = ruleByKey_.find(key); rule != ruleByKey_.end()) {
            RuleNode& n = rules_[static_cast<size_t>(rule->second) - 1];
            if (item.contains("title") && jsonStr(item, "title") != n.title) n.title = n.canon = jsonStr(item, "title");
            if (item.contains("body")) n.body = jsonStr(item, "body");
            if (item.contains("sections")) n.sections = sectionsFrom(item["sections"]);
            if (const json* t = jsonFind(item, "tables"); t && t->is_array() && !added_.count(key)) {
                std::vector<int>& own = tablesOfRule_[n.id];     // its tables, in order: written over, the rest dropped or added
                size_t i = 0;
                for (const json& o : *t) {
                    if (i == own.size()) {
                        DataTable table;
                        table.id = kPackTableBase + static_cast<int>(tables_.size()) + 1;
                        table.key = key + "#" + std::to_string(table.id);
                        table.sourceId = n.sourceId;
                        table.rule = n.id;
                        own.push_back(table.id);
                        tables_.push_back(std::move(table));
                    }
                    tableFrom(o, tables_[static_cast<size_t>(own[i++] - kPackTableBase) - 1]);
                }
                for (size_t x = i; x < own.size(); ++x) {
                    DataTable& gone = tables_[static_cast<size_t>(own[x] - kPackTableBase) - 1];
                    gone.rule = 0;
                    gone.browse = false;
                    gone.title.clear();
                    gone.canon.clear();
                }
                own.resize(i);
            }
            n.editedBy = "GM";
        } else if (kindOfKey(key, k)) {
            const int id = idByKey(k, key);
            if (!id) continue;
            if (k == Kind::Monster) applyToCreature(item, monsters_[static_cast<size_t>(id) - 1]);
            else applyToCard(item, entries_[static_cast<int>(k)][static_cast<size_t>(id) - 1]);
        }
    }
}

}  // namespace gm
