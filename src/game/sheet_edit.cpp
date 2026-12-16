#include "game/sheet_edit.h"

#include <algorithm>
#include <map>
#include <set>

#include "parsing/fsutil.h"
#include "parsing/fts.h"
#include "parsing/systems.h"

namespace gm::sheet {
namespace {

const std::set<std::string, std::less<>> kMeta = {"format", "id", "revision", "created_at", "updated_at"};

bool isText(const json& v, size_t max) { return v.is_string() && v.get_ref<const std::string&>().size() <= max; }

// The problem with a value of a key every sheet has, or "" if it is fine; a key that is not the core's goes to the ruleset.
std::string validate(const std::string& key, const json& v, const Ruleset& rules) {
    static const std::map<std::string, size_t, std::less<>> texts = {{"name", 80}, {"nickname", 80}, {"appearance", 1500}, {"notes", 8000}};
    if (const auto t = texts.find(key); t != texts.end()) return isText(v, t->second) ? "" : key + " must be text of at most " + std::to_string(t->second) + " letters";
    if (key == "locked") return v.is_boolean() ? "" : "locked must be true or false";                  // (only the GM's own path gets this far)
    if (key == "reviews") {
        if (!v.is_object()) return "reviews must be an object";
        for (auto it = v.begin(); it != v.end(); ++it)
            if (!it.value().is_null() && (!it.value().is_object() || !isText(it.value().value("status", json(nullptr)), 20) || !isText(it.value().value("value", json(nullptr)), 40))) return "a ruling is malformed";
        return {};
    }
    if (isCoreKey(key)) return "unknown field " + key;                 // the bookkeeping (id, system, dates...) is never sent
    return rules.validate(key, v);
}

bool mergedObject(std::string_view key, const Ruleset* rules) { return key == "reviews" || (rules && rules->mergedObject(key)); }

std::string text(const json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_null()) return "none";
    if (v.is_object() && v.contains("name")) return v["name"].get<std::string>();
    return v.dump();
}

void joinInto(std::string& out, const std::string& part) {
    if (part.empty()) return;
    out += out.empty() ? part : "; " + part;
}

// A change of a key in words: the ruleset's, else "<label> <before> → <after>" ("notes edited" for long texts).
std::string describeKey(const std::string& key, const json& before, const json& after, const Ruleset* rules) {
    if (rules && !isCoreKey(key))
        if (std::string said = rules->describe(key, before, after); !said.empty()) return said;
    if (after.is_string() && after.get_ref<const std::string&>().size() > 30) return key + " edited";
    return key + " " + text(before) + " → " + text(after);
}

}  // namespace

// ------------------------------------------------------------------------------------------------- sets

const Ruleset* rulesFor(const json& doc) { return rulesetForSystem(doc.is_object() ? trimmed(jsonStr(doc, "system")) : std::string()); }

bool playerMayEdit(std::string_view key, const Ruleset* rules) {
    if (corePlayerKey(key)) return true;
    if (isCoreKey(key)) return false;
    if (!rules) rules = rulesetForSystem(kDefaultSystem);
    return rules && rules->playerMayEdit(key);
}

Applied applySet(json& doc, const json& changes, bool asPlayer) {
    Applied result;
    if (!changes.is_object()) return {false, "the changes must be an object", {}};
    const Ruleset* rules = rulesFor(doc);
    if (!rules) return {false, "this program has no rules for the game system of this sheet (" + jsonStr(doc, "system") + ")", {}};
    json set = changes;
    rules->migrate(set);                            // a page that still writes an older shape is understood
    for (auto it = set.begin(); it != set.end(); ++it) {
        if (asPlayer && !playerMayEdit(it.key(), rules)) return {false, "you cannot change " + it.key(), {}};
        if (const std::string problem = validate(it.key(), it.value(), *rules); !problem.empty()) return {false, problem, {}};
    }
    for (auto it = set.begin(); it != set.end(); ++it) {
        const json before = doc.contains(it.key()) ? doc[it.key()] : json(nullptr);
        json one = json::object();
        one[it.key()] = it.value();
        merge(doc, one);
        if (doc[it.key()] != before) result.keys.push_back(it.key());
    }
    return result;
}

void merge(json& doc, const json& set) {
    const Ruleset* rules = rulesFor(doc);
    for (auto it = set.begin(); it != set.end(); ++it) {
        if (mergedObject(it.key(), rules) && it.value().is_object()) {
            if (!doc.contains(it.key()) || !doc[it.key()].is_object()) doc[it.key()] = json::object();
            for (auto sub = it.value().begin(); sub != it.value().end(); ++sub) {
                if (sub.value().is_null()) doc[it.key()].erase(sub.key());
                else doc[it.key()][sub.key()] = sub.value();
            }
            if (it.key() == "reviews" && doc[it.key()].empty()) doc.erase(it.key());
        } else {
            doc[it.key()] = it.value();
        }
    }
}

