#include "web/web_changes.h"

#include <SDL3/SDL.h>

#include "parsing/fsutil.h"
#include "parsing/fts.h"
#include "parsing/jsonutil.h"
#include "parsing/systems.h"

namespace gm {

namespace {

constexpr const char* kItemKeys[] = {"title", "subtitle", "fields", "body", "sections", "tables", "props", "lists"};

json fieldsJson(const std::vector<Field>& fields) {
    json out = json::array();
    for (const Field& f : fields) out.push_back({{"label", f.label}, {"value", f.value}});
    return out;
}

json tableOf(const DataTable& t) {
    json rows = json::array();
    for (const TableRow& r : t.rows) rows.push_back({{"roll", r.rollText}, {"cells", r.cells}});
    return {{"title", t.title}, {"dice", t.dice}, {"columns", t.columns}, {"rows", rows}};
}

template <class Sections>
json sectionsJson(const Sections& sections) {
    json out = json::array();
    for (const auto& s : sections) out.push_back({{"title", s.title}, {"body", s.body}});
    return out;
}

json blankItem(const std::string& key, const char* what) {
    return {{"key", key}, {"what", what}, {"title", ""}, {"subtitle", ""}, {"fields", json::array()}, {"body", ""},
            {"sections", json::array()}, {"tables", json::array()}, {"props", json::object()}, {"lists", json::object()}};
}

struct Changes {
    std::string dir;
    json removed = json::object(), changed = json::object(), added = json::array();

    explicit Changes(const std::string& prefsDir) : dir(customPackDir(prefsDir)) {
        const auto root = jsonLoad(dir + "/changes.yaml");
        if (!root || !root->is_object()) return;
        if (const json* r = jsonFind(*root, "removed"); r && r->is_object()) removed = *r;
        if (const json* c = jsonFind(*root, "changed"); c && c->is_object()) changed = *c;
        if (const json* a = jsonFind(*root, "added"); a && a->is_array()) added = *a;
    }

    json* addedItem(const std::string& key) {
        for (json& item : added)
            if (jsonStr(item, "key") == key) return &item;
        return nullptr;
    }

