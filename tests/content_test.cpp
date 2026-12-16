// The Core content pack, homebrew packs (loading, validation, importing, homerules) and search.
// Needs data/systems/dragonbane/packs/core (the book pack, kept out of git because the books are copyrighted).
#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "parsing/content.h"
#include "parsing/i18n.h"
#include "game/dice.h"
#include "parsing/packs.h"
#include "parsing/systems.h"
#include "testutil.h"

using namespace gm;
using test::check;

namespace {

const Entry* find(const ContentStore& s, Kind k, const std::string& name) { return s.findByName(k, name); }

const Monster* monsterOf(const ContentStore& s, const std::string& name, const std::string& sourceKey) {
    for (const Monster& m : s.monsters()) {
        const SourceInfo* si = s.source(m.sourceId);
        if (m.name == name && si && si->key == sourceKey) return &m;
    }
    return nullptr;
}

bool hasWarning(const PackInfo& p, const std::string& needle) {
    for (const std::string& w : p.warnings)
        if (w.contains(needle)) return true;
    return false;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string dataDir = test::dataDir(argc, argv);
    const std::string coreDir = dataDir + "/systems/dragonbane/packs/core";
    const std::string example = test::sourceDir() + "/docs/examples/frostmarch-tales";

    // ------------------------------------------------------------------------ the program's words: the same for every system (data/i18n)
    i18n::loadCatalogs(systemDirOf(coreDir));
    check(i18n::tr("es", "Game system") == "Sistema de juego" && i18n::tr("es", "Could not save the settings.") == "No se pudieron guardar los ajustes.",
          "the program's words are read from data/i18n, whichever system runs");
    check(test::exists(dataDir + "/i18n/es/strings.yaml") && !test::exists(dataDir + "/systems/dragonbane/i18n/es/strings.yaml"),
          "and they are not a system's: a system's folder only says its own differently");

    // ------------------------------------------------------------------------ the built-in pack: Core, its items and its system files
    ContentStore core;
    core.load({PackSpec{coreDir, true, true}});
    check(core.packs().size() == 1 && core.packs()[0].id == "core" && core.packs()[0].loaded && core.packs()[0].error.empty(),
          "Core loads: " + core.packs()[0].error);
    check(test::exists(coreDir + "/manifest.yaml") && core.packs()[0].name == "Dragonbane Core" && core.packs()[0].author == "Free League",
          "Core describes itself in its manifest.yaml (name, author...)");
    check(!test::exists(coreDir + "/rules.yaml") && test::exists(systemDirOf(coreDir) + "/rules.yaml") && core.rules().size() > 20,
          "Core's rules are in its system folder, not in the pack folder");
    check(!core.introOf(Kind::Spell).empty() && !core.introOf(Kind::Monster).empty() && !core.introOf(Kind::Skill).empty(),
          "each page keeps its intro, read from the system folder");
    check(core.introOf(Kind::Spell).file.ends_with("/systems/dragonbane/spells.yaml"), "an intro remembers the file it came from (the editor writes it back)");
    {
        // the keywords a text can link to: a category (any case), an entry by name, a rule by title, a full key; junk goes nowhere
        const SeeTarget cat = core.resolveLink("Spells"), cat2 = core.resolveLink("spells");
        check(cat.type == SeeTarget::Type::Category && cat.kind == Kind::Spell && cat2.type == SeeTarget::Type::Category, "a link \"Spells\" is the category");
        const SeeTarget dwarf = core.resolveLink("dwarf");
        check(dwarf.type == SeeTarget::Type::Entry && dwarf.kind == Kind::Kin, "a link \"dwarf\" is that entry");
        check(core.resolveLink(core.keyOf(Kind::Kin, dwarf.id)).type == SeeTarget::Type::Entry, "a full key works too");
        check(core.resolveLink("Melee Combat").type == SeeTarget::Type::Rule, "a link \"Melee Combat\" is that rule");
        const SeeTarget push = core.resolveLink("pushing your roll"), push2 = core.resolveLink("skills/Pushing Your Roll"), push3 = core.resolveLink("spells/Pushing Your Roll");
        check(push.type == SeeTarget::Type::Section && push.kind == Kind::Skill && push2.type == SeeTarget::Type::Section && push2.id == push.id,
              "a link to a section of an intro (\"Pushing Your Roll\", or \"skills/...\")");
        check(push3.type == SeeTarget::Type::None, "\"spells/Pushing Your Roll\" is not in the Spells intro");
        check(core.tableByName("sizes") && core.tableByName("SIZES")->rows.size() == 5, "a table by its title, from an intro (\"{{table: Sizes}}\" shows it anywhere)");
        check(core.tableByName("no such table") == nullptr, "and a table that is not there is null");
        // keywords: a word marked {{key: word}} where it is explained, linked [[word]] from anywhere
        const SeeTarget boon = core.resolveLink("Boon"), hp = core.resolveLink("hp");
        check(core.keywords().size() >= 20 && boon.type == SeeTarget::Type::Section && boon.kind == Kind::Skill && hp.type == SeeTarget::Type::Rule,
              "keywords of Core: 'boon' is a section of the Skills intro, 'hp' a rule");
        {
            bool markers = false;
            for (const RuleNode& r : core.rules()) {
                markers |= r.body.find("{{key:") != std::string::npos;
                for (const RuleNode::Section& sec : r.sections) markers |= sec.body.find("{{key:") != std::string::npos;
            }
            for (int k = 0; k < kKindCount; ++k)
                for (const RuleNode::Section& sec : core.introOf(static_cast<Kind>(k)).sections) markers |= sec.body.find("{{key:") != std::string::npos;
            check(!markers, "the {{key: ...}} markers are taken out of the texts that are shown");
            // every [[link]] written in the rules and intros of Core points to something
            int links = 0, dead = 0;
            std::string firstDead;
            auto scan = [&](const std::string& text) {
                for (size_t at = text.find("[["); at != std::string::npos; at = text.find("[[", at + 2)) {
                    const size_t end = text.find("]]", at);
                    if (end == std::string::npos) break;
                    std::string inner = text.substr(at + 2, end - at - 2);
                    if (const size_t bar = inner.find('|'); bar != std::string::npos) inner = inner.substr(bar + 1);
                    ++links;
                    if (core.resolveLink(inner).type == SeeTarget::Type::None && ++dead == 1) firstDead = inner;
                }
            };
            for (const RuleNode& r : core.rules()) {
                scan(r.body);
                for (const RuleNode::Section& sec : r.sections) scan(sec.body);
            }
            for (int k = 0; k < kKindCount; ++k)
                for (const RuleNode::Section& sec : core.introOf(static_cast<Kind>(k)).sections) scan(sec.body);
            check(links > 50 && dead == 0, "every [[link]] of Core's texts points to something (" + std::to_string(links) + " links, first dead: " + firstDead + ")");
        }
        check(core.resolveLink("no such thing").type == SeeTarget::Type::None && core.resolveLink("").type == SeeTarget::Type::None, "and a link to nothing is nothing");
    }
    {
        int books = 0;
        for (const SourceInfo& s : core.sources()) books += s.book;
        check(books == 3, "three book sources");
        const int rulebook = core.bookId("rulebook");
        const SourceInfo* rb = core.source(rulebook);
        check(rb && rb->packId == "core" && rb->file.ends_with("DragonbaneRulebook.pdf") && core.pageCount(rulebook) == 132,
              "the books are declared by Core: their PDF and page count");
        check(core.printedPage(rulebook, 9) == 5 && core.printedPage(rulebook, 1) == 0 && core.printedPage(rulebook, 999) == 0,
              "printed page numbers: page 9 is printed 5, a cover page has none");
    }
    check(core.monsters().size() > 150, "more than 150 creatures");
    check(core.count(Kind::Spell) == 66, "66 spells and tricks");
    check(core.count(Kind::Ability) == 51, "44 heroic + 7 kin abilities");
    check(core.count(Kind::Skill) == 34 && core.count(Kind::Kin) == 6 && core.count(Kind::Profession) == 10, "34 skills, 6 kin, 10 professions");
    check(core.count(Kind::Weapon) == 36 && core.count(Kind::Armor) == 6 && core.count(Kind::Gear) == 116, "equipment: 36 weapons, 6 armors, 116 items");
    {
        // damage types: entities in damage-types.yaml; weapons say which they inflict (one or several), armor can have a bonus against one
        const DataTable* types = core.tableByName("Damage Types");
        std::set<std::string> known;
        for (const TableRow& r : types ? types->rows : std::vector<TableRow>()) known.insert(r.cells[0]);
        check(known == std::set<std::string>{"Slashing", "Piercing", "Bludgeoning"}, "the damage types are entities of their own (damage-types.yaml), one row each");
        bool everyTypeKnown = true;
        int typed = 0;
        for (const Entry& w : core.entries(Kind::Weapon)) {
            typed += !w.list("damage_types").empty();
            for (const std::string& t : w.list("damage_types")) everyTypeKnown &= known.count(t) == 1;
        }
        const DataTable* hunting = core.tableByName("Hunting");
    std::string rations;
    if (hunting)
        for (const TableRow& r : hunting->rows) rations += r.cells.back() + ";";
    check(hunting && hunting->columns.size() == 3 && hunting->columns[2] == "RATIONS" && rations == "1;1;D3;D4;2D6;2D8;", "the rations of a hunt are an amount and a die (core_dice_D6): 1, D3, 2D6... said from the rule: " + rations);
    const Entry* sling = find(core, Kind::Weapon, "Sling");
        const Entry* broadsword = find(core, Kind::Weapon, "Broadsword");
        check(everyTypeKnown && typed == 35 && sling && sling->list("damage_types") == std::vector<std::string>{"Bludgeoning"} && broadsword &&
                  broadsword->list("damage_types") == (std::vector<std::string>{"Piercing", "Slashing"}),
              "each weapon lists the damage types it can inflict (several allowed), all of them known damage types");
        // Features is a field of the weapon page and says what the damage type field does not: no damage type words in it
        bool featuresClean = true;
        int withFeatures = 0;
        for (const Entry& w : core.entries(Kind::Weapon))
            for (const Field& f : w.fields)
                if (f.label == "Features") {
                    ++withFeatures;
                    for (const char* word : {"iercing", "lashing", "ludgeoning"}) featuresClean &= !f.value.contains(word);
                }
        const Entry* crossbow = find(core, Kind::Weapon, "Crossbow, Light");
        std::string crossbowFeatures;
        for (const Field& f : crossbow ? crossbow->fields : std::vector<Field>())
            if (f.label == "Features") crossbowFeatures = f.value;
        check(featuresClean && withFeatures == 24 && crossbowFeatures == "Requires quiver, no damage bonus" && crossbow && crossbow->body.empty(),
              "a weapon's Features are a field of its page, without the damage types (they are shown as Damage type)");
        const Entry* chainmail = find(core, Kind::Armor, "Chainmail");
        const Entry* leather = find(core, Kind::Armor, "Leather");
        const Entry* plate = find(core, Kind::Armor, "Plate Armor");
        const Entry* greatHelm = find(core, Kind::Armor, "Great Helm");
        check(plate && plate->list("banes") == (std::vector<std::string>{"Acrobatics", "Evade", "Sneaking"}) && greatHelm &&
                  greatHelm->list("banes") == (std::vector<std::string>{"Awareness", "Ranged attacks"}) && leather && leather->list("banes").empty() &&
                  plate->body.empty(),
              "armor says its banes as data (skills, or Ranged attacks) instead of a text: Plate Armor, Great Helm; Leather has none");
        check(chainmail && chainmail->prop("armor_bonuses") == "[{\"damage_type\":\"Slashing\",\"bonus\":2}]" && leather &&
                  leather->prop("armor_bonuses") == "[{\"damage_type\":\"Bludgeoning\",\"bonus\":2}]" && plate && plate->prop("armor_bonuses").empty(),
              "armor can have a conditional bonus against a type of damage (Chainmail +2 against slashing, Leather +2 against bludgeoning)");
    }

    const Monster* centaur = monsterOf(core, "Centaur", "bestiary");
    check(centaur && centaur->attacks.size() == 6 && centaur->attackDice == "D6", "Centaur (Bestiary) has 6 attacks on a D6");
    check(centaur && !centaur->blocks.empty() && !centaur->blocks[0].fields.empty(), "Centaur has a stat block");
    check(centaur && !centaur->image.empty() && test::exists(centaur->image), "Centaur has art, and the file exists");
    check(centaur && centaur->attacks[0].rollMin == 1 && centaur->attacks[5].rollMax == 6, "attack rolls cover 1..6");
    const Monster* worg = monsterOf(core, "The Worg Rider", "adventure");
    std::string hp;
    if (worg && !worg->blocks.empty())
        for (const Field& f : worg->blocks[0].fields)
            if (f.label == "HP") hp = f.value;
    check(worg && worg->attacks.size() == 6 && hp == "24", "The Worg Rider (Adventure): 6 attacks, HP exactly 24");
    const Monster* demon = monsterOf(core, "Demon", "rulebook");
    std::string demonFields;
    if (demon && !demon->blocks.empty())
        for (const Field& f : demon->blocks[0].fields) demonFields += f.label + "=" + f.value + ";";
    check(demonFields == "Ferocity=2;Size=Large;Movement=16;Armor=4;HP=64;", "a stat block's rules are numbers and ids (core_hp, core_size...), said with the word of each rule: " + demonFields);
    check(monsterOf(core, "Goblin", "rulebook") && monsterOf(core, "Goblin", "bestiary"), "Goblin exists in the Rulebook and in the Bestiary");

    const Entry* human = find(core, Kind::Kin, "Human");
    check(human && human->prop("movement") == "10" && human->list("names").size() == 6, "Human: movement 10 and six names");
    const Entry* adaptive = find(core, Kind::Ability, "Adaptive");
    check(human && adaptive && human->body.contains("{{include: " + adaptive->key + "}}") && core.resolveCard(adaptive->key) == adaptive && core.resolveCard("ability_adaptive") == adaptive &&
              core.resolveCard("Adaptive") == adaptive,
          "the kin page includes its innate ability as a card (found by key, id or name)");
    const auto fieldOf = [](const Entry* e, const std::string& label) {
        if (e)
            for (const Field& f : e->fields)
                if (f.label == label) return f.value;
        return std::string("(none)");
    };
    check(fieldOf(find(core, Kind::Ability, "Assassin"), "Requirement") == "[[Knives|core/skill/knives]] 12" &&
              fieldOf(find(core, Kind::Ability, "Double Slash"), "Requirement") == "[[Axes|core/skill/axes]] or [[Swords|core/skill/swords]] 12" &&
              fieldOf(find(core, Kind::Ability, "Berserker"), "Requirement") == "Any melee weapon skill 12" && fieldOf(find(core, Kind::Ability, "Battle Cry"), "Requirement") == "(none)",
          "an ability's requirement is a skill by id plus a rank: a link to the skill and its rank, words only for the \"any\" kinds");
    check(find(core, Kind::Ability, "Adaptive")->prop("kin") == "Human" && find(core, Kind::Ability, "Adaptive")->subtitle == "Innate ability · Human" &&
              find(core, Kind::Spell, "Birdsong")->prop("school") == "Animism",
          "an ability's kin and a spell's school are named by id and show their names");
    check(fieldOf(find(core, Kind::Spell, "Fire Blast"), "Prerequisite") == "[[Fireball|core/spell/fireball]]" &&
              fieldOf(find(core, Kind::Spell, "Firestorm"), "Prerequisite") == "[[Fire Blast|core/spell/fire-blast]] and [[Whirlwind|core/spell/whirlwind]]" &&
              fieldOf(find(core, Kind::Spell, "Magic Shield"), "Prerequisite") == "[[Protector|core/spell/protector]] or [[Dispel|core/spell/dispel]]",
          "a spell's prerequisite names spells (all of them, or any of them) and links to them");
    const Entry* sling = find(core, Kind::Weapon, "Sling");
    check(sling && fieldOf(sling, "Cost") == "1 silver" && sling->prop("cost") == "1 silver" && fieldOf(sling, "Grip") == "1H" && fieldOf(sling, "Supply") == "Common" && fieldOf(sling, "Features") == "Tiny item" &&
              sling->prop("grip") == "1H" && sling->prop("range") == "20",
          "a weapon's cost is coins, its grip and supply are ids, its features are ids: the words are made from the rules");
    check(fieldOf(find(core, Kind::Weapon, "Short Bow"), "Features") == "Requires quiver" && fieldOf(find(core, Kind::Gear, "Poison, Lethal (dose)"), "Cost") == "2 gold × potency" &&
              fieldOf(find(core, Kind::Weapon, "Mastercrafted"), "Cost") == "×10",
          "features are said by their names, and a cost note follows the coins (or stands alone)");
    const Entry* sword = find(core, Kind::Weapon, "Longsword");
    check(sword && !sword->list("damage_types").empty() && sword->list("damage_types")[0] != "damageTypes_slashing" && fieldOf(sword, "Damage type").contains("Slashing"),
          "a weapon names its damage types by id: the sheet's rules get their English names");
    check(human && human->tables.size() == 1 && human->tables[0].title == "Human: First Name" && human->tables[0].dice == "D6" && human->tables[0].rows.size() == 6 &&
              !human->tables[0].browse && human->tables[0].id == 0 && human->tables[0].rule == 0,
          "a kin card holds its own table of first names (not one of the rules' tables)");
    check(human && human->list("names").size() == 6 && human->list("names")[0] == human->tables[0].rows[0].cells[0] && human->list("names")[5] == human->tables[0].rows[5].cells[0],
          "the list of names the creator uses is the first column of that table: kept once");
    {
        bool found = false;
        for (const Hit& h : core.search("Joruna")) found |= h.kind == Kind::Kin && h.title == "Human";
        check(found, "a name in a kin's table finds the kin's card in the search");
    }
    check(!core.tableByRole("human-first-name") && core.count(Kind::Table) == static_cast<int>(core.packTables().size()), "the kin tables are not among the tables of the rules");
    const Entry* mage = find(core, Kind::Profession, "Mage");
    check(mage && mage->list("schools").size() == 3 && mage->prop("magic") == "1" && mage->list("skills.Animism").size() == 8,
          "Mage: three schools, 8 skills each, starts with magic");
    const Entry* fighter = find(core, Kind::Profession, "Fighter");
    check(fighter && fighter->list("skills").size() == 8 && fighter->list("starting_gear").size() == 3 &&
              fighter->list("heroic_abilities") == std::vector<std::string>{"Veteran"},
          "Fighter: 8 skills, 3 gear sets, heroic ability Veteran");
    check(fighter && fighter->tables.size() == 2 && fighter->tables[0].title == "Fighter: Gear" && fighter->tables[0].dieSides() == 3 &&
              fighter->tables[0].rows.size() == 3 && fighter->tables[1].title == "Fighter: Nickname" && fighter->tables[1].rows.size() == 6 &&
              fighter->list("starting_gear")[0] == fighter->tables[0].rows[0].cells[0] && fighter->list("nicknames")[0] == fighter->tables[1].rows[0].cells[0],
          "a profession card holds its own Gear and Nickname tables (the die has as many sides as there are gear sets); the lists the creator uses come from them");
    const Entry* axes = find(core, Kind::Skill, "Axes");
    check(axes && axes->prop("attribute") == "strength" && find(core, Kind::Skill, "Bows")->prop("attribute") == "agility", "weapon skills know their attribute");
    const Entry* fetch = find(core, Kind::Spell, "Fetch");
    check(fetch && fetch->prop("trick") == "1" && fetch->prop("school") == "General Magic", "Fetch is a General Magic trick");

    // keys survive: a saved key finds the same entry again
    check(human && core.idByKey(Kind::Kin, human->key) == human->id && human->key == "core/kin/human", "stable keys: core/kin/human");
    check(centaur && core.idByKey(Kind::Monster, core.keyOf(Kind::Monster, centaur->id)) == centaur->id, "creature key round-trips");

    // tables the character creator rolls on
    const DataTable* weakness = core.tableByRole("weakness");
    check(weakness && weakness->dieSides() == 20 && weakness->rows.size() == 20 && core.tablesByRole("weakness").size() == 1, "Weakness role table: D20, 20 rows, only one table has that role");
    bool everyRoll = weakness != nullptr;
    for (int r = 1; weakness && r <= 20; ++r) everyRoll &= weakness->rowForRoll(r) >= 0;
    check(everyRoll, "every D20 roll maps to a row");
    check(core.tableByRole("memento") && core.tableByRole("appearance"), "memento and appearance tables exist");
    {   // the books' own tables live in Core, inside their sections
        int bookTables = 0, rolled = 0;
        const DataTable* bookWeakness = nullptr;
        for (const DataTable& t : core.packTables())
            if (t.key.starts_with("core/table/")) {
                ++bookTables;
                if (t.title == "Weakness") bookWeakness = &t;
            }
        check(bookTables >= 30, "the books' tables not on a card of their own are in Core: " + std::to_string(bookTables));
        check(bookWeakness && bookWeakness->rows.size() == 20 && bookWeakness->dieSides() == 20, "the book's Weakness table: D20, 20 rows");
        for (const DataTable& t : core.packTables()) rolled += t.dieSides() > 0;
        check(rolled > 10, "dice tables keep their dice");
    }

    // search: everything a pack provides, the books' tables included
    auto hits = core.search("centaur attacks");
    bool centaurHit = false;
    for (const Hit& h : hits) centaurHit |= h.kind == Kind::Monster && h.title == "Centaur";
    check(centaurHit, "search 'centaur attacks' finds the Centaur creature");
    check(!core.search("dragonslayer").empty(), "prefix search 'dragonslayer'");
    hits = core.search("fetch");
    check(!hits.empty() && hits[0].exact && hits[0].title == "Fetch", "an exact title comes first");
    check(core.search("").empty() && core.search("   ").empty(), "empty search finds nothing");
    check(!core.search("Fear Table").empty() && core.search("Fear Table")[0].kind == Kind::Table, "a table of the books is found by search");

    // Rules: book text minus what has its own category (creatures, spells, skills, kin...), the preface and the indexes; the adventure has its own section.
    {
        const std::vector<RuleNode>& rules = core.rules();
        std::set<std::string> titles;
        std::set<int> parents;
        for (const RuleNode& n : rules) parents.insert(n.parent);
        for (const RuleNode& n : rules) {
            titles.insert(n.title);
            if (n.body.empty() && n.sections.empty() && !parents.count(n.id) && core.tablesOfRule(n.id).empty()) check(false, "a rule heading without text, children or tables was kept: " + n.title);
            if (n.sourceId == core.bookId("adventure")) {                    // the adventure lives under "Adventures", and nowhere else
                int up = n.id;
                while (core.rule(up) && core.rule(up)->parent) up = core.rule(up)->parent;
                if (!core.rule(up) || core.rule(up)->key != "core/rule/adventure-library") check(false, "an adventure rule is outside the Adventures section: " + n.title);
            }
            if (n.parent && !core.rule(n.parent)) check(false, "a rule points at a parent that is not there");
        }
        // chapters are flattened into one page each (their parts are "sections" of it, not rules of their own), so few rules
        check(rules.size() > 20 && rules.size() < 1500, "a review-sized set of rules text: " + std::to_string(rules.size()));
        {   // the adventure book is a known source but its rules haven't been imported into the tree yet
            int inVale = 0;
            for (const RuleNode& n : rules) inVale += n.sourceId == core.bookId("adventure");
            check(inVale == 0, "adventure rules not yet in the rules tree: " + std::to_string(inVale));
            const DataTable* time = nullptr;
            for (const DataTable& t : core.packTables())
                if (t.title == "Measuring Time") time = &t;
            check(!time, "Measuring Time moved to the Skills intro: it is no longer a table of a rule");
        }
        {   // Character Creation: kin and innate ability are one step (they are the same topic); eleven more follow, in order,
            // each pointing to where its choices come from
            const int cc = core.ruleByKey("core/rule/character-creation");
            std::vector<const RuleNode*> steps;
            for (const RuleNode& n : rules)
                if (n.parent == cc && !n.prop("step").empty()) steps.push_back(&n);
            bool inOrder = steps.size() == 12;
            for (size_t i = 0; i < steps.size(); ++i) inOrder &= steps[i]->prop("step") == std::to_string(i + 1);
            check(cc && core.rule(cc)->title == "Character Creation" && core.rule(cc)->parent == 0 && inOrder, "Character Creation has the book's twelve steps, numbered in order");
            auto step = [&](const char* key) { return core.rule(core.ruleByKey(std::string("core/rule/") + key)); };
            const auto& kinSee = step("creation-kin")->see;
            check(step("creation-kin") && step("creation-kin")->prop("step") == "1" && step("creation-kin")->body.contains("innate ability") &&
                      std::find(kinSee.begin(), kinSee.end(), "kin") != kinSee.end() && std::find(kinSee.begin(), kinSee.end(), "abilities") != kinSee.end() &&
                      !core.ruleByKey("core/rule/creation-innate-ability"),
                  "kin and its innate ability are one step, with both their \"see\" links");
            check(step("creation-profession") && step("creation-profession")->prop("step") == "2" && step("creation-age") && step("creation-age")->prop("step") == "3" &&
                      step("creation-name") && step("creation-name")->prop("step") == "4" && step("creation-attributes") && step("creation-attributes")->prop("step") == "5" &&
                      step("creation-derived-ratings") && step("creation-derived-ratings")->prop("step") == "6" && step("creation-skills") &&
                      step("creation-skills")->prop("step") == "7" && step("creation-heroic-ability") && step("creation-heroic-ability")->prop("step") == "8" &&
                      step("creation-weakness") && step("creation-weakness")->prop("step") == "9" && step("creation-gear") && step("creation-gear")->prop("step") == "10" &&
                      step("creation-memento") && step("creation-memento")->prop("step") == "11" && step("creation-appearance") && step("creation-appearance")->prop("step") == "12",
                  "each step has a stable key (core/rule/creation-...) and its new number");
            check(step("creation-profession")->body.contains("(step 7)") && step("creation-profession")->body.contains("(step 10)") &&
                      step("creation-profession")->body.contains("(step 8, mages") && step("creation-profession")->body.contains("(step 4)") &&
                      step("creation-attributes")->body.contains("(step 3)") && step("creation-skills")->body.contains("(step 10)") &&
                      !step("creation-profession")->body.contains("(step 11)") && !step("creation-profession")->body.contains("(step 9,") &&
                      !step("creation-profession")->body.contains("(step 5)"),
                  "a \"(step N)\" mention inside a step's own text was renumbered along with the steps, not chained into some other step's number");
            check(!core.ruleByKey("core/rule/creation-language") && step("creation-kin")->body.contains("common tongue") &&
                      std::find(kinSee.begin(), kinSee.end(), "core/skill/languages") != kinSee.end(),
                  "Language is not a rule of its own any more: its text and \"see\" are part of Kin");
            // eight steps that used to have clickable children are now one page each: a table (or props, for Age) and/or named sections
            const RuleNode* age = step("creation-age");
            check(age && age->prop("young_trained_skills") == "6" && age->prop("young_bonus_skills") == "2" && age->prop("young_attribute_mods") == "{\"agility\":1,\"constitution\":1}" &&
                      age->prop("old_attribute_mods") == "{\"strength\":-2,\"agility\":-2,\"constitution\":-2,\"intelligence\":1,\"willpower\":1}" && core.tableByName("Age") && age->body.contains("{{table: Age}}") &&
                      age->sections.empty(),
                  "Age has no children: a table like the book's (in age.yaml, shown by its marker), the numbers kept as data on the rule itself");
            auto sectionNames = [](const RuleNode& n) {
                std::vector<std::string> names;
                for (const RuleNode::Section& s : n.sections) names.push_back(s.title);
                return names;
            };
            check(sectionNames(*step("creation-attributes")) == std::vector<std::string>{"Starting Scores", "Other Methods", "Abbreviations"} &&
                      core.tableByName("Attributes") &&
                      core.tableByName("Attributes")->rows.size() == 6,
                  "Attributes: one page, with a table of the six attributes (with their abbreviations) and three sections");
            check(sectionNames(*step("creation-derived-ratings")) == (std::vector<std::string>{"Hit Points (HP)", "Willpower Points (WP)"}) &&
                      core.tableByName("Movement") && core.tableByName("Movement modifier") && core.tableByName("Damage Bonus"),
                  "Derived Ratings: one page, with Movement's two tables and Damage Bonus's promoted up to it");
            check((sectionNames(*step("creation-skills")) == std::vector<std::string>{"Base Chance", "Starting Skill Levels", "Secondary Skills", "Magic"}) &&
                      core.tableByName("Base Chance"),
                  "Trained Skills: one page, Base Chance's table promoted up, four sections");
            check(sectionNames(*step("creation-heroic-ability")) == std::vector<std::string>{"Mages", "Alternative Abilities"},
                  "Heroic Ability: the Mages exception is its own clear section, split from Alternative Abilities");
            check(sectionNames(*step("creation-gear")) == std::vector<std::string>{"Starting Gear", "Coins"}, "Gear: one page, two sections");
            const RuleNode* exp = nullptr;
            for (const RuleNode& n : rules) {
                if (n.title == "Experience" && n.parent == cc) exp = &n;
            }
            const Intro& gearIntro = core.introOf(Kind::Gear);
            check(gearIntro.sections.size() == 12 && gearIntro.sections[1].title == "Encumbrance" && gearIntro.sections.back().title == "Riding Animals & Vehicles" && !core.ruleByKey("core/rule/encumbrance"),
                  "Encumbrance is part of the Gear page's intro (a section and its ten topics), not a rule of Character Creation");
            check(exp && sectionNames(*exp) == (std::vector<std::string>{"Advancement Marks", "Advancement Rolls", "Teacher", "Magic", "Heroic Abilities", "Overcome Weakness"}),
                  "Experience: one page too");
            for (const char* id :
                 {"creation-age", "creation-attributes", "creation-derived-ratings", "creation-skills", "creation-heroic-ability", "creation-gear", "creation-profession"}) {
                bool anyChild = false;
                for (const RuleNode& n : rules) anyChild |= n.parent == step(id)->id;
                check(!anyChild, std::string(id) + " has no clickable children left");
            }
            int unresolved = 0, links = 0;
            for (const RuleNode& n : rules)
                for (const std::string& ref : n.see) {
                    ++links;
                    unresolved += core.seeTarget(ref).type == SeeTarget::Type::None;
                }
            check(links > 20 && unresolved == 0, "every \"see\" of Core points to something that is there (" + std::to_string(links) + " links)");
            std::string warned;
            for (const std::string& w : core.packs()[0].warnings) warned += "\n         · " + w;
            check(core.packs()[0].warnings.empty(), "Core loads with no warnings" + warned);
        }
        check(titles.count("Melee Combat"), "general rules are kept");
        check(!titles.count("Contents") && !titles.count("Index") && !titles.count("Preface"), "contents, index and preface are dropped");
        check(!titles.count("Dragon") && !titles.count("Fireball"), "creatures and spells are not repeated");
    }

    // ------------------------------------------------------------------------------------ homebrew
    {
        ContentStore s;
        s.load({PackSpec{coreDir, true, true}, PackSpec{example, false, true}});
        const PackInfo* hb = s.pack("frostmarch");
        check(hb && hb->loaded && hb->error.empty() && hb->warnings.empty(), "example pack loads with no warnings");
        check(hb && hb->counts[static_cast<int>(Kind::Spell)] == 3 && hb->counts[static_cast<int>(Kind::Monster)] == 1 &&
                  hb->counts[static_cast<int>(Kind::Kin)] == 1 && hb->counts[static_cast<int>(Kind::Table)] == 1,
              "example pack counts: 3 spells, 1 creature, 1 kin, 1 table");
        check(s.count(Kind::Spell) == 69 && core.count(Kind::Spell) == 66, "homebrew spells are added to Core's, not replacing them");
        const Entry* frost = find(s, Kind::Kin, "Frostborn");
        const SourceInfo* src = frost ? s.source(frost->sourceId) : nullptr;
        check(src && src->homebrew && src->label == "Homebrew · Frostmarch" && src->packId == "frostmarch", "the source is kept: \"Homebrew · Frostmarch\"");
        check(frost && frost->key == "frostmarch/kin/frostborn" && frost->prop("movement") == "9", "homebrew keys are namespaced by pack");
        const Entry* hide = find(s, Kind::Ability, "Winter's Hide");
        check(frost && hide && frost->body.contains("{{include: " + hide->key + "}}") && frost->body.contains("long winter"),
              "paragraph lists are joined, the innate ability is included as a card");
        check(frost && !frost->ref.valid() && frost->pageNote == "p.12", "homebrew has no PDF link, only a page note");
        const Entry* skald = find(s, Kind::Profession, "Skald");
        check(skald && skald->list("heroic_abilities") == std::vector<std::string>{"Icebreaker", "Musician"} && skald->list("skills").size() == 8,
              "profession lists a heroic ability of the pack and one of Core");
        const Monster* wight = monsterOf(s, "Frost Wight", "frostmarch");
        check(wight && test::exists(wight->image) && wight->attacks.size() == 4 && wight->attacks[0].rollMin == 1 && wight->attacks[0].rollMax == 2,
              "creature: art found, attack rolls '1-2' parsed");
        check(wight && wight->attacks[0].text.starts_with("Rimed Claws") && wight->blocks.size() == 1 && wight->blocks[0].fields.size() == 5 &&
                  wight->blocks[0].fields[0].label == "Ferocity" && wight->blocks[0].fields[4].label == "HP",
              "creature: attack names kept, stat block fields keep the author's order");
        const DataTable* weather = nullptr;
        for (const DataTable& t : s.packTables())
            if (t.title == "Frostmarch Weather") weather = &t;
        check(weather && weather->id >= kPackTableBase && weather->rowForRoll(4) == 2 && s.packTable(weather->id) == weather, "pack table: ids above the book range, '3-4' covers a roll of 4");
        hits = s.search("frost wight");
        check(!hits.empty() && hits[0].kind == Kind::Monster && hits[0].title == "Frost Wight", "homebrew is found by search");
        check(!s.search("rime ward").empty(), "homebrew spell is found by search");
        check(!s.search("Frostmarch Weather").empty() && s.search("Frostmarch Weather")[0].kind == Kind::Table, "homebrew table is found by search");
        check(s.count(Kind::Monster) == core.count(Kind::Monster) + 1, "homebrew creature comes on top of Core's 189");
        check(s.entry(Kind::Kin, s.idByKey(Kind::Kin, "frostmarch/kin/frostborn")) == frost, "homebrew key resolves back to the entry");
        check(s.idByKey(Kind::Kin, "gone/kin/nothing") == 0, "an unknown key resolves to nothing");
    }

    // disabled packs are listed but not loaded
    {
        ContentStore s;
        s.load({PackSpec{coreDir, true, true}, PackSpec{example, false, false}});
        const PackInfo* hb = s.pack("frostmarch");
        check(hb && !hb->enabled && !hb->loaded && hb->total() == 0 && s.count(Kind::Spell) == 66, "a disabled pack is listed, nothing of it is loaded");
    }

    // ------------------------------------------------------------------------------- actions.yaml and loose tables
    {
        const int chapter = core.ruleByKey("core/rule/actions");
        const RuleNode* ch = core.rule(chapter);
        std::vector<std::string> pages;
        for (const RuleNode& n : core.rules())
            if (n.parent == chapter) pages.push_back(n.title);
        const RuleNode* info = nullptr;
        for (const RuleNode& n : core.rules())
            if (n.parent == chapter && n.title == "General Info") info = &n;
        check(ch && ch->prop("nav") == "Reference" && ch->prop("layout") == "tabs" && info && info->body.contains("perform one action") &&
                  info->sections.size() == 2 && info->sections[0].title == "Reactions" && info->sections[1].title == "Terrain" &&
                  info->sections[1].body.contains("{{table: Terrain}}") && core.tableByName("Terrain") && core.tableByName("Terrain")->rows.size() == 4,
              "Core's actions.yaml makes the Actions chapter: a page of the Reference with the tabs layout, whose General Info tab is the intro at the top of actions.yaml (body, a Reactions section and a Terrain section that places the terrain.yaml table)");
        check(pages == std::vector<std::string>{"Actions", "Free Actions", "Movement", "Melee Combat", "General Info"}, "one page per action group in the order of the file, then General Info");
        const DataTable* acts = core.tableByName("Actions");
        const DataTable* moves = core.tableByName("Movement Actions");
        check(acts && acts->rows.size() == 18 && acts->rows[0].cells[0] == "Dash" && core.tableByName("Free Actions") && core.tableByName("Free Actions")->rows.size() == 5 &&
                  moves && moves->rows.size() == 4 && core.tableByName("Melee Combat Actions") && core.tableByName("Melee Combat Actions")->rows.size() == 2,
              "each group's actions are the rows of its table (name, effect)");
        const DataTable* kinMovement = core.tableByName("Movement");
        check(kinMovement && kinMovement->rows.size() == 6, "a group's table can have another title, so {{table: Movement}} still means the kin table");
        // an action can have named fields (Parry's Durability, Shield...): each one is a column of its group's table, empty for the other actions
        int parryRow = -1;
        for (size_t i = 0; acts && i < acts->rows.size(); ++i)
            if (acts->rows[i].cells[0] == "Parry") parryRow = static_cast<int>(i);
        const auto durability = acts ? std::find(acts->columns.begin(), acts->columns.end(), "Durability") : std::vector<std::string>::const_iterator();
        check(acts && parryRow >= 0 && durability != acts->columns.end() && acts->rows[0].cells.size() == acts->columns.size() &&
                  acts->rows[static_cast<size_t>(parryRow)].cells[static_cast<size_t>(durability - acts->columns.begin())].contains("weapon or shield") &&
                  acts->rows[0].cells[static_cast<size_t>(durability - acts->columns.begin())].empty(),
              "an action's fields become columns of its group's table, filled only for that action (the whole Parrying text is Parry's)");
        const auto parryKey = core.keywords().find("parry");
        check(parryKey != core.keywords().end() && parryKey->second.type == SeeTarget::Type::Rule && core.rule(parryKey->second.id) &&
                  core.rule(parryKey->second.id)->title == "Actions",
              "a {{key: parry}} written in an action's field is a keyword that points at the rule showing that table");

        const std::string root = test::scratch("actions");
        removeTree(root);
        test::write(root + "/acts/manifest.yaml", "{\"format\":1,\"id\":\"acts\",\"name\":\"Action Pack\"}");
        test::write(root + "/acts/actions.yaml",
                    "format: 1\n"
                    "groups:\n"
                    "  - id: actions\n"
                    "    name: Ignored, the group already exists\n"
                    "  - id: stealth\n"
                    "    name: Stealth\n"
                    "    intro: Moving unseen.\n"
                    "actions:\n"
                    "  - name: Backflip\n"
                    "    group: actions\n"
                    "    description: A showy dodge.\n"
                    "  - name: Hide\n"
                    "    group: stealth\n"
                    "    description: Slip out of sight.\n"
                    "  - name: Lost\n"
                    "    group: nowhere\n"
                    "    description: x\n"
                    "  - group: actions\n");
        test::write(root + "/acts/anything.yaml",
                    "format: 1\n"
                    "rollable:\n"
                    "  - Odd Luck\n"
                    "entities:\n"
                    "  - name: Heads\n"
                    "    kind: side\n"
                    "    category: Odd Luck\n"
                    "  - name: Tails\n"
                    "    kind: side\n"
                    "    category: Odd Luck\n"
                    "  - id: fog\n"
                    "    name: Fog\n"
                    "    kind: weather\n"
                    "    category: Odd Weather\n"
                    "    roll: \"1-3\"\n"
                    "    description: Nothing is visible.\n"
                    "    fields:\n"
                    "      RANGE: 2 m\n"
                    "  - id: hail\n"
                    "    name: Hail\n"
                    "    kind: weather\n"
                    "    category: Odd Weather\n"
                    "    roll: \"4-6\"\n"
                    "    description: Ouch.\n"
                    "    fields:\n"
                    "      RANGE: 10 m\n"
                    "tables:\n"
                    "  - id: plain\n"
                    "    name: Plain Old Table\n"
                    "    columns: [A]\n"
                    "    rows:\n"
                    "      - cells: [x]\n");
        ContentStore s;
        s.load({PackSpec{coreDir, true, true}, PackSpec{root + "/acts", false, true}});
        const PackInfo* ap = s.pack("acts");
        check(ap && ap->loaded && ap->warnings.size() == 2 && hasWarning(*ap, "nowhere") && hasWarning(*ap, "no \"name\""),
              "a pack's actions.yaml loads; an action of an unknown group and one without a name are reported");
        const DataTable* more = s.tableByName("Actions");
        check(more && more->rows.size() == 19 && more->rows.back().cells[0] == "Backflip", "a pack adds actions to a group Core already has (the group of the same id is not redefined)");
        const DataTable* stealth = s.tableByName("Stealth");
        const RuleNode* page = stealth ? s.rule(stealth->rule) : nullptr;
        check(page && page->title == "Stealth" && page->parent == s.ruleByKey("core/rule/actions") && page->body == "Moving unseen." && stealth->rows.size() == 1 &&
                  stealth->rows[0].cells[1] == "Slip out of sight.",
              "and brings a group of its own: a new page (a new tab) under the same Actions chapter");
        const DataTable* weather = s.tableByName("Odd Weather");
        check(weather && weather->dieSides() == 6 && weather->rows.size() == 2 && weather->role == "weather" &&
                  weather->columns == std::vector<std::string>{"WEATHER", "DESCRIPTION", "RANGE"} &&
                  weather->rows[0].cells == std::vector<std::string>{"Fog", "Nothing is visible.", "2 m"} && weather->rows[0].rollMin == 1 && weather->rows[0].rollMax == 3 &&
                  weather->rows[1].rollMin == 4 && weather->rows[1].rollMax == 6 && s.rule(weather->rule) && s.rule(weather->rule)->title == "Tables · Action Pack",
              "entities are pure data: those of a category become the rows of its table (name, description, fields), the die is the highest roll, the kind heads the first column and is the role");
        const DataTable* luck = s.tableByName("Odd Luck");
        check(luck && luck->dieSides() == 2 && luck->rows.size() == 2 && luck->rows[0].rollMin == 1 && luck->rows[1].rollMax == 2,
              "a rollable category needs no rolls written: its entities are 1..N in file order and the die has as many sides");
        check(s.tableByName("Plain Old Table") && s.tableByName("Plain Old Table")->rows.size() == 1, "a table written the plain way is still accepted");
        const std::vector<PackSpec> actsSpec = {PackSpec{root + "/acts", false, true}};
        const std::string sigBefore = packSignature(actsSpec);
        test::write(root + "/acts/another.yaml", "format: 1\n");
        check(packSignature(actsSpec) != sigBefore, "the pack signature covers every yaml file, so a new one is noticed by the live reload");
    }

    // ------------------------------------------------------------------------------- homerules: rules of other packs
    {
        const std::string root = test::scratch("homerules");
        removeTree(root);
        const int before = static_cast<int>(core.rules().size());
        const int combat = core.ruleByKey("core/rule/combat");
        check(combat != 0 && core.rule(combat) && core.rule(combat)->parent == 0, "a rule of Core is found by its key");
        const std::string melee = "core/rule/melee-combat";
        const int meleeId = core.ruleByKey(melee);
        check(meleeId != 0 && core.rule(meleeId)->parent == combat && core.rule(meleeId)->level == 2, "and a child knows its parent and level");

        test::write(root + "/house/manifest.yaml", "{\"format\":1,\"id\":\"house\",\"name\":\"House Rules\"}");
        test::write(root + "/house/rules.yaml",
                    "{\"rules\":["
                    "{\"id\":\"crits\",\"name\":\"Critical Failures\",\"body\":[\"A 20 on a skill roll is a disaster.\",\"The GM decides how.\"],\"parent\":\"core/rule/combat\"},"
                    "{\"id\":\"crit-fumble\",\"name\":\"Fumble table\",\"body\":\"Roll on it.\",\"parent\":\"crits\"},"
                    "{\"name\":\"Melee, our way\",\"body\":\"No free parries.\",\"replaces\":\"core/rule/melee-combat\"},"
                    "{\"name\":\"Lost\",\"body\":\"x\",\"parent\":\"core/rule/not-there\"},"
                    "{\"name\":\"Ghost\",\"body\":\"x\",\"replaces\":\"core/rule/not-there\"}]}");
        ContentStore s;
        s.load({PackSpec{coreDir, true, true}, PackSpec{root + "/house", false, true}});
        const PackInfo* house = s.pack("house");
        check(house && house->loaded && house->rules == 4 && house->warnings.size() == 2, "a pack of homerules loads; the broken references are reported");
        check(house && hasWarning(*house, "not-there"), "and the warnings name the missing rule");
        const int crits = s.ruleByKey("house/rule/crits");
        const RuleNode* c = s.rule(crits);
        check(c && c->parent == s.ruleByKey("core/rule/combat") && c->level == 2 && c->body.contains("disaster") && c->body.contains("The GM decides"),
              "a homerule goes under a rule of the base pack; paragraph lists are joined");
        const RuleNode* fumble = s.rule(s.ruleByKey("house/rule/crit-fumble"));
        check(fumble && fumble->parent == crits && fumble->level == 3, "and a homerule can go under another one of its own pack");
        const RuleNode* lost = s.rule(s.ruleByKey("house/rule/lost"));
        check(lost && lost->parent == 0 && lost->level == 1, "a homerule whose parent is missing goes to the top");
        const RuleNode* melee2 = s.rule(s.ruleByKey(melee));
        check(melee2 && melee2->title == "Melee, our way" && melee2->body == "No free parries." && melee2->editedBy == "House Rules" &&
                  melee2->parent == combat && s.ruleByKey(melee) == meleeId,
              "a replaced rule keeps its place and key, and says who changed it");
        // the replaced rule no longer shows its tables with a marker: they are listed under "Tables · Dragonbane Core" (one more rule)
        check(s.rules().size() == static_cast<size_t>(before) + 3 + (s.ruleByKey("core/rule/other-tables") ? 1 : 0), "replacing adds no rule; the other three are new");
        const SourceInfo* hs = melee2 ? s.source(melee2->sourceId) : nullptr;
        check(hs && hs->homebrew && hs->packId == "house", "the replaced rule now shows the homebrew source");
        check(core.rule(meleeId)->editedBy.empty() && core.rule(meleeId)->title != "Melee, our way", "the stores are independent: the base is as it was");

        // rules written as a tree: children inside their parent, ids from the names, the source inherited
        test::write(root + "/tree/manifest.yaml",
                    "{\"format\":1,\"id\":\"tree\",\"name\":\"Tree Rules\",\"sources\":[{\"key\":\"zine\",\"title\":\"The Zine\"},{\"key\":\"blog\",\"title\":\"The Blog\"}]}");
        test::write(root + "/tree/rules.yaml",
                    "{\"rules\":["
                    "{\"name\":\"Camping\",\"body\":\"Rest well.\",\"source\":\"zine\",\"page\":4,\"children\":["
                    "  {\"name\":\"Fires\",\"body\":\"Keep one.\",\"children\":[{\"name\":\"Kindling\",\"body\":\"Dry wood only.\"}]},"
                    "  {\"name\":\"Watches\",\"source\":\"blog\"},"
                    "  {\"body\":\"no name here\"},"
                    "  {\"id\":\"night\",\"name\":\"Night Shift\",\"parent\":\"core/rule/combat\",\"body\":\"the parent is the tree, not this\"}]},"
                    "{\"name\":\"Camping\",\"body\":\"a second one\"},"
                    "{\"name\":\"Melee, tree style\",\"replaces\":\"core/rule/melee-combat\",\"body\":\"New text.\",\"children\":[{\"name\":\"Grapples\",\"body\":\"Hold on.\"}]}"
                    "]}");
        ContentStore u;
        u.load({PackSpec{coreDir, true, true}, PackSpec{root + "/tree", false, true}});
        const PackInfo* tree = u.pack("tree");
        check(tree && tree->loaded && tree->rules == 8 && tree->warnings.size() == 1 && hasWarning(*tree, "has no \"name\""),
              "a tree of rules loads; a child without a name is skipped with a warning");
        const int camping = u.ruleByKey("tree/rule/camping");
        const RuleNode* camp = u.rule(camping);
        const int fires = u.ruleByKey("tree/rule/fires"), kindling = u.ruleByKey("tree/rule/kindling");
        check(camp && camp->parent == 0 && camp->level == 1 && u.rule(fires) && u.rule(fires)->parent == camping && u.rule(fires)->level == 2 &&
                  u.rule(kindling) && u.rule(kindling)->parent == fires && u.rule(kindling)->level == 3,
              "children go under the rule they are written in, as deep as needed");
        const SourceInfo* zine = camp ? u.source(camp->sourceId) : nullptr;
        check(zine && zine->key == "zine" && u.rule(kindling) && u.rule(kindling)->sourceId == camp->sourceId && u.rule(fires)->sourceId == camp->sourceId,
              "a child without a source has its parent's, all the way down");
        const RuleNode* watches = u.rule(u.ruleByKey("tree/rule/watches"));
        const SourceInfo* blog = watches ? u.source(watches->sourceId) : nullptr;
        check(blog && blog->key == "blog", "and a child can name another source of the pack");
        check(camp && camp->ref.valid() == false && camp->pageNote == "p.4", "a pack without a PDF gets a page note");
        const RuleNode* night = u.rule(u.ruleByKey("tree/rule/night"));
        check(night && night->parent == camping, "inside a tree, 'parent' is ignored: the place it is written wins");
        check(u.ruleByKey("tree/rule/camping-2") != 0 && u.rule(u.ruleByKey("tree/rule/camping-2"))->parent == 0, "two rules with the same name get different keys");
        const RuleNode* melee3 = u.rule(u.ruleByKey(melee));
        const RuleNode* grapples = u.rule(u.ruleByKey("tree/rule/grapples"));
        check(melee3 && melee3->body == "New text." && melee3->editedBy == "Tree Rules" && grapples && grapples->parent == meleeId && grapples->level == 3,
              "a replacing rule can bring children, which go below the replaced one");

        // tables written inside a rule; the ones of tables.yaml get a rule of their own
        test::write(root + "/tabs/manifest.yaml", "{\"format\":1,\"id\":\"tabs\",\"name\":\"Tab Pack\",\"sources\":[{\"key\":\"zine\",\"title\":\"The Zine\"}]}");
        test::write(root + "/tabs/rules.yaml",
                    "{\"rules\":[{\"name\":\"Foraging\",\"source\":\"zine\",\"body\":\"Find food.\",\"tables\":["
                    "{\"name\":\"Finds\",\"dice\":\"D6\",\"columns\":[\"FIND\"],\"rows\":[{\"roll\":\"1-3\",\"cells\":[\"Berries\"]},{\"roll\":\"4-6\",\"cells\":[\"Roots\"]}]},"
                    "{\"body\":\"no name\"}],"
                    "\"children\":[{\"name\":\"Fishing\",\"tables\":[{\"name\":\"Catch\",\"columns\":[\"FISH\",\"SIZE\"],\"rows\":[[\"Trout\",\"small\"]]}]}]}]}");
        test::write(root + "/tabs/tables.yaml",
                    "{\"tables\":[{\"name\":\"Loose Weather\",\"dice\":\"D4\",\"rows\":[\"Rain\",\"Sun\",\"Wind\",\"Fog\"]},"
                    "{\"name\":\"Hidden Roll\",\"browse\":false,\"role\":\"secret\",\"rows\":[[\"x\"]]}]}");
        ContentStore v;
        v.load({PackSpec{coreDir, true, true}, PackSpec{root + "/tabs", false, true}});
        const PackInfo* tabs = v.pack("tabs");
        check(tabs && tabs->loaded && tabs->counts[static_cast<int>(Kind::Table)] == 4 && tabs->warnings.size() == 1 && hasWarning(*tabs, "has no \"name\""),
              "tables inside rules load with the others; a nameless one is skipped with a warning");
        auto tableNamed = [&](const std::string& name) -> const DataTable* {
            for (const DataTable& t : v.packTables())
                if (t.title == name && t.key.starts_with("tabs/")) return &t;
            return nullptr;
        };
        const DataTable* finds = tableNamed("Finds");
        const int foraging = v.ruleByKey("tabs/rule/foraging");
        check(finds && foraging && finds->rule == foraging && v.tablesOfRule(foraging) == std::vector<int>{finds->id} && finds->dieSides() == 6 && finds->rowForRoll(5) == 1,
              "a table written in a rule belongs to it, dice and rows intact");
        const DataTable* catches = tableNamed("Catch");
        const int fishing = v.ruleByKey("tabs/rule/fishing");
        check(catches && fishing && catches->rule == fishing && catches->sourceId == v.rule(foraging)->sourceId && v.source(catches->sourceId)->key == "zine",
              "a table inside a child rule goes to the child, and takes the rule's source");
        const DataTable* loose = tableNamed("Loose Weather");
        const RuleNode* looseHome = loose ? v.rule(loose->rule) : nullptr;
        check(looseHome && looseHome->key == "tabs/rule/other-tables" && looseHome->title == "Tables · Tab Pack" && looseHome->parent == 0 && v.tablesOfRule(looseHome->id).size() == 1,
              "a table of tables.yaml is listed under a rule of its own: \"Tables · <pack>\"");
        const DataTable* hidden = tableNamed("Hidden Roll");
        check(hidden && hidden->rule == 0 && v.tableByRole("secret") == hidden, "a table that is not browsable is in no rule, and still serves its role");
        int homeless = 0;
        for (const DataTable& t : core.packTables()) {
            const RuleNode* home = core.rule(t.rule);
            bool listed = false;
            if (home)
                for (int id : core.tablesOfRule(home->id)) listed |= id == t.id;
            homeless += t.browse && t.rule != 0 && !listed;
        }
        check(homeless == 0 && core.ruleByKey("core/rule/other-tables") == 0, "every browsable table of the books is shown in some rule, or in the text that names it (no catch-all \"Tables\" rule is needed)");
        const Monster* goblin = monsterOf(core, "Goblin", "bestiary");
        check(goblin != nullptr, "Goblin exists in the Bestiary as a creature");

        // "see" points to other data; every other key of a rule is data for the program
        test::write(root + "/see/manifest.yaml", "{\"format\":1,\"id\":\"see\",\"name\":\"See Pack\"}");
        test::write(root + "/see/rules.yaml",
                    "{\"rules\":[{\"name\":\"Pick\",\"step\":\"3\",\"trained_skills\":6,\"optional\":true,\"attribute_mods\":{\"AGL\":1},"
                    "\"see\":[\"kin\",\"professions\",\"core/kin/human\",\"core/rule/melee-combat\",\"nowhere\",\"core/kin/nobody\",\"core/skill/languages\"],"
                    "\"body\":\"x\"},{\"name\":\"One\",\"see\":\"spells\",\"body\":\"y\"}]}");
        ContentStore w;
        w.load({PackSpec{coreDir, true, true}, PackSpec{root + "/see", false, true}});
        const RuleNode* pick = w.rule(w.ruleByKey("see/rule/pick"));
        check(pick && pick->prop("step") == "3" && pick->prop("trained_skills") == "6" && pick->prop("optional") == "true" && pick->prop("attribute_mods") == "{\"AGL\":1}" &&
                  pick->prop("body").empty() && pick->prop("name").empty(),
              "the other keys of a rule are kept as data: text and numbers as written, objects as their JSON, the known keys not among them");
        check(pick && pick->see.size() == 7 && w.rule(w.ruleByKey("see/rule/one"))->see == std::vector<std::string>{"spells"}, "a rule keeps its \"see\" (a list, or a single text)");
        const SeeTarget cat = w.seeTarget("kin"), ent = w.seeTarget("core/kin/human"), rul = w.seeTarget("core/rule/melee-combat"), none = w.seeTarget("nowhere");
        check(cat.type == SeeTarget::Type::Category && cat.kind == Kind::Kin && cat.label == "Kin (6)", "a category names a kind of entries, with how many there are");
        check(ent.type == SeeTarget::Type::Entry && ent.kind == Kind::Kin && ent.label == "Human" && ent.id == w.idByKey(Kind::Kin, "core/kin/human"), "an entry key finds the entry");
        check(rul.type == SeeTarget::Type::Rule && rul.id == meleeId && rul.label == "Melee Combat", "a rule key finds the rule");
        check(none.type == SeeTarget::Type::None && w.seeTarget("core/kin/nobody").type == SeeTarget::Type::None && w.seeTarget("").type == SeeTarget::Type::None, "what is not there points to nothing");
        const PackInfo* seePack = w.pack("see");
        check(seePack && seePack->loaded && seePack->warnings.size() == 2 && hasWarning(*seePack, "nowhere") && hasWarning(*seePack, "core/kin/nobody"), "a \"see\" that points to nothing is a warning");

        // weapons, armor and gear have no mosaic of their own: the book's own tables are gear.json's intro, its own category
        {
            const Intro& gi = core.introOf(Kind::Gear);
            check(gi.body.empty() && !gi.sections.empty() && gi.sections[0].title == "Supply",
                  "gear.yaml's intro (moved from the Gear chapter of Rules) starts with the Supply section and has no naked body");
            check(core.ruleByKey("core/rule/gear-equipment") == 0, "the Gear chapter no longer exists as a rule: it is gear.json's intro now");
            const SeeTarget w1 = core.seeTarget("weapons"), a1 = core.seeTarget("armor"), g1 = core.seeTarget("gear");
            check(w1.type == SeeTarget::Type::Category && w1.kind == Kind::Weapon && a1.type == SeeTarget::Type::Category && a1.kind == Kind::Armor &&
                      g1.type == SeeTarget::Type::Category && g1.kind == Kind::Gear,
                  "a \"see\" of weapons, armor or gear points at that category again (its module is Gear now, not a rule)");
        }

        // the whole Rules > Skills chapter moved into skills.yaml's intro (see below); nothing is left of it in Rules
        for (const char* key : {"core/rule/skills-2", "core/rule/roll-the-dice", "core/rule/boons-banes", "core/rule/opposed-rolls", "core/rule/the-core-skills"})
            check(core.ruleByKey(key) == 0, (std::string(key) + " no longer exists as a rule: it is part of Skills' intro now").c_str());

        // a data file's own "intro", shown above its mosaic
        check(!core.introOf(Kind::Ability).empty(), "abilities.json's intro (moved from the Skills chapter's \"Heroic Abilities\") is read");
        check(core.introOf(Kind::Kin).empty(), "a kind without an \"intro\" in its data file has none");
        test::write(root + "/intro/manifest.yaml", "{\"format\":1,\"id\":\"intro\",\"name\":\"Intro\"}");
        test::write(root + "/intro/spells.yaml", "{\"intro\":\"Homebrew magic works differently here.\",\"spells\":[{\"name\":\"Zap\",\"body\":\"x\"}]}");
        ContentStore ic;
        ic.load({PackSpec{coreDir, true, true}, PackSpec{root + "/intro", false, true}});
        check(ic.introOf(Kind::Spell).body == "Homebrew magic works differently here.", "a pack's \"intro\" for a kind with none yet is picked up");
        check(core.introOf(Kind::Skill).body.empty() && core.introOf(Kind::Skill).sections.size() >= 10,
              "skills.yaml's intro (moved from the Skills chapter of Rules) has named sections and no naked body");
        {
            const Intro& spi = core.introOf(Kind::Spell);
            const DataTable* mishaps = core.tableByName("Magical Mishaps");
            check(spi.body.empty() && spi.sections[0].title == "Intro" && spi.sections.size() >= 20 && mishaps && mishaps->dice == "D20",
                  "spells.yaml's intro (moved from the Magic chapter of Rules) has an Intro section, named sections and its Magical Mishaps table (magic.yaml, placed by the intro's marker)");
            for (const char* key : {"core/rule/magic-2", "core/rule/casting-spells", "core/rule/learning-magic", "core/rule/spell-list"})
                check(core.ruleByKey(key) == 0, (std::string(key) + " no longer exists as a rule: it is part of Spells' intro now").c_str());
        }
        {
            const Intro& mi = core.introOf(Kind::Monster);
            check(mi.body.empty() && mi.sections.size() >= 2,
                  "creatures.yaml's intro (moved from the Bestiary chapter of Rules) has named sections and no naked body");
            for (const char* key : {"core/rule/bestiary", "core/rule/ferocity", "core/rule/monster-attacks", "core/rule/common-animals"})
                check(core.ruleByKey(key) == 0, (std::string(key) + " no longer exists as a rule: it is part of Creatures' intro now").c_str());
            check(!core.tableByName("Common Animals") && monsterOf(core, "Cat", "rulebook"), "the Common Animals are creatures (a category of creatures.yaml), not a table of the intro");
        }
        test::write(root + "/introsecs/manifest.yaml", "{\"format\":1,\"id\":\"introsecs\",\"name\":\"Intro Sections\"}");
        test::write(root + "/introsecs/kin.yaml",
                    "{\"intro\":{\"body\":\"General kin text.\",\"sections\":[{\"name\":\"A Section\",\"body\":\"Section body.\"}]},\"kin\":[{\"name\":\"Homebrew Kin\"}]}");
        ContentStore is;
        is.load({PackSpec{coreDir, true, true}, PackSpec{root + "/introsecs", false, true}});
        const Intro& kinIntro = is.introOf(Kind::Kin);
        check(kinIntro.body == "General kin text." && kinIntro.sections.size() == 1 && kinIntro.sections[0].title == "A Section" &&
                  kinIntro.sections[0].body == "Section body.",
              "an \"intro\" written as an object (body + sections) is read the same way a rule's is");

        // tables that belong to a card
        test::write(root + "/cardtabs/manifest.yaml", "{\"format\":1,\"id\":\"cardtabs\",\"name\":\"Card Tables\"}");
        test::write(root + "/cardtabs/spells.yaml",
                    "{\"spells\":[{\"name\":\"Charm\",\"tables\":[{\"name\":\"Side effects\",\"dice\":\"D4\",\"rows\":[\"a\",\"b\",\"c\",\"d\"]},{\"rows\":[\"x\"]}]}]}");
        test::write(root + "/cardtabs/kin.yaml",
                    "[{\"name\":\"Sprite\",\"tables\":[{\"name\":\"Sprite: Names\",\"dice\":\"D2\",\"columns\":[\"NAME\"],\"rows\":[{\"roll\":\"1\",\"cells\":[\"Pip\"]},{\"roll\":\"2\",\"cells\":[\"Pop\"]}]}]},"
                    "{\"name\":\"Pixie\",\"names\":[\"Own\"],\"tables\":[{\"name\":\"Pixie: Names\",\"rows\":[[\"Table\"]]}]}]");
        ContentStore x;
        x.load({PackSpec{coreDir, true, true}, PackSpec{root + "/cardtabs", false, true}});
        const PackInfo* ct = x.pack("cardtabs");
        const Entry* charm = x.findByName(Kind::Spell, "Charm");
        check(ct && ct->loaded && ct->warnings.size() == 1 && hasWarning(*ct, "has no \"name\"") && charm && charm->tables.size() == 1 && charm->tables[0].title == "Side effects" &&
                  charm->tables[0].dieSides() == 4 && charm->tables[0].rows.size() == 4 && charm->tables[0].key == charm->key + "#1",
              "any card can carry tables; one without a name is skipped with a warning");
        const Entry* sprite = x.findByName(Kind::Kin, "Sprite");
        const Entry* pixie = x.findByName(Kind::Kin, "Pixie");
        check(sprite && sprite->list("names") == std::vector<std::string>{"Pip", "Pop"} && pixie && pixie->list("names") == std::vector<std::string>{"Own"},
              "a kin without a list of names takes it from its table; one that writes its own list keeps it");

        // a card can be replaced too, in place, like a rule ("Generate Kin" > "Edit" writes this)
        const std::string humanKey = core.entry(Kind::Kin, core.idByKey(Kind::Kin, "core/kin/human"))->key;
        test::write(root + "/custom-kin/kin.yaml",
                    "{\"name\":\"Custom Kin\",\"kin\":[{\"name\":\"Homebrew Orc\",\"movement\":8,\"innate_abilities\":[\"Tough\"]},"
                    "{\"name\":\"Human\",\"replaces\":\"" +
                        humanKey + "\",\"description\":\"Reskinned.\",\"movement\":12,\"innate_abilities\":[\"Adaptive\",\"Brave\"],\"image\":\"images/human.png\"}]}");
        test::write(root + "/custom-kin/images/human.png", "not a real png, just needs to exist");
        ContentStore cx;
        cx.load({PackSpec{coreDir, true, true}, PackSpec{root + "/custom-kin", false, true}});
        const Entry* orc = cx.findByName(Kind::Kin, "Homebrew Orc");
        check(orc && orc->key == "custom-kin/kin/homebrew-orc" && orc->prop("movement") == "8" && orc->list("innate_abilities") == std::vector<std::string>{"Tough"},
              "a new custom kin gets its own key in its own pack");
        const int humanId = cx.idByKey(Kind::Kin, humanKey);
        const Entry* editedHuman = cx.entry(Kind::Kin, humanId);
        check(editedHuman && editedHuman->key == humanKey && editedHuman->body.starts_with("Reskinned.") && editedHuman->prop("movement") == "12" &&
                  editedHuman->list("innate_abilities") == (std::vector<std::string>{"Adaptive", "Brave"}) && editedHuman->editedBy == "Custom Kin" &&
                  !editedHuman->image.empty() && editedHuman->image.ends_with("images/human.png"),
              "replacing a card keeps its key and id but takes the new pack's text, picture and \"Changed by\" (its body still gets its "
              "innate abilities' text appended after, like any kin's)");
        check(cx.count(Kind::Kin) == core.count(Kind::Kin) + 1, "replacing a card does not add a new one, only the brand-new kin does");

        // the weapons, the armor and the gear share one file, equipment.yaml; a pack with the old file per kind loads the same
        test::write(root + "/equip/manifest.yaml", "{\"format\":1,\"id\":\"equip\",\"name\":\"Equip\"}");
        test::write(root + "/equip/equipment.yaml",
                    "{\"format\":1,\"weapons\":[{\"name\":\"Test Axe\",\"kind\":\"melee\",\"damage\":\"D8\",\"cost\":\"5 gold\"}],"
                    "\"armor\":[{\"name\":\"Test Plate\",\"slot\":\"armor\",\"armor_rating\":\"3\"},{\"name\":\"Test Cap\",\"slot\":\"helmet\",\"armor_rating\":\"1\"}],"
                    "\"gear\":[{\"name\":\"Test Rope\",\"category\":\"Tools\",\"cost\":\"1 silver\"}]}");
        test::write(root + "/equip-old/manifest.yaml", "{\"format\":1,\"id\":\"equip-old\",\"name\":\"Equip Old\"}");
        test::write(root + "/equip-old/weapons.yaml", "{\"format\":1,\"weapons\":[{\"name\":\"Old Axe\",\"kind\":\"melee\",\"damage\":\"D6\"}]}");
        test::write(root + "/equip-old/gear.yaml", "[{\"name\":\"Old Rope\",\"category\":\"Tools\"}]");
        ContentStore eq;
        eq.load({PackSpec{coreDir, true, true}, PackSpec{root + "/equip", false, true}, PackSpec{root + "/equip-old", false, true}});
        const Entry* newAxe = eq.findByName(Kind::Weapon, "Test Axe");
        const Entry* newPlate = eq.findByName(Kind::Armor, "Test Plate");
        const Entry* newCap = eq.findByName(Kind::Armor, "Test Cap");
        const Entry* newRope = eq.findByName(Kind::Gear, "Test Rope");
        check(newAxe && newAxe->key == "equip/weapon/test-axe" && newAxe->prop("damage") == "D8" && newPlate && newPlate->key == "equip/armor/test-plate" && newPlate->prop("slot") == "armor" &&
                  newCap && newCap->prop("slot") == "helmet" && newRope && newRope->key == "equip/gear/test-rope" && newRope->prop("category") == "Tools",
              "equipment.yaml holds the weapons, the armor and the gear, each in its own list");
        check(eq.findByName(Kind::Weapon, "Old Axe") && eq.findByName(Kind::Gear, "Old Rope") && eq.count(Kind::Weapon) == core.count(Kind::Weapon) + 2 && eq.count(Kind::Armor) == core.count(Kind::Armor) + 2 &&
                  eq.count(Kind::Gear) == core.count(Kind::Gear) + 2,
              "a pack with one file per kind (the old way) loads the same, next to one with equipment.yaml");

        // entities that leave out their "category" take the name of their file
        test::write(root + "/mood/manifest.yaml", "{\"format\":1,\"id\":\"mood\",\"name\":\"Mood\"}");
        test::write(root + "/mood/pub-fights.yaml",
                    "format: 1\nrollable:\n  - Pub Fights\nentities:\n  - name: Bar stool\n  - name: Broken bottle\n    category: Other\n  - name: Tankard\n");
        test::write(root + "/mood/bar-brawls.yaml", "kind: brawl\nsource: tome\ncategory: Brawls\nrollable:\n  - Brawls\nentities:\n  - name: Headbutt\n  - name: Shove\n    kind: move\n");
        ContentStore mood;
        mood.load({PackSpec{coreDir, true, true}, PackSpec{root + "/mood", false, true}});
        const DataTable* pubFights = nullptr;
        const DataTable* other = nullptr;
        for (const DataTable& tb : mood.packTables()) {
            if (tb.title == "Pub Fights") pubFights = &tb;
            if (tb.title == "Other") other = &tb;
        }
        const DataTable* brawls = nullptr;
        for (const DataTable& tb : mood.packTables())
            if (tb.title == "Brawls") brawls = &tb;
        check(brawls && brawls->rows.size() == 2 && brawls->dice == "D2" && brawls->role.empty() == false && brawls->role == "brawl" && brawls->columns.front() == "BRAWL",
              "a file of entities may say its kind and category once, at its top; an entity that writes its own keeps it");
        check(pubFights && pubFights->rows.size() == 2 && pubFights->rows[0].cells[0] == "Bar stool" && pubFights->dice == "D2" && other && other->rows.size() == 1,
              "entities with no category take the name of their file (pub-fights.yaml -> Pub Fights), one with its own category keeps it");

        // what the GM page writes has its keys quoted (JSON): a file of entities written that way loads like one written in YAML
        test::write(root + "/mood/hunting.yaml", "{\"kind\": \"animal\", \"rollable\": [\"Hunting\"], \"entities\": [{\"name\": \"Snow Hare\", \"fields\": {\"RATIONS\": \"1\"}}]}");
        ContentStore quoted;
        quoted.load({PackSpec{coreDir, true, true}, PackSpec{root + "/mood", false, true}});
        const DataTable* hares = nullptr;
        for (const DataTable& tb : quoted.packTables())
            if (tb.title == "Hunting") hares = &tb;
        check(hares && hares->rows.size() == 1 && hares->rows[0].cells[0] == "Snow Hare", "a file of entities with quoted keys (what the GM page writes) is loaded as a table");

        // a pack that fails to load leaves the rules of the others alone, and an off pack changes nothing
        test::write(root + "/broken/manifest.yaml", "{\"format\":1,\"id\":\"broken-rules\",\"name\":\"Broken\"}");
        test::write(root + "/broken/spells.yaml", "{ nope");
        test::write(root + "/broken/rules.yaml", "[{\"name\":\"Never\",\"body\":\"x\",\"replaces\":\"core/rule/melee-combat\"}]");
        ContentStore t;
        t.load({PackSpec{coreDir, true, true}, PackSpec{root + "/broken", false, true}, PackSpec{root + "/house", false, false}});
        check(t.pack("broken-rules") && !t.pack("broken-rules")->loaded && t.rule(t.ruleByKey(melee)) && t.rule(t.ruleByKey(melee))->editedBy.empty() &&
                  t.rules().size() == core.rules().size(),
              "a broken pack replaces nothing, and a pack that is off adds nothing");
    }

    // ------------------------------------------------------------------------------- packs without a manifest.yaml
    {
        const std::string root = test::scratch("nomanifest");
        removeTree(root);
        test::write(root + "/my-tome/spells.yaml", "{\"name\":\"My Tome\",\"author\":\"Me\",\"version\":\"2\",\"spells\":[{\"name\":\"Zap\",\"page\":12,\"printed_page\":99}]}");
        test::write(root + "/plain/kin.yaml", "[{\"name\":\"Gnome\"}]");
        test::write(root + "/Bad Name/kin.yaml", "[{\"name\":\"Nope\"}]");
        test::write(root + "/empty/readme.txt", "x");
        test::write(root + "/both/manifest.yaml", "{\"format\":1,\"id\":\"both\",\"name\":\"From Manifest\"}");
        test::write(root + "/both/spells.yaml", "{\"name\":\"From Header\",\"spells\":[{\"name\":\"Puff\"}]}");
        test::write(root + "/late/kin.yaml", "[{\"name\":\"Pixie\"}]");                                   // no header here...
        test::write(root + "/late/skills.yaml", "{\"name\":\"Late Header\",\"skills\":[{\"name\":\"Sneak\"}]}");   // ...it is in the next file
        ContentStore s;
        s.load({PackSpec{coreDir, true, true}, PackSpec{root + "/my-tome", false, true}, PackSpec{root + "/plain", false, true}, PackSpec{root + "/Bad Name", false, true},
                PackSpec{root + "/empty", false, true}, PackSpec{root + "/both", false, true}, PackSpec{root + "/late", false, true}});
        const PackInfo* tome = s.pack("my-tome");
        check(tome && tome->loaded && tome->name == "My Tome" && tome->author == "Me" && tome->version == "2" && s.findByName(Kind::Spell, "Zap"),
              "a pack with no manifest.yaml: its id is its folder's name and its description is the header of its data file");
        const Entry* zap = s.findByName(Kind::Spell, "Zap");
        check(zap && zap->pageNote == "p.12" && !zap->ref.valid(), "an entry says its page once, with \"page\": a printed_page written next to it is not used");
        const PackInfo* plain = s.pack("plain");
        check(plain && plain->loaded && plain->name == "plain" && s.findByName(Kind::Kin, "Gnome"), "with no header either, the name is the id");
        const PackInfo* late = s.pack("late");
        check(late && late->loaded && late->name == "Late Header" && s.findByName(Kind::Kin, "Pixie"), "the header can be in any of the data files: the first one that has it counts");
        const PackInfo* both = s.pack("both");
        check(both && both->name == "From Manifest" && s.findByName(Kind::Spell, "Puff"), "a manifest.yaml, when there is one, wins over a header");
        bool badName = false, empty = false;
        for (const PackInfo& p : s.packs()) {
            badName |= p.dir.contains("Bad Name") && !p.loaded && p.error.contains("manifest.yaml") && p.error.contains("folder name");
            empty |= p.dir.contains("empty") && !p.loaded && p.error.contains("manifest.yaml");
        }
        check(badName, "with no manifest.yaml, a folder name that is not a valid id is explained");
        check(empty, "a folder with no manifest.yaml and no data file is not a pack");
        check(looksLikePack(root + "/my-tome") && looksLikePack(root + "/both") && !looksLikePack(root + "/empty"), "looksLikePack: a manifest.yaml or any data file");
        PackManager pm(coreDir, root);
        std::set<std::string> found;
        for (const PackSpec& spec : pm.specs({})) found.insert(spec.dir.substr(spec.dir.find_last_of('/') + 1));
        check(found.count("my-tome") && found.count("plain") && found.count("both") && !found.count("empty"), "a folder of the user's packs counts as a pack with or without manifest.yaml");
    }

    // ---------------------------------------------------------------------------- bad packs
    {
        const std::string root = test::scratch("badpacks");
        removeTree(root);
        auto manifest = [](const std::string& id) { return "{\"format\":1,\"id\":\"" + id + "\",\"name\":\"" + id + "\"}"; };
        test::write(root + "/badjson/manifest.yaml", manifest("badjson"));
        test::write(root + "/badjson/spells.yaml", "{\"spells\": [ {\"name\": \"Oops\" ");
        test::write(root + "/nonames/manifest.yaml", manifest("nonames"));
        test::write(root + "/nonames/spells.yaml", "{\"spells\":[{\"school\":\"x\"},{\"name\":\"Fine\",\"description\":\"ok\"},5]}");
        test::write(root + "/dupes/manifest.yaml", manifest("dupes"));
        test::write(root + "/dupes/spells.yaml", "[{\"id\":\"a\",\"name\":\"One\"},{\"id\":\"a\",\"name\":\"Two\"}]");
        test::write(root + "/paths/manifest.yaml", manifest("paths"));
        test::write(root + "/paths/creatures.yaml",
                    "{\"creatures\":[{\"name\":\"Sneaky\",\"image\":\"../../secret.png\"},{\"name\":\"Lost\",\"image\":\"images/none.png\"},"
                    "{\"name\":\"Abs\",\"image\":\"C:/Windows/x.png\"}]}");
        test::write(root + "/newer/manifest.yaml", "{\"format\":99,\"id\":\"newer\",\"name\":\"n\"}");
        test::write(root + "/badid/manifest.yaml", manifest("Bad Id!"));
        test::write(root + "/nomani/readme.txt", "x");
        test::write(root + "/wrongshape/manifest.yaml", manifest("wrongshape"));
        test::write(root + "/wrongshape/spells.yaml", "{\"spells\": \"not a list\"}");
        test::write(root + "/twin1/manifest.yaml", manifest("twin"));
        test::write(root + "/twin1/spells.yaml", "[{\"name\":\"First twin\"}]");
        test::write(root + "/twin2/manifest.yaml", manifest("twin"));
        test::write(root + "/twin2/spells.yaml", "[{\"name\":\"Second twin\"}]");
        test::write(root + "/bom/manifest.yaml", "\xEF\xBB\xBF" + manifest("bom"));
        test::write(root + "/bom/spells.yaml", "\xEF\xBB\xBF# comments are fine\n[{\"name\":\"With BOM\"}]");

        ContentStore s;
        std::vector<PackSpec> specs = {{coreDir, true, true}};
        for (const char* n : {"badjson", "nonames", "dupes", "paths", "newer", "badid", "nomani", "wrongshape", "twin1", "twin2", "bom"})
            specs.push_back({root + "/" + n, false, true});
        s.load(specs);

        const PackInfo* badjson = s.pack("badjson");
        check(badjson && !badjson->loaded && badjson->error.contains("spells.yaml") && s.findByName(Kind::Spell, "Oops") == nullptr,
              "broken JSON: the pack is rejected, the error names the file");
        check(s.pack("core") && s.pack("core")->loaded && s.count(Kind::Spell) >= 66, "a broken pack does not touch the others");
        const PackInfo* nonames = s.pack("nonames");
        check(nonames && nonames->loaded && nonames->counts[static_cast<int>(Kind::Spell)] == 1 && nonames->warnings.size() == 2 &&
                  s.findByName(Kind::Spell, "Fine"),
              "entries without a name are skipped with a warning, the rest loads");
        const PackInfo* dupes = s.pack("dupes");
        check(dupes && dupes->loaded && dupes->counts[static_cast<int>(Kind::Spell)] == 2 && hasWarning(*dupes, "used twice") &&
                  s.findByName(Kind::Spell, "Two")->key == "dupes/spell/a-2",
              "duplicate ids are made unique and reported");
        const PackInfo* paths = s.pack("paths");
        const Monster* sneaky = monsterOf(s, "Sneaky", "paths");
        check(paths && paths->loaded && sneaky && sneaky->image.empty() && hasWarning(*paths, "inside the pack folder") && hasWarning(*paths, "not found"),
              "image paths that escape the pack (or do not exist) are ignored with a warning");
        check(monsterOf(s, "Abs", "paths") && monsterOf(s, "Abs", "paths")->image.empty(), "absolute image paths are ignored");
        bool newer = false;
        for (const PackInfo& p : s.packs()) newer |= (p.dir.contains("newer") && !p.loaded && p.error.contains("newer version"));
        check(newer, "a pack from a newer format is refused");
        const PackInfo* badid = s.pack("Bad Id!");
        check(badid == nullptr || !badid->loaded, "invalid pack ids are refused");
        bool anyBadId = false;
        for (const PackInfo& p : s.packs()) anyBadId |= (p.dir.contains("badid") && !p.loaded && !p.error.empty());
        check(anyBadId, "the invalid id is explained");
        bool noMani = false;
        for (const PackInfo& p : s.packs()) noMani |= (p.dir.contains("nomani") && !p.loaded && p.error.contains("manifest.yaml"));
        check(noMani, "a folder without manifest.yaml is reported");
        const PackInfo* shape = s.pack("wrongshape");
        check(shape && !shape->loaded && shape->error.contains("expected a list"), "a file of the wrong shape is refused");
        check(s.findByName(Kind::Spell, "First twin") && !s.findByName(Kind::Spell, "Second twin"), "a second pack with the same id is refused");
        check(s.findByName(Kind::Spell, "With BOM"), "UTF-8 BOM and # comments are accepted");
    }

    // -------------------------------------------------------------------------------- importing
    {
        const std::string userDir = test::scratch("userpacks");
        removeTree(userDir);
        PackManager pm(coreDir, userDir);
        const std::string fixtures = test::sourceDir() + "/tests/fixtures";

        ImportResult r = pm.import(example);
        check(r.ok && r.packId == "frostmarch" && !r.replaced && r.entries > 10, "import a folder: " + r.message);
        check(test::exists(userDir + "/frostmarch/manifest.yaml") && test::exists(userDir + "/frostmarch/images/frost-wight.png"),
              "the pack (with its images) is copied to the user's folder");
        r = pm.import(example);
        check(r.ok && r.replaced, "importing the same pack again updates it");
        const size_t withBooks = PackManager(coreDir, "").specs({}).size();      // Core and the packs that come with the books (an adventure)
        auto specs = pm.specs({});
        check(specs.size() == withBooks + 1 && specs[0].core && specs[0].dir.ends_with("core") && specs.back().dir.contains("frostmarch") && specs.back().enabled,
              "installed packs are listed after Core (and the packs of the books)");
        specs = pm.specs({"frostmarch"});
        check(specs.size() == withBooks + 1 && !specs.back().enabled, "a disabled pack id switches its spec off");

        {   // a pack that comes with the books (an adventure, next to Core) loads like the user's: it can be switched off, and one of the user's with its name replaces it
            const std::string books = userDir + "-books";
            removeTree(books);
            test::write(books + "/core/manifest.yaml", "{\"format\":1,\"id\":\"core\",\"name\":\"Core\"}");
            test::write(books + "/tale/manifest.yaml", "{\"format\":1,\"id\":\"tale\",\"name\":\"Tale\"}");
            test::write(books + "/notes.txt", "not a pack");
            PackManager bm(books + "/core", userDir);
            auto bs = bm.specs({});
            check(bs.size() == 3 && bs[0].core && bs[1].dir.ends_with("/tale") && bs[1].enabled && bs[2].dir.contains("frostmarch"), "the packs of the books are listed after Core, before the user's");
            bs = bm.specs({"tale"});
            check(bs.size() == 3 && !bs[1].enabled, "a pack of the books can be switched off");
            test::write(userDir + "/tale/manifest.yaml", "{\"format\":1,\"id\":\"tale\",\"name\":\"My Tale\"}");
            bs = bm.specs({});
            int tales = 0;
            bool fromUser = false;
            for (const PackSpec& s : bs)
                if (s.dir.ends_with("/tale")) {
                    ++tales;
                    fromUser = s.dir.rfind(userDir, 0) == 0;
                }
            check(tales == 1 && fromUser, "a pack of the user's with the same name takes the place of the book's");
            removeTree(userDir + "/tale");
            removeTree(books);
        }

        {   // the app's own pack ("custom") loads LAST, so its "replaces" finds a card of any pack, whatever the folder order
            test::write(userDir + "/custom-kin/kin.yaml", "{\"format\":1,\"name\":\"Custom Kin\",\"kin\":[{\"name\":\"Cat People\"}]}");
            test::write(userDir + "/custom/kin.yaml",
                        "{\"format\":1,\"name\":\"My Homebrew\",\"kin\":[{\"name\":\"Cat Folk\",\"replaces\":\"custom-kin/kin/cat-people\"}]}");
            specs = pm.specs({});
            check(specs.size() == withBooks + 3 && specs.back().dir.ends_with("/custom"), "the app's own pack is listed last, after \"custom-kin\"");
            ContentStore u;
            u.load(specs);
            const Entry* cat = u.findByName(Kind::Kin, "Cat Folk");
            check(cat && cat->key == "custom-kin/kin/cat-people" && cat->editedBy == "My Homebrew" && !u.findByName(Kind::Kin, "Cat People"),
                  "an edit saved in \"custom\" replaces a card of \"custom-kin\" (it loads after it)");
            check(u.packs().back().warnings.empty(), "...with no warning");
            check(slugOf("Frog People!") == "frog-people" && slugOf("  Cat -- People ") == "cat-people", "slugOf: what a card's key is made of");
        }

        r = pm.import(fixtures + "/frostmarch-tales.zip");
        check(r.ok && r.replaced && r.packId == "frostmarch", "import a .zip that holds the pack folder: " + r.message);
        r = pm.import(fixtures + "/frostmarch-flat.zip");
        check(r.ok && r.packId == "frostmarch", "import a .zip with manifest.yaml at its top: " + r.message);
        check(test::exists(userDir + "/frostmarch/images/frost-wight.png"), "images are unpacked from the zip");

        const size_t before = pm.specs({}).size();
        SDL_RemovePath((userDir + "/../evil.json").c_str());          // (another test may have left a file there)
        r = pm.import(fixtures + "/evil.zip");
        check(!r.ok && r.message.contains("unsafe"), "a zip with ../ paths is refused: " + r.message);
        check(!test::exists(userDir + "/evil.json") && !test::exists(userDir + "/../evil.json") && pm.specs({}).size() == before,
              "nothing escaped the install folder, nothing was installed");
        r = pm.import(fixtures + "/no-manifest.zip");
        check(!r.ok && r.message.contains("manifest.yaml"), "a zip without manifest.yaml is refused");
        r = pm.import(userDir + "/nowhere");
        check(!r.ok, "a path that does not exist is refused");
        r = pm.import(test::sourceDir() + "/README.md");
        check(!r.ok, "a file that is not a zip is refused");

        const std::string reserved = test::scratch("reserved");
        removeTree(reserved);
        test::write(reserved + "/manifest.yaml", "{\"format\":1,\"id\":\"core\",\"name\":\"Fake core\"}");
        r = pm.import(reserved);
        check(!r.ok && r.message.contains("reserved"), "the id 'core' cannot be taken over");

        const std::string broken = test::scratch("brokenimport");
        removeTree(broken);
        test::write(broken + "/manifest.yaml", "{\"format\":1,\"id\":\"broken-one\",\"name\":\"Broken\"}");
        test::write(broken + "/kin.yaml", "{ nope");
        r = pm.import(broken);
        check(!r.ok && !test::exists(userDir + "/broken-one") && r.message.contains("kin.yaml"), "a pack that does not load is not installed: " + r.message);

        std::string why;
        check(!pm.remove("core", &why) && !pm.remove("../x", &why) && !pm.remove("nothere", &why),
              "the built-in packs and odd ids cannot be removed");
        check(pm.remove("frostmarch", &why) && !test::exists(userDir + "/frostmarch"), "an installed pack can be removed");

        check(isSafeArchivePath("images/a.png") && !isSafeArchivePath("../a") && !isSafeArchivePath("/a") && !isSafeArchivePath("a/../../b") &&
                  !isSafeArchivePath("C:/a") && !isSafeArchivePath(""),
              "archive path check");
    }

    // ------------------------------------------------------------------- editing packs while the app is open
    {
        const std::string root = test::scratch("livepack");
        removeTree(root);
        const std::string dir = root + "/tome";
        test::write(dir + "/manifest.yaml", "{\"format\":1,\"id\":\"tome\",\"name\":\"Tome\"}");
        test::write(dir + "/kin.yaml", "[]");
        test::write(dir + "/images/a.png", "x");
        const std::vector<PackSpec> on = {PackSpec{coreDir, true, true}, PackSpec{dir, false, true}};
        const std::string before = packSignature(on);
        check(!before.empty() && before == packSignature(on), "a pack that did not change has the same signature");

        test::write(dir + "/kin.yaml", "[{\"name\": \"Elf\"}]");
        const std::string edited = packSignature(on);
        check(edited != before, "editing a pack's file changes the signature");
        test::write(dir + "/spells.yaml", "[]");
        check(packSignature(on) != edited, "so does a file that was not there");
        const std::string withSpells = packSignature(on);
        test::write(dir + "/images/b.png", "yy");
        check(packSignature(on) != withSpells, "and a picture added to a homebrew pack");
        const std::string withArt = packSignature(on);
        check(packSignature({PackSpec{coreDir, true, true}, PackSpec{dir, false, false}}) != withArt, "and switching the pack off");
        check(packSignature({PackSpec{coreDir, true, true}}) != withArt, "and the pack going away");
        removeTree(root);
    }

    // ------------------------------------------------------------------- translations (i18n.h): the books read in Spanish
    {
        check(i18n::normalize("es-AR") == "es" && i18n::normalize("fr") == "en", "a language the app has, else English");
        const i18n::Texts csv = i18n::parseCsv("\xEF\xBB\xBF" "key,text\r\nA,Plain\r\nB,\"With, comma and \"\"quotes\"\"\"\r\nC,\"Two\nlines\"\r\n\r\n,orphan\r\nD\r\nA,Again\r\n#E,note\r\n");
        check(csv.size() == 4 && csv.at("A") == "Again" && csv.at("B") == "With, comma and \"quotes\"" && csv.at("C") == "Two\nlines" && csv.at("D").empty() && !csv.count("key") && !csv.count("#E"),
              "a localization file is a CSV: a BOM, a header, quotes, commas and line breaks inside a text, the last row of a key wins, rows without a key are skipped");
        // the overlay: objects key by key, a list matched by "en" or "id", "fields" replaced, a renamed name keeps its English
        json base = json::parse(R"({"name":"Frost","category":"Magic","items":[{"name":"A","x":1},{"id":"b","x":2}],"fields":{"HP":"10","Armor":"2"}})");
        i18n::mergeOverlay(base, json::parse(R"({"name":"Congelar","category":"Magia","items":[{"id":"b","x":3},{"en":"A","name":"Á"}],"fields":{"PG":"10"}})"));
        check(base["name"] == "Congelar" && base["_key"] == "Frost" && base["_category_key"] == "Magic", "a translated name and category keep their English");
        check(base["items"][0]["name"] == "Á" && base["items"][0]["_key"] == "A" && base["items"][0]["x"] == 1 && base["items"][1]["x"] == 3,
              "a list of objects is matched by its English name or its id, not by position");
        check(base["fields"].size() == 1 && base["fields"].contains("PG"), "a creature's fields are replaced whole");

        ContentStore es;
        es.load({PackSpec{coreDir, true, true}}, "es", &core);
        check(es.language() == "es" && es.packs()[0].loaded && es.packs()[0].error.empty(), "Core loads in Spanish: " + es.packs()[0].error);
        check(es.packs()[0].name == "Dragonbane básico", "the pack's name comes from its translated manifest");
        for (const Kind k : {Kind::Spell, Kind::Skill, Kind::Kin, Kind::Profession, Kind::Ability})
            check(es.count(k) == core.count(k), std::string("as many cards of each kind in Spanish as in English (kind ") + std::to_string(static_cast<int>(k)) + ")");
        check(es.monsters().size() == core.monsters().size(), "and as many creatures");
        bool sameKeys = true, translated = false;
        for (const Entry& e : core.entries(Kind::Spell)) {
            const Entry* other = sameEntry(es, e);
            sameKeys &= other != nullptr;
            translated |= other && other->title != e.title;
        }
        for (const Monster& m : core.monsters()) sameKeys &= sameMonster(es, m) != nullptr;
        check(sameKeys, "every card and creature keeps its English key in Spanish (saved characters and encounters still find them)");
        check(translated, "and their names are in Spanish");
        const Entry* frost = core.findByName(Kind::Spell, "Frost");
        const Entry* congelar = frost ? sameEntry(es, *frost) : nullptr;
        check(congelar && congelar->title == "Congelar", "Frost is Congelar");

        // the attributes: ids in the data, words from the localization files (i18n/<lang>.csv), the rulebook's tables made from them
        const auto row = [](const DataTable* t, size_t i) { return t && i < t->rows.size() ? t->rows[i].cells : std::vector<std::string>(); };
        const std::string dash = "\xE2\x80\x93", em = "\xE2\x80\x94";
        const DataTable *enAttrs = core.tableByName("Attributes"), *enMove = core.tableByName("Movement modifier"), *enBonus = core.tableByName("Damage Bonus"), *enChance = core.tableByName("Base Chance");
        check(enAttrs && enAttrs->columns == std::vector<std::string>{"ATTRIBUTE", "ABBREVIATION", "DESCRIPTION"} && row(enAttrs, 0) == std::vector<std::string>{"Strength", "STR", "Raw muscle power."} &&
                  enAttrs->rows.size() == 6 && enAttrs->key == "core/table/attributes",
              "the table of attributes is made from the data: the columns, a row for each, and its key as before");
        check(enMove && enMove->columns == std::vector<std::string>{"ATTRIBUTE / RANGE", "MODIFIER"} && enMove->rows.size() == 4 && row(enMove, 0) == std::vector<std::string>{"AGL 1" + dash + "6", dash + "4"} &&
                  row(enMove, 3) == std::vector<std::string>{"AGL 16" + dash + "18", "+4"},
              "the movement modifier table: a label for each range (with the attribute's short form in it) and the value, signed");
        check(enBonus && enBonus->columns == std::vector<std::string>{"STR/AGL", "DAMAGE BONUS"} && row(enBonus, 0) == std::vector<std::string>{"\xE2\x89\xA4" "12", em} &&
                  row(enBonus, 1) == std::vector<std::string>{"13" + dash + "16", "+D4"} && row(enBonus, 2) == std::vector<std::string>{"17+", "+D6"},
              "the damage bonus table: the header lists the attributes it is for, none is a dash");
        check(enChance && enChance->columns == std::vector<std::string>{"ATTRIBUTE", "BASE CHANCE"} && enChance->rows.size() == 5 && row(enChance, 4) == std::vector<std::string>{"16" + dash + "18", "7"},
              "the base chance table");
        const DataTable *esAttrs = es.tableByName("Atributos"), *esMove = es.tableByName("Modificador de movimiento"), *esBonus = es.tableByName("Bonificador al daño"), *esChance = es.tableByName("Nivel inicial");
        check(esAttrs && esAttrs->columns == std::vector<std::string>{"ATRIBUTO", "ABREVIATURA", "DESCRIPCIÓN"} && row(esAttrs, 0) == std::vector<std::string>{"Fuerza", "FUE", "Potencia muscular pura."} &&
                  esAttrs->key == enAttrs->key && es.tableByName("Attributes") == esAttrs,
              "the same tables in Spanish: their words from es.csv, the key and the English name (what links use) unchanged");
        check(esMove && esMove->columns == std::vector<std::string>{"ATRIBUTO / ALCANCE", "MODIFICADOR"} && row(esMove, 0) == std::vector<std::string>{"AGI 1" + dash + "6", dash + "4"} &&
                  esBonus && esBonus->columns == std::vector<std::string>{"FUE/AGI", "BONIFICADOR AL DAÑO"} && row(esBonus, 0) == std::vector<std::string>{"12 o menos", em} &&
                  row(esBonus, 2) == std::vector<std::string>{"17 o más", "+D6"} && esChance && row(esChance, 0) == std::vector<std::string>{"1 a 5", "3"},
              "(the movement, damage bonus and base chance tables, with the abbreviations of the language)");
        check(es.attributeAbbr("willpower") == "VOL" && es.attributeName("willpower") == "Voluntad" && es.attributes().attributes().size() == 6 && core.text("LOC_NOT_THERE") == "LOC_NOT_THERE",
              "an attribute's words in each language; a key nobody wrote shows itself");
        const Entry* axes = core.findByName(Kind::Skill, "Axes");
        const Entry* axesEs = axes ? sameEntry(es, *axes) : nullptr;
        bool cardShows = false;
        if (axesEs)
            for (const Field& f : axesEs->fields) cardShows |= f.value == "FUE";
        check(axes && axes->prop("attribute") == "strength" && cardShows, "a skill stores its attribute by id and its card shows the short form of the language");
        const Entry* weapons = core.findByName(Kind::Skill, "Weapon Skills");
        check(weapons && weapons->prop("attribute").empty() && weapons->list("attributes") == std::vector<std::string>{"strength", "agility"}, "a skill of several attributes lists them and has none of its own");

        // the adventure: every part of the translation is a part of the English book, the English ids untouched
        const std::string vale = dataDir + "/adventures/mistyvale";
        if (test::exists(vale + "/adventure.yaml")) {
            const auto en = i18n::loadLocalized(vale, "adventure.yaml", "en"), sp = i18n::loadLocalized(vale, "adventure.yaml", "es");
            check(en && sp && (*sp)["title"] == "El Valle Brumoso" && (*en)["title"] == "The Misty Vale", "the adventure's title in each language");
            std::set<std::string> enIds, spIds;
            std::function<void(const json&, std::set<std::string>&)> walk = [&](const json& nodes, std::set<std::string>& ids) {
                for (const json& n : nodes) {
                    ids.insert(n.value("id", ""));
                    if (n.contains("sections")) walk(n["sections"], ids);
                }
            };
            walk((*en)["chapters"], enIds);
            walk((*sp)["chapters"], spIds);
            check(enIds == spIds && enIds.size() > 300, "the Spanish adventure has the same parts, with the same ids, as the English");
            check((*sp)["chapters"][0]["page"] == (*en)["chapters"][0]["page"], "and keeps the English page numbers");

            // the adventure is of no system: its nodes name its cast, and the cast says which of Dragonbane's creatures plays each one
            const auto cast = i18n::loadLocalized(vale, "cast.yaml", "en"), castEs = i18n::loadLocalized(vale, "cast.yaml", "es");
            std::set<std::string> castIds, named;
            std::vector<std::string> statKeys;
            if (cast)
                for (const json& c : (*cast)["cast"]) {
                    castIds.insert(c.value("id", ""));
                    if (c.contains("stats") && c["stats"].contains("dragonbane")) statKeys.push_back(c["stats"]["dragonbane"].get<std::string>());
                }
            std::function<void(const json&)> creaturesOf = [&](const json& nodes) {
                for (const json& n : nodes) {
                    if (n.contains("creatures"))
                        for (const json& k : n["creatures"]) named.insert(k.get<std::string>());
                    if (n.contains("sections")) creaturesOf(n["sections"]);
                }
            };
            creaturesOf((*en)["chapters"]);
            check(cast && castIds.size() > 50 && std::ranges::includes(castIds, named), "every creature the adventure names is one of its cast");
            check(castEs && (*castEs)["cast"][0]["name"] != (*cast)["cast"][0]["name"] && !(*cast)["cast"][0]["name"].get<std::string>().starts_with("LOC_"),
                  "the cast has its words in each language");
            check(packSystem(vale) == kAnySystem && !test::exists(vale + "/creatures.yaml"), "the adventure says it is of no system, and has no stat blocks of its own");
            ContentStore withVale;
            withVale.load({PackSpec{coreDir, true, true}, PackSpec{dataDir + "/systems/dragonbane/packs/mistyvale", false, true}});
            int missing = 0;
            for (const std::string& k : statKeys) missing += std::ranges::none_of(withVale.monsters(), [&](const Monster& m) { return m.key == k; });
            check(statKeys.size() == castIds.size() && missing == 0, "Dragonbane has the stat block the cast names for each one: " + std::to_string(missing) + " missing");
        }
    }

    // ------------------------------------------------------------------------ game systems (parsing/systems.h)
    {
        const std::vector<GameSystem> systems = listSystems(dataDir);
        check(std::ranges::any_of(systems, [](const GameSystem& g) { return g.id == "dragonbane" && g.name == "Dragonbane" && g.ruleset == "dragonbane"; }),
              "data/systems lists Dragonbane, with its name and ruleset (system.yaml)");
        GameSystem found;
        check(findSystem(dataDir, "no-such-game", found) && found.id == kDefaultSystem && found.coreDir() == coreDir, "a system that is not there falls back to the default one");
        check(core.systemId() == "dragonbane" && core.ruleset() == "dragonbane" && activeSystem() == "dragonbane", "the content knows which system it was loaded for");
        check(kinds().size() == 10 && kinds().front().key == "skill" && referenceKinds().front().file == "spells" && referenceKinds().size() == 8,
              "Dragonbane's categories come from its system.yaml: the load order, and the Reference's own order");

        // a made-up game with a category of its own, and a pack that was made for Dragonbane
        const std::string root = test::scratch("systems");
        removeTree(root);
        const std::string game = root + "/systems/testgame";
        test::write(game + "/system.yaml",
                    "id: testgame\nname: Test Game\ncategories:\n  - {key: ancestry, file: ancestries, title: Ancestries, loader: card}\n"
                    "  - {key: spell, file: spells, title: Spells, loader: spell}\n");
        test::write(game + "/packs/core/manifest.yaml", "id: core\nname: Test Core\nsystem: testgame\n");
        test::write(game + "/packs/core/ancestries.yaml",
                    "ancestries:\n  - name: Dwarf\n    subtitle: Stout folk\n    description: Short and stubborn.\n    ancestry_points: 5\n    traits: [Tough, Darkvision]\n"
                    "    fields:\n      Speed: \"5\"\n");
        test::write(root + "/user/dragon-pack/manifest.yaml", "id: dragon-pack\nname: Dragon Pack\n");
        test::write(root + "/user/dragon-pack/spells.yaml", "spells:\n  - name: Old Spell\n    rank: 1\n");
        test::write(root + "/user/test-pack/manifest.yaml", "id: test-pack\nname: Test Pack\nsystem: testgame\n");
        test::write(root + "/user/test-pack/ancestries.yaml", "ancestries:\n  - name: Elf\n");
        check(looksLikeDataDir(root) && listSystems(root).size() == 1 && listSystems(root)[0].id == "testgame", "a folder of systems is a data folder");

        PackManager pm(game + "/packs/core", root + "/user");
        ContentStore other;
        other.load(pm.specs({}));
        Kind ancestry = Kind::Spell;
        check(other.systemId() == "testgame" && kindFromKey("ancestry", ancestry) && static_cast<int>(ancestry) >= kBuiltinKinds && kindFromFile("ancestries", ancestry),
              "a category the program has no reader for gets a kind of its own");
        check(!kindActive(Kind::Kin) && !kindFromFile("kin", ancestry) && kindActive(Kind::Spell), "the program's own kinds the system does not have are not there");
        const Entry* dwarf = other.findByName(ancestry, "Dwarf");
        bool speed = false;
        if (dwarf)
            for (const Field& f : dwarf->fields) speed |= f.label == "Speed" && f.value == "5";
        check(dwarf && dwarf->subtitle == "Stout folk" && dwarf->body == "Short and stubborn." && dwarf->prop("ancestry_points") == "5" &&
                  dwarf->list("traits") == std::vector<std::string>{"Tough", "Darkvision"} && speed && dwarf->key == "core/ancestry/dwarf",
              "it is read as a generic card: name, subtitle, text, fields, and the rest as data");
        check(other.findByName(ancestry, "Elf") != nullptr, "a pack made for the same system adds to it");
        const PackInfo* dragon = other.pack("dragon-pack");
        check(dragon && !dragon->loaded && dragon->error.find("another game system (dragonbane)") != std::string::npos && !other.findByName(Kind::Spell, "Old Spell"),
              "a pack made for another system (one that says none is the default's) is not loaded, and says why");
        check(packSystem(root + "/user/test-pack") == "testgame" && packSystem(root + "/user/dragon-pack") == kDefaultSystem, "what a pack says it is for");

        // DC20, as tools/dc20/build.py writes it from its rulebook: every card of the book and its rules, with nothing the loader refuses
        GameSystem dc20;
        if (findSystem(dataDir, "dc20", dc20) && dc20.id == "dc20") {
            ContentStore d;
            d.load({PackSpec{dc20.coreDir(), true, true}});
            const PackInfo* p = d.pack("core");
            check(d.systemId() == "dc20" && d.ruleset() == "dc20" && p && p->loaded, "DC20 loads, its Core pack too");
            std::string warnings;
            if (p)
                for (const std::string& w : p->warnings) warnings += "\n    " + w;
            check(p && p->warnings.empty(), "DC20's Core loads without a warning" + warnings);
            Kind spell = Kind::Kin, maneuver = Kind::Kin, condition = Kind::Kin, people = Kind::Kin, klass = Kind::Kin;
            check(kindFromKey("spell", spell) && kindFromKey("maneuver", maneuver) && kindFromKey("condition", condition) && kindFromKey("ancestry", people) &&
                      kindFromKey("class", klass) && !kindActive(Kind::Kin) && !kindActive(Kind::Monster),
                  "DC20's categories are its own (no kin, no creatures yet)");
            const Entry* fireBolt = d.findByName(spell, "Fire Bolt");
            bool cost = false;
            if (fireBolt)
                for (const Field& f : fireBolt->fields) cost |= f.label == "Cost" && f.value == "1 AP";
            check(fireBolt && cost && fireBolt->key == "core/spell/fire-bolt" && !fireBolt->body.empty(), "a spell of DC20 is a card with its fields (Cost: 1 AP) and text");
            check(d.findByName(condition, "Prone") || d.findByName(condition, "Paralyzed"), "the conditions are cards");
            check(d.findByName(klass, "Wizard") && d.findByName(people, "Dwarf") && d.findByName(maneuver, "Heroic Bash"), "classes, ancestries and maneuvers are cards");
            check(p && p->counts[static_cast<int>(spell)] >= 100 && p->rules >= 250, "all of the book: " + std::to_string(p ? p->rules : 0) + " rules");
        }

        core.load({PackSpec{coreDir, true, true}});                                   // (back to Dragonbane for what follows)
        check(kindActive(Kind::Kin) && core.systemId() == "dragonbane", "loading Dragonbane again brings its categories back");
    }

    return test::finish();
}