json diff(const json& before, const json& after) {
    const Ruleset* rules = rulesFor(after.is_object() && after.contains("system") ? after : before);
    json set = json::object();
    std::set<std::string> keys;
    for (const json* d : {&before, &after})
        for (auto it = d->begin(); it != d->end(); ++it)
            if (!kMeta.contains(it.key())) keys.insert(it.key());
    for (const std::string& key : keys) {
        const json* b = before.contains(key) ? &before[key] : nullptr;
        const json* a = after.contains(key) ? &after[key] : nullptr;
        if (b && a && *b == *a) continue;
        if (mergedObject(key, rules) && (!b || b->is_object()) && (!a || a->is_object())) {
            json sub = json::object();
            std::set<std::string> subKeys;
            for (const json* o : {b, a})
                if (o)
                    for (auto it = o->begin(); it != o->end(); ++it) subKeys.insert(it.key());
            for (const std::string& k : subKeys) {
                const bool inB = b && b->contains(k), inA = a && a->contains(k);
                if (inB && inA && (*b)[k] == (*a)[k]) continue;
                sub[k] = inA ? (*a)[k] : json(nullptr);
            }
            if (!sub.empty()) set[key] = sub;
        } else if (a) {
            set[key] = *a;
        } else {
            set[key] = json(nullptr);
        }
    }
    return set;
}

std::string describe(const json& before, const json& after, const Ruleset* rules) {
    std::string out;
    if (!after.is_object()) return out;
    if (!rules) rules = rulesetForSystem(kDefaultSystem);
    for (auto it = after.begin(); it != after.end(); ++it) {
        const json was = before.is_object() && before.contains(it.key()) ? before[it.key()] : json(nullptr);
        joinInto(out, describeKey(it.key(), was, it.value(), rules));
    }
    return out;
}

// ------------------------------------------------------------------------------------------------ rules

std::vector<Issue> rulesIssues(const json& doc, const AttributeName& attributeName) {
    const Ruleset* rules = rulesFor(doc);
    return rules ? rules->issues(doc, attributeName) : std::vector<Issue>{};
}

std::vector<OpenIssue> openIssues(const json& doc, const AttributeName& attributeName) {
    std::vector<OpenIssue> out;
    const json* reviews = jsonFind(doc, "reviews");
    for (const Issue& issue : rulesIssues(doc, attributeName)) {
        const json* ruling = reviews && reviews->is_object() ? jsonFind(*reviews, issue.key.c_str()) : nullptr;
        const bool judged = ruling && ruling->is_object() && jsonStr(*ruling, "value") == issue.value;
        if (judged && jsonStr(*ruling, "status") == "approved") continue;
        out.push_back({issue, judged ? "rejected" : "pending"});
    }
    return out;
}

void prune(json& doc) {
    if (!doc.contains("reviews") || !doc["reviews"].is_object()) return;
    const std::vector<Issue> issues = rulesIssues(doc);
    json kept = json::object();
    for (auto it = doc["reviews"].begin(); it != doc["reviews"].end(); ++it)
        if (std::ranges::any_of(issues, [&](const Issue& i) { return i.key == it.key() && it.value().is_object() && i.value == jsonStr(it.value(), "value"); }))
            kept[it.key()] = it.value();
    if (kept.empty()) doc.erase("reviews");
    else doc["reviews"] = kept;
}

bool review(json& doc, const std::string& key, bool approve) {
    for (const Issue& issue : rulesIssues(doc))
        if (issue.key == key) {
            if (!doc.contains("reviews") || !doc["reviews"].is_object()) doc["reviews"] = json::object();
            doc["reviews"][key] = {{"status", approve ? "approved" : "rejected"}, {"value", issue.value}, {"at", nowIso()}};
            return true;
        }
    return false;
}

// ------------------------------------------------------------------------------------------- the file

EditResult editFile(const std::string& path, const std::string& characterId, const json& set, bool asPlayer, ChangeLog* log) {
    EditResult r;
    const auto raw = fs::readFile(path);
    json doc;
    if (!raw || !jsonParse(*raw, doc, nullptr) || !doc.is_object()) {
        r.status = 404;
        r.error = "That character does not exist any more.";
        return r;
    }
    const Ruleset* rules = rulesFor(doc);
    if (rules) rules->migrate(doc);                 // a file written by an older program is brought up to date as it is edited
    if (asPlayer && jsonBool(doc, "locked")) {
        r.status = 423;
        r.error = "Your GM has locked your sheet.";
        return r;
    }
    const json before = doc;
    const Applied applied = applySet(doc, set, asPlayer);
    if (!applied.ok) {
        r.status = 400;
        r.error = applied.error;
        return r;
    }
    r.keys = applied.keys;
    if (!r.keys.empty()) {
        prune(doc);                                                          // a ruling lasts only while what it judged is unchanged
        doc["revision"] = jsonInt(doc, "revision") + 1;
        doc["updated_at"] = nowIso();
        if (!fs::writeFile(path, jsonToYaml(doc))) {
            r.status = 500;
            r.error = "Could not save the change.";
            return r;
        }
        if (log) {
            json was = json::object(), now = json::object();
            for (const std::string& key : r.keys) {
                was[key] = before.contains(key) ? before[key] : json(nullptr);
                now[key] = doc[key];
            }
            ChangeEntry entry;
            entry.by = asPlayer ? "player" : "gm";
            entry.before = was;
            entry.after = now;
            entry.summary = describe(was, now, rules);
            log->add(characterId, std::move(entry));
        }
    }
    r.character = CharacterFile::fromDoc(doc, characterId);
    r.ok = true;
    return r;
}

}  // namespace gm::sheet