    bool write(const std::string& prefsDir) const {
        SDL_CreateDirectory((fs::withoutTrailingSlash(prefsDir) + "/packs").c_str());
        SDL_CreateDirectory(dir.c_str());
        if (!fs::isFile(dir + "/manifest.yaml")) {
            const json manifest = {{"format", 1}, {"id", dir.substr(dir.find_last_of('/') + 1)}, {"name", homebrewPackName(prefsDir)}, {"version", "1"},
                                   {"description", "Made on the GM page."}, {"system", activeSystem()}};
            if (!fs::writeFile(dir + "/manifest.yaml", manifest.dump(2))) return false;
        }
        return fs::writeFile(dir + "/changes.yaml", json({{"format", 1}, {"removed", removed}, {"changed", changed}, {"added", added}}).dump(2));
    }
};

HomebrewResult failed(int status, const std::string& why) {
    HomebrewResult r;
    r.status = status;
    r.error = why;
    return r;
}

HomebrewResult written(const Changes& c, const std::string& prefsDir, const std::string& key, int status = 200) {
    if (!c.write(prefsDir)) return failed(500, "Could not save the change.");
    HomebrewResult r;
    r.status = status;
    r.body = {{"key", key}};
    return r;
}

// Only the parts of an item, each of the right type; false (and why) when it is not one.
bool itemFrom(const json& body, json& out, std::string& error) {
    if (!body.is_object()) {
        error = "Send the item as JSON.";
        return false;
    }
    for (const char* name : kItemKeys) {
        const json* v = jsonFind(body, name);
        if (!v) continue;
        const std::string n = name;
        const bool text = n == "title" || n == "subtitle" || n == "body";
        const bool map = n == "props" || n == "lists";
        if (text ? !v->is_string() : map ? !v->is_object() : !v->is_array()) {
            error = "\"" + n + "\" is not right.";
            return false;
        }
        out[n] = *v;
    }
    if (out.contains("title") && trimmed(jsonStr(out, "title")).empty()) {
        error = "It needs a name.";
        return false;
    }
    return true;
}

bool exists(const ContentStore& cs, const std::string& key) { return !changeItem(cs, key).is_null(); }

}  // namespace

json changeItem(const ContentStore& cs, const std::string& key) {
    json item;
    Kind k{};
    const size_t a = key.find('/'), b = a == std::string::npos ? a : key.find('/', a + 1);
    if (key.starts_with("intro/")) {
        if (!kindFromKey(key.substr(6), k) || cs.introOf(k).empty()) return nullptr;
        const Intro& in = cs.introOf(k);
        item = blankItem(key, "intro");
        item["body"] = in.body;
        item["sections"] = sectionsJson(in.sections);
        for (const DataTable& t : in.tables) item["tables"].push_back(tableOf(t));
    } else if (const int rule = cs.ruleByKey(key)) {
        const RuleNode& n = *cs.rule(rule);
        item = blankItem(key, "rule");
        item["title"] = n.title;
        item["body"] = n.body;
        item["sections"] = sectionsJson(n.sections);
        for (int id : cs.tablesOfRule(n.id))
            if (const DataTable* t = cs.packTable(id)) item["tables"].push_back(tableOf(*t));
    } else {
        if (b == std::string::npos || !kindFromKey(key.substr(a + 1, b - a - 1), k)) return nullptr;
        const int id = cs.idByKey(k, key);
        if (!id) return nullptr;
        if (k == Kind::Monster) {
            const Monster& m = *cs.monster(id);
            item = blankItem(key, "creature");
            item["title"] = m.name;
            item["subtitle"] = m.category;
            item["body"] = m.description;
            if (!m.blocks.empty()) item["fields"] = fieldsJson(m.blocks.front().fields);
            for (const NamedText& ab : m.abilities) item["sections"].push_back({{"title", ab.name}, {"body", ab.text}});
            if (!m.attacks.empty()) {
                json rows = json::array();
                for (const Attack& at : m.attacks) rows.push_back({{"roll", at.rollText}, {"cells", {at.name, at.text}}});
                item["tables"].push_back({{"title", "Attacks"}, {"dice", m.attackDice}, {"columns", {"Attack", "Effect"}}, {"rows", rows}});
            }
        } else {
            const Entry& e = *cs.entry(k, id);
            item = blankItem(key, "card");
            item["title"] = e.title;
            item["subtitle"] = e.subtitle;
            item["fields"] = fieldsJson(e.fields);
            item["body"] = e.body;
            for (const DataTable& t : e.tables) item["tables"].push_back(tableOf(t));
            for (const auto& [name, value] : e.props) item["props"][name] = value;
            for (const auto& [name, values] : e.lists) item["lists"][name] = values;
        }
    }
    item["added"] = cs.isAdded(key);
    item["edited"] = cs.isEdited(key);
    return item;
}

json changeList(const ContentStore& cs) {
    json list = json::array();
    for (const auto& [key, title] : cs.removed()) list.push_back({{"key", key}, {"title", title}});
    return {{"removed", list}};
}

HomebrewResult saveChange(const std::string& prefsDir, const ContentStore& cs, const std::string& key, const json& body) {
    if (!exists(cs, key)) return failed(404, "There is no such item.");
    json item = json::object();
    std::string error;
    if (!itemFrom(body, item, error)) return failed(400, error);
    Changes c(prefsDir);
    if (json* mine = c.addedItem(key)) {
        for (const auto& [name, value] : item.items()) (*mine)[name] = value;
    } else {
        json& was = c.changed[key];
        if (!was.is_object()) was = json::object();
        for (const auto& [name, value] : item.items()) was[name] = value;
    }
    return written(c, prefsDir, key);
}

HomebrewResult addItem(const std::string& prefsDir, const ContentStore& cs, const json& body) {
    json item = json::object();
    std::string error;
    if (!itemFrom(body, item, error)) return failed(400, error);
    const std::string title = trimmed(jsonStr(item, "title"));
    if (title.empty()) return failed(400, "It needs a name.");
    const std::string what = jsonStr(body, "kind");
    Kind k{};
    if (what != "rule" && !kindFromKey(what, k)) return failed(400, "There is nothing to make of that kind.");
    const std::string parent = jsonStr(body, "parent");
    if (what == "rule" && !parent.empty() && !cs.ruleByKey(parent)) return failed(404, "The page it goes on is gone.");

    Changes c(prefsDir);
    const std::string pack = c.dir.substr(c.dir.find_last_of('/') + 1);
    std::string slug = slugOf(title);
    if (slug.empty()) slug = "item";
    // a category's name is its page's, so it must not be a page there already is
    const auto pageTaken = [&](const std::string& s) {
        Kind other{};
        if (kindFromFile(s, other)) return true;
        for (const RuleNode& n : cs.rules())
            if (n.parent == 0 && n.key.substr(n.key.find_last_of('/') + 1) == s) return true;
        return false;
    };
    const bool category = what == "rule" && parent.empty();
    std::string key = pack + "/" + what + "/" + slug;
    for (int i = 2; exists(cs, key) || c.addedItem(key) || c.removed.contains(key) || (category && pageTaken(key.substr(key.find_last_of('/') + 1))); ++i)
        key = pack + "/" + what + "/" + slug + "-" + std::to_string(i);
    item["key"] = key;
    if (!parent.empty()) item["parent"] = parent;
    if (const std::string tab = jsonStr(body, "tab"); !tab.empty()) item["tab"] = tab;
    c.added.push_back(item);
    return written(c, prefsDir, key, 201);
}

HomebrewResult removeItem(const std::string& prefsDir, const ContentStore& cs, const std::string& key) {
    const json item = changeItem(cs, key);
    if (item.is_null()) return failed(404, "There is no such item.");
    Changes c(prefsDir);
    bool mine = false;
    for (auto it = c.added.begin(); it != c.added.end(); ++it)
        if (jsonStr(*it, "key") == key) {                   // the GM's own: it goes for good
            c.added.erase(it);
            mine = true;
            break;
        }
    c.changed.erase(key);
    if (!mine) {
        std::string title = jsonStr(item, "title");
        if (title.empty()) title = key.substr(key.find_last_of('/') + 1);
        c.removed[key] = title;
    }
    return written(c, prefsDir, key);
}

HomebrewResult restoreItem(const std::string& prefsDir, const std::string& key) {
    Changes c(prefsDir);
    if (!c.removed.contains(key) && !c.changed.contains(key)) return failed(404, "There is nothing to restore.");
    c.removed.erase(key);
    c.changed.erase(key);
    return written(c, prefsDir, key);
}

}  // namespace gm
