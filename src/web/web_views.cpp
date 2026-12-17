#include "web/web_views.h"

#include <algorithm>
#include <cstdlib>
#include <set>
#include <unordered_set>

#include "systems/dragonbane/creation.h"
#include "game/sheet_edit.h"
#include "parsing/fts.h"
#include "parsing/i18n.h"

namespace gm {
namespace {

std::string tr(const ContentStore& shown, const std::string& english) { return i18n::tr(shown.language(), english); }

// A page of the Reference that lists a kind of cards: the system's categories (system.yaml, game/model.h referenceKinds()), by their file.
struct ContentType {
    std::string id;                                    // "spells": the page, its data file
    Kind kind;
    std::string label;                                 // "Spells", in English
};
std::vector<ContentType> contentTypes() {
    std::vector<ContentType> out;
    for (const KindDef& d : referenceKinds()) out.push_back({d.file, d.kind, d.title});
    return out;
}

// Dragonbane's tiny items (the gear that weighs nothing) are a page of their own, after Gear.
bool hasTinyItems(const ContentStore& cs) { return cs.ruleset() == "dragonbane" && kindActive(Kind::Gear); }

json fieldList(const std::vector<Field>& fields) {
    json out = json::array();
    for (const Field& f : fields) out.push_back({{"label", f.label}, {"value", f.value}});
    return out;
}

json tableJson(const DataTable& t) {
    json rows = json::array();
    for (const TableRow& r : t.rows) rows.push_back({{"roll", r.rollText}, {"cells", r.cells}});
    return {{"title", t.title}, {"dice", t.dice}, {"columns", t.columns}, {"rows", rows}};
}

// The name in a "{{table: Name}}" line, empty if the line is not one.
std::string tableMarkerName(const std::string& line) {
    const auto b = line.find_first_not_of(" \t\r");
    if (b == std::string::npos) return {};
    const auto e = line.find_last_not_of(" \t\r");
    const std::string t = line.substr(b, e - b + 1);
    if (!t.starts_with("{{table:") || !t.ends_with("}}")) return {};
    return trimmed(t.substr(8, t.size() - 10));
}

// The tables that go with some text: the ones it owns, plus every one a "{{table: Name}}" line names (any table, by its title).
json tablesShown(const ContentStore& cs, const std::vector<const DataTable*>& own, const std::vector<const std::string*>& texts) {
    std::vector<const DataTable*> all = own;
    for (const std::string* text : texts) {
        size_t pos = 0;
        while (pos <= text->size()) {
            size_t end = text->find('\n', pos);
            if (end == std::string::npos) end = text->size();
            const std::string name = tableMarkerName(text->substr(pos, end - pos));
            if (!name.empty())
                if (const DataTable* t = cs.tableByName(name)) all.push_back(t);
            pos = end + 1;
        }
    }
    json out = json::array();
    std::unordered_set<const DataTable*> seen;
    for (const DataTable* t : all)
        if (t && seen.insert(t).second) out.push_back(tableJson(*t));
    return out;
}

// The cards that go with some text: every one a "{{include: Ref}}" line names, with what the page needs to draw it (nothing inside a card
// is included again). "ref" is what the line says.
json includesShown(const ContentStore& cs, const std::vector<const std::string*>& texts) {
    json out = json::array();
    std::set<std::string> seen;
    for (const std::string* text : texts) {
        size_t pos = 0;
        while (pos <= text->size()) {
            size_t end = text->find('\n', pos);
            if (end == std::string::npos) end = text->size();
            const std::string ref = includeMarkerRef(text->substr(pos, end - pos));
            pos = end + 1;
            if (ref.empty() || !seen.insert(ref).second) continue;
            if (const Entry* c = cs.resolveCard(ref))
                out.push_back({{"ref", ref}, {"key", c->key}, {"kind", kindKey(c->kind)}, {"name", c->title}, {"subtitle", c->subtitle}, {"fields", fieldList(c->fields)}, {"body", c->body}, {"tables", tablesShown(cs, {}, {&c->body})}});
        }
    }
    return out;
}

// A content type of the index: what it is called, how many there are and the titles of the sections of its intro (a link may point at one).
json typeEntry(const ContentStore& cs, const ContentType& t) {
    json titles = json::array();                       // (and their English titles, which a link of a translated text may use)
    for (const auto& s : cs.introOf(t.kind).sections) titles.push_back(s.title);
    for (const auto& s : cs.introOf(t.kind).sections)
        if (!s.canon.empty() && s.canon != s.title) titles.push_back(s.canon);
    return {{"id", t.id}, {"kind", kindKey(t.kind)}, {"label", tr(cs, t.label)}, {"count", cs.count(t.kind)}, {"sections", titles}};
}

// A kind's intro (null when it has none): body, sections and the tables they place.
json introView(const ContentStore& cs, const Intro& intro, const std::string& key = std::string()) {
    if (intro.empty()) return nullptr;
    json sects = json::array();
    for (const auto& s : intro.sections) sects.push_back({{"title", s.title}, {"canon", s.canon}, {"body", s.body}});
    std::vector<const DataTable*> own;
    std::vector<const std::string*> texts{&intro.body};
    for (const DataTable& t : intro.tables) own.push_back(&t);
    for (const auto& s : intro.sections) texts.push_back(&s.body);
    return {{"key", key}, {"edited", cs.isEdited(key)}, {"body", intro.body}, {"sections", sects}, {"tables", tablesShown(cs, own, texts)}};
}

json ruleTables(const ContentStore& cs, const RuleNode& n);

// The text of a chapter's own root rule is that page's intro (null when the root has none).
json chapterIntro(const ContentStore& cs, const RuleNode& root) {
    if (root.body.empty() && root.sections.empty()) return nullptr;
    json sects = json::array();
    for (const auto& s : root.sections) sects.push_back({{"title", s.title}, {"body", s.body}});
    return {{"key", root.key}, {"edited", cs.isEdited(root.key)}, {"body", root.body}, {"sections", sects}, {"tables", ruleTables(cs, root)}};
}

json ruleTables(const ContentStore& cs, const RuleNode& n) {
    std::vector<const DataTable*> own;
    for (int id : cs.tablesOfRule(n.id)) own.push_back(cs.packTable(id));
    std::vector<const std::string*> texts{&n.body};
    for (const auto& s : n.sections) texts.push_back(&s.body);
    return tablesShown(cs, own, texts);
}

json ruleIncludes(const ContentStore& cs, const RuleNode& n) {
    std::vector<const std::string*> texts{&n.body};
    for (const auto& s : n.sections) texts.push_back(&s.body);
    return includesShown(cs, texts);
}

}  // namespace

// The page of the Reference that shows a kind ("spells", "gear"...; the creatures have theirs).
static std::string pageOfKind(Kind k) {
    if (k == Kind::Monster) return "creatures";
    if (const KindDef* d = kindDef(k); d && d->reference) return d->file;
    return {};
}

json linkTarget(const ContentStore& cs, const std::string& ref) {
    const SeeTarget t = cs.resolveLink(ref);
    switch (t.type) {
        case SeeTarget::Type::Category: return {{"type", "category"}, {"page", pageOfKind(t.kind)}};
        case SeeTarget::Type::Entry:
            if (t.kind == Kind::Monster) {
                if (const Monster* m = cs.monster(t.id)) return {{"type", "entry"}, {"page", "creatures"}, {"key", m->key}};
            } else if (const Entry* e = cs.entry(t.kind, t.id)) {
                return {{"type", "entry"}, {"page", pageOfKind(t.kind)}, {"key", e->key}};
            }
            break;
        case SeeTarget::Type::Rule:
            if (const RuleNode* r = cs.rule(t.id)) {
                const RuleNode* root = r;                           // the chapter is the rule at the top of its tree
                while (root->parent != 0)
                    if (const RuleNode* up = cs.rule(root->parent)) root = up;
                    else break;
                return {{"type", "rule"}, {"chapter", root->key.substr(root->key.rfind('/') + 1)}, {"key", r->key}};
            }
            break;
        case SeeTarget::Type::Section: return {{"type", "section"}, {"page", pageOfKind(t.kind)}, {"title", t.label}};
        case SeeTarget::Type::None: break;
    }
    return {{"type", "none"}};
}


// The name of the pack an entry or creature comes from: its key is "<pack>/<kind>/<id>" ("Dragonbane Core", "Frostmarch Tales").
static std::string packNameOf(const ContentStore& cs, const std::string& key) {
    const PackInfo* pk = cs.pack(key.substr(0, key.find('/')));
    return pk ? pk->name : std::string();
}

// Builds the JSON card shown to players. "pack" is where it comes from (the page shows it as a Source tag); "source" is the label of
// a homebrew source only.
json publicCard(const ContentStore& cs, const Entry& e) {
    const SourceInfo* src = cs.source(e.sourceId);
    std::vector<const DataTable*> own;
    for (const DataTable& t : e.tables) own.push_back(&t);
    return {{"key", e.key},
            {"tables", tablesShown(cs, own, {&e.body})},
            {"includes", includesShown(cs, {&e.body})},
            {"kind", kindKey(e.kind)},
            {"page", pageOfKind(e.kind)},                      // the page of the Reference it is on ("spells")
            {"name", e.title},
            {"subtitle", e.subtitle},
            {"slot", e.prop("slot")},                          // armor: "armor" or "helmet", where it is worn
            {"cost", e.prop("cost")},                          // weapons, armor, gear: the price in English ("10 silver"), to add up
            {"canon", e.canon},                                // its name in English
            {"fields", fieldList(e.fields)},
            {"body", e.body},
            {"source", src && src->homebrew ? src->label : std::string()},
            {"editedBy", e.editedBy},                          // the pack whose house rule replaced this card ("" if none)
            {"pack", packNameOf(cs, e.key)},
            {"homebrew", src && src->homebrew},
            {"added", cs.isAdded(e.key)},
            {"edited", cs.isEdited(e.key)},
            {"image", e.image.empty() ? json(nullptr) : json("/cards/" + e.key + "/image")},   // after the API prefix the page came in by
            {"props", e.props},                                // a generic card's data (a DC20 monster's numbers, a class's...)
            {"lists", e.lists}};
}

// --------------------------------------------------------------------------- Reference views (GM and players alike)

json contentSummary(const ContentStore& cs) {
    json types = json::array(), packs = json::array(), rules = json::array();
    const std::vector<ContentType> all = contentTypes();
    for (const ContentType& t : all) types.push_back(typeEntry(cs, t));
    if (hasTinyItems(cs)) {
        int tinyCount = 0;                              // the gear whose weight is "-": a category of its own, after Gear
        for (const Entry& e : cs.entries(Kind::Gear)) tinyCount += catalogWeight(e) == 0;
        types.push_back({{"id", "tiny"}, {"label", tr(cs, "Tiny items")}, {"count", tinyCount}, {"sections", json::array()}});
    }
    if (kindActive(Kind::Monster)) types.push_back({{"id", "creatures"}, {"label", tr(cs, kindTitle(Kind::Monster))}, {"count", static_cast<int>(cs.monsters().size())}});
    for (const PackInfo& p : cs.packs()) {
        int shown = 0;
        for (const ContentType& t : all) shown += p.counts[static_cast<int>(t.kind)];
        if (p.loaded && shown > 0) packs.push_back({{"id", p.id}, {"name", p.name}, {"version", p.version}, {"core", p.core}});
    }
    for (const ContentType& t : all) {                  // the categories whose intro is a page of the Rules of its own ("Magic")
        const KindDef* def = kindDef(t.kind);
        if (!def || def->intro.empty() || cs.introOf(t.kind).empty()) continue;
        rules.push_back({{"key", t.id}, {"title", tr(cs, def->intro)}, {"introOnly", true}});
    }
    for (const RuleNode& n : cs.rules()) {
        if (n.parent != 0 || n.prop("nav").empty()) continue;
        const std::string key = n.key.substr(n.key.find_last_of('/') + 1);
        rules.push_back({{"key", key}, {"title", n.title}});
    }
    return {{"types", types}, {"packs", packs}, {"rules", rules}, {"system", {{"id", cs.systemId()}, {"name", cs.systemName()}, {"ruleset", cs.ruleset()}}}};
}

bool contentList(const ContentStore& cs, const std::string& typeId, const std::string& query, json& out) {
    // "tiny" is not a card type of its own: it is the gear that weighs nothing (the picker for the tiny items)
    const bool weightless = typeId == "tiny" && hasTinyItems(cs);
    const std::vector<ContentType> all = contentTypes();
    const ContentType tiny{"tiny", Kind::Gear, "Tiny items"};
    const ContentType* type = weightless ? &tiny : nullptr;
    for (const ContentType& t : all)
        if (typeId == t.id) type = &t;
    if (!type) return false;
    json entries = json::array();
    const std::string q = trimmed(query);
    if (q.empty()) {
        for (const Entry& e : cs.entries(type->kind))
            if (!weightless || catalogWeight(e) == 0) entries.push_back(publicCard(cs, e));
    } else {
        for (const Hit& h : cs.search(q, 60, {type->kind}))
            if (const Entry* e = cs.entry(type->kind, h.id))
                if (!weightless || catalogWeight(*e) == 0) entries.push_back(publicCard(cs, *e));
    }
    out = {{"type", type->id}, {"label", tr(cs, type->label)}, {"entries", entries}, {"intro", introView(cs, cs.introOf(type->kind), "intro/" + std::string(kindKey(type->kind)))}};
    return true;
}

bool rulesChapter(const ContentStore& cs, const std::string& keyId, json& out) {
    const RuleNode* chapter = nullptr;
    for (const RuleNode& n : cs.rules()) {
        if (n.parent != 0 || n.prop("nav").empty()) continue;
        const std::string k = n.key.substr(n.key.find_last_of('/') + 1);
        if (k == keyId) { chapter = &n; break; }
    }
    if (!chapter) return false;
    std::unordered_set<int> inChapter;
    inChapter.insert(chapter->id);
    bool changed = true;
    while (changed) {
        changed = false;
        for (const RuleNode& n : cs.rules())
            if (!inChapter.count(n.id) && inChapter.count(n.parent))
                { inChapter.insert(n.id); changed = true; }
    }
    json rules = json::array();
    for (const RuleNode& n : cs.rules()) {
        if (!inChapter.count(n.id)) continue;
        if (n.id == chapter->id) continue;                 // its own text goes out as the page's intro
        json sects = json::array();
        for (const auto& s : n.sections) sects.push_back({{"title", s.title}, {"canon", s.canon}, {"body", s.body}});
        rules.push_back({{"key", n.key}, {"title", n.title}, {"canon", n.canon}, {"step", n.prop("step")}, {"tab", n.prop("tab")}, {"tool", n.prop("tool")},
                         {"body", n.body}, {"sections", sects}, {"tables", ruleTables(cs, n)}, {"includes", ruleIncludes(cs, n)}, {"parentId", n.parent}, {"homebrew", cs.source(n.sourceId) && cs.source(n.sourceId)->homebrew},
                         {"added", cs.isAdded(n.key)}, {"edited", cs.isEdited(n.key)}});
    }
    out = {{"key", keyId}, {"rootKey", chapter->key}, {"added", cs.isAdded(chapter->key)}, {"title", chapter->title}, {"layout", chapter->prop("layout")}, {"intro", chapterIntro(cs, *chapter)}, {"rules", rules}};
    return true;
}

json npcLists(const ContentStore& cs) {
    json lists = json::array();
    for (const NpcList& l : cs.npcLists()) lists.push_back({{"key", l.key}, {"dice", l.dice}, {"values", l.values}});
    return {{"lists", lists}};
}

static std::string lowerAscii(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

json monsterDetail(const ContentStore& cs, const Monster& m, const std::string& prefix) {
    const json image = m.image.empty() ? json(nullptr) : json(prefix + "/creatures/" + m.key + "/image");
    json blocks = json::array();
    for (const StatBlock& b : m.blocks) {
        json fields = json::array();
        for (const Field& f : b.fields) fields.push_back({{"label", f.label}, {"value", f.value}});
        blocks.push_back({{"variant", b.variant}, {"fields", fields}});
    }
    json attacks = json::array();
    for (const Attack& a : m.attacks)
        attacks.push_back({{"rollMin", a.rollMin}, {"rollMax", a.rollMax}, {"rollText", a.rollText},
                           {"name", a.name}, {"text", a.text}});
    json abilities = json::array();
    for (const NamedText& a : m.abilities)
        abilities.push_back({{"name", a.name}, {"kind", a.kind}, {"text", a.text}});
    json tables = json::array();
    for (const TableRef& t : m.tables) tables.push_back({{"id", t.id}, {"title", t.title}});
    return {{"id", m.id}, {"key", m.key}, {"name", m.name}, {"kind", m.kind},
            {"category", m.category}, {"description", m.description}, {"quote", m.quote},
            {"randomEncounter", m.randomEncounter}, {"adventureSeed", m.adventureSeed},
            {"statsRef", m.statsRef}, {"pack", packNameOf(cs, m.key)}, {"image", image}, {"blocks", blocks}, {"attacks", attacks},
            {"abilities", abilities}, {"tables", tables}, {"homebrew", cs.source(m.sourceId) && cs.source(m.sourceId)->homebrew},
            {"added", cs.isAdded(m.key)}, {"edited", cs.isEdited(m.key)}};
}

json monsterList(const ContentStore& cs, const std::string& query) {
    const std::string q = lowerAscii(trimmed(query));
    json list = json::array();
    for (const Monster& m : cs.monsters()) {
        if (!q.empty() && lowerAscii(m.name).find(q) == std::string::npos) continue;
        std::string sub = m.category;
        if (m.kind == "npc") sub = sub.empty() ? tr(cs, "NPC") : tr(cs, "NPC") + " · " + sub;
        else if (m.kind == "animal") sub = tr(cs, "Animal");
        const std::string tag = m.kind == "npc" || m.kind == "animal" ? m.kind : "monster";   // Monster: everything that is not an NPC or an animal
        list.push_back({{"id", m.id}, {"key", m.key}, {"name", m.name}, {"sub", sub}, {"kind", tag}, {"homebrew", cs.source(m.sourceId) && cs.source(m.sourceId)->homebrew}});
    }
    // Sort by name
    std::sort(list.begin(), list.end(), [](const json& a, const json& b) {
        return lowerAscii(a["name"].get<std::string>()) < lowerAscii(b["name"].get<std::string>());
    });
    return {{"creatures", list}, {"intro", introView(cs, cs.introOf(Kind::Monster), "intro/" + std::string(kindKey(Kind::Monster)))}};
}

}  // namespace gm
