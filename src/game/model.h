// Plain data of the content packs (content.h). No behaviour, no UI.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace gm {

// What an entry is; also the `kind` of search hits.
//
// The categories of cards come from the game system (system.yaml's "categories", parsing/systems.h): which there are, in what order a
// pack loads them, what their files and titles are. The kinds named here are the ones the program has its own readers and rules for
// (Dragonbane's); a system that declares another category ("ancestry", "class"...) gets one of the values after them, read as a
// generic card. Code that needs a particular kind names it here; everything that lists them asks kinds().
enum class Kind : int { Monster, Spell, Ability, Skill, Kin, Profession, Table, Weapon, Armor, Gear };
constexpr int kBuiltinKinds = 10;
constexpr int kKindCount = 32;                       // room for every kind a system may declare: what the per-kind arrays are sized by

struct KindDef {
    Kind kind = Kind::Spell;
    std::string key;                                 // "spell": saved files, content keys ("<pack>/spell/<id>")
    std::string file;                                // "spells": its data file in a pack, and the word a "see" uses for the whole category
    std::string title;                               // "Spells", in English
    std::string loader;                              // how content.cpp reads it: "spell", "kin"... or "card"
    std::string intro;                               // the title of the Rules page that shows only its intro ("Magic"); empty if none
    bool reference = true;                           // a page of the Reference
    int menu = -1;                                   // its place in the Reference's index; -1 when it is no page of it
};

// The kinds of the system that is loaded, in load order. Until a system says otherwise (setKinds), the program's own ten.
const std::vector<KindDef>& kinds();
// Replaces them (ContentStore::load, from the system's system.yaml). A definition whose key is one of the program's own kinds takes
// that kind; any other gets the next free value. Empty = the program's own. More than kKindCount are not kept.
void setKinds(std::vector<KindDef> defs);
// The kinds that are pages of the Reference, in the order its index lists them.
std::vector<KindDef> referenceKinds();
const KindDef* kindDef(Kind k);                      // null when the loaded system has no such kind
bool kindActive(Kind k);

const char* kindKey(Kind k);                         // "monster", "spell"... stable name used in saved files ("" for none)
const char* kindFile(Kind k);                        // "creatures", "spells"...: its data file, and its word in a "see"
const char* kindTitle(Kind k);                       // "Creatures", "Spells"...
bool kindFromKey(const std::string& s, Kind& out);
bool kindFromFile(const std::string& s, Kind& out);

// Tables get ids from here up (every table comes from a content pack), so they never look like another kind's handle.
constexpr int kPackTableBase = 1000000;

// An age of the character (age.yaml: young, adult, old...): how many trained skills it gives and what it does to the rolled attributes.
struct AgeDef {
    std::string id;                  // "young": what a sheet keeps
    std::string name;                // as shown
    std::string english;             // in English
    int professionSkills = 6;        // trained skills that must come from the profession
    int freeSkills = 4;              // and the ones of the player's own choice
    std::vector<std::pair<std::string, int>> mods;       // attribute id -> added to the rolled score (never above 18)
    int trainedSkills() const { return professionSkills + freeSkills; }
    int modFor(const std::string& attributeId) const {
        for (const auto& [id, delta] : mods)
            if (id == attributeId) return delta;
        return 0;
    }
};

// Where the original lives: enough to open the PDF at the right page.
struct PageRef {
    int sourceId = 0;
    int page = 0;          // physical
    int printed = 0;       // as printed on the page (0 = unknown)
    bool valid() const { return sourceId != 0 && page > 0; }
};

struct Field {
    std::string label, value;
};

struct TableRow {
    int rollMin = 0, rollMax = 0;
    std::string rollText;
    std::vector<std::string> cells;
};

struct DataTable {
    int id = 0;
    std::string key;
    std::string role;                  // pack tables: "weakness", "memento"... what the character creator rolls on
    bool browse = true;                // shown in the Tables list
    int sourceId = 0;
    std::string title, dice;           // dice: "D6", "D20", "" for plain tables
    std::string canon;                 // the title in English (the same as `title` unless the content was read in another language)
    std::vector<std::string> columns;
    std::vector<TableRow> rows;
    PageRef ref;
    std::string pageNote;
    int rule = 0;                      // the rule it is shown in (RuleNode::id); 0 for tables nobody lists (browse: false)
    int dieSides() const;              // 6 for "D6", 0 if none
    int rowForRoll(int roll) const;    // index of the row that covers `roll`, -1 if none
};

// A reference card: spells, abilities, skills, kin, professions, weapons, armor, gear.
struct Entry {
    Kind kind = Kind::Spell;
    int id = 0;                        // handle within its kind, valid while the content stays loaded
    std::string key;                   // stable: "<pack>/<kind>/<id>", what characters and saved files refer to
    int sourceId = 0;
    std::string title, subtitle;
    std::string canon;                 // the title in English (the same as `title` unless the content was read in another language)
    std::vector<Field> fields;
    std::string body;
    std::string image;                 // absolute path to a small illustration for the card; empty if none
    PageRef ref;                       // a book page that can be opened (core books only)
    std::string pageNote;              // "p.12" for sources without a PDF (homebrew)
    std::string editedBy;              // name of the pack that replaced this entry (see "replaces"), empty if it is as first loaded
    // typed data for the character creator ("attribute", "school", "movement"...)
    std::map<std::string, std::string> props;
    std::map<std::string, std::vector<std::string>> lists;
    // Tables that belong to this card (a kin's table of first names): shown when the card is opened. They are not in the list of tables
    // of the rules (id 0, no rule); the card's own text search covers them.
    std::vector<DataTable> tables;

    std::string prop(const std::string& name) const {
        auto it = props.find(name);
        return it == props.end() ? std::string() : it->second;
    }
    const std::vector<std::string>& list(const std::string& name) const {
        static const std::vector<std::string> none;
        auto it = lists.find(name);
        return it == lists.end() ? none : it->second;
    }
};

struct StatBlock {
    std::string variant;               // "Scout"; empty when the creature has a single block
    std::vector<Field> fields;         // every labelled field as printed
    PageRef ref;
};

struct Attack {
    int rollMin = 0, rollMax = 0;
    std::string rollText, name, text;
    PageRef ref;
};

struct NamedText {
    std::string name, kind, text;      // kind: ability | pc_ability
};

struct TableRef {
    int id = 0;
    std::string title;
};

struct Monster {
    int id = 0;
    std::string key;
    int sourceId = 0;
    std::string name, kind, category, description, quote, randomEncounter, adventureSeed, statsRef;
    std::string canon;                 // the name in English
    std::string attackDice;            // "D6", "D4"
    std::string image;                 // absolute path; empty if none
    std::string pageNote;
    PageRef ref, imageRef;
    std::vector<StatBlock> blocks;
    std::vector<Attack> attacks;
    std::vector<NamedText> abilities;
    std::vector<TableRef> tables;
};

// A rule: a piece of a book's text that belongs to no other category, or a homerule. Rules live in packs (rules.json); the
// Core opens first and holds the books' text, other packs add rules under it or replace some. Parents come before their children.
struct RuleNode {
    int id = 0;                        // handle, valid while the content stays loaded
    std::string key;                   // stable: "<pack>/rule/<id>", what other packs refer to
    int parent = 0;                    // 0 = top level
    int level = 1;
    std::string title, body;
    std::string canon;                 // the title in English
    int sourceId = 0;                  // where it comes from (a book, or a homebrew source)
    PageRef ref;                       // a book page that can be opened (books only)
    std::string pageNote;              // "p.12" for sources without a PDF
    std::string editedBy;              // name of the pack that replaced this rule, empty if it is as first loaded
    // Extra named parts of the same page ("Mages", "Starting Scores"...): their own heading, shown after the main body and before the
    // rule's tables, instead of being a separate rule a reader has to click into. A rule can have several.
    struct Section {
        std::string title, body;
        std::string canon;             // the title in English
    };
    std::vector<Section> sections;
    // What the rule points to in the rest of the data, for the reader to jump to: a category of entries ("kin", "professions", "skills",
    // "abilities", "spells", "weapons", "armor", "gear", "creatures"), the key of an entry ("core/kin/human") or the key of a rule.
    std::vector<std::string> see;
    // Every other key the rule has ("step": "4", "trained_skills": 6, "attribute_mods": {"AGL": 1}...): data for the program, such as the
    // character creator. Text and numbers as written; objects and lists as their JSON.
    std::map<std::string, std::string> props;
    std::string prop(const std::string& name) const {
        const auto it = props.find(name);
        return it == props.end() ? std::string() : it->second;
    }
};

struct Hit {
    Kind kind = Kind::Table;
    int id = 0;
    std::string title, snippet;
    int sourceId = 0;
    int page = 0;
    bool exact = false;                // the title is exactly what was typed
};

}  // namespace gm
