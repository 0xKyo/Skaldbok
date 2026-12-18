// DC20's characters: the book's numbers on a sheet (sheet.h), what its ruleset allows (rules.h), the creator (creation.h) and the sheet
// the page gets (web_module.h), on the real DC20 data (data/systems/dc20, made by tools/dc20/build.py).
#include <string>

#include "game/dice.h"
#include "game/sheet_edit.h"
#include "parsing/content.h"
#include "parsing/packs.h"
#include "parsing/systems.h"
#include "systems/dc20/creation.h"
#include "systems/dc20/rules.h"
#include "systems/dc20/sheet.h"
#include "systems/dc20/web_module.h"
#include "testutil.h"
#include "web/web_systems.h"
#include "web/web_views.h"

using namespace gm;
using test::check;

namespace {

int field(const json& o, const char* a, const char* b) { return o.contains(a) && o[a].contains(b) ? o[a][b].get<int>() : -999; }

}  // namespace

int main(int argc, char** argv) {
    const std::string dataDir = test::dataDir(argc, argv);
    GameSystem dc20;
    if (!findSystem(dataDir, "dc20", dc20) || dc20.id != "dc20") {
        check(false, "data/systems/dc20 is there");
        return test::finish();
    }
    ContentStore content;
    content.load({PackSpec{dc20.coreDir(), true, true}});
    check(content.systemId() == "dc20" && rulesetForSystem("dc20") == &dc20Ruleset() && sheetModuleFor("dc20") == &dc20SheetModule(),
          "DC20 has its ruleset and its sheet module");

    // ---- the progression table
    using namespace dc20;
    check(combatMastery(1) == 1 && combatMastery(2) == 1 && combatMastery(3) == 2 && combatMastery(10) == 5, "Combat Mastery is half the level, rounded up");
    check(attributeLimit(1) == 3 && attributeLimit(5) == 4 && attributeLimit(10) == 5 && masteryLimit(1) == 1 && masteryLimit(5) == 2,
          "the Attribute and Mastery Limits rise at levels 5 and 10");
    check(skillPoints(1) == 5 && tradePoints(1) == 3 && ancestryPoints(1) == 5 && ancestryPoints(4) == 7 && skillPoints(5) == 8, "the points of the Background and the levels");

    // ---- the catalog
    const json catalog = creationCatalog(content);
    check(catalog["classes"].size() == 13 && catalog["ancestries"].size() == 11 && catalog["skills"].size() == 12 && catalog["languages"].size() == 15,
          "the creator offers the book's 13 classes, 11 ancestries, 12 skills and 15 languages");
    json champion, dwarf;
    for (const json& c : catalog["classes"])
        if (c["name"] == "Champion") champion = c;
    for (const json& a : catalog["ancestries"])
        if (a["name"] == "Dwarf") dwarf = a;
    check(champion["hp"] == 9 && champion["sp"] == 2 && champion["maneuversKnown"] == 2 && champion["kind"] == "martial" && champion["features"].size() >= 2,
          "a class says its level 1 numbers (the Champion: 9 HP, as the book's example) and features");
    std::string tough;
    for (const json& t : dwarf["traits"])
        if (t["name"] == "Tough") tough = t["key"];
    check(!tough.empty() && dwarf["traits"].size() >= 8, "an ancestry lists its traits");

    // ---- a character made by hand: a Dwarf Champion
    const json choices = {{"name", "Brenna"},
                          {"method", "array"},
                          {"attributes", {{"might", 3}, {"agility", 2}, {"charisma", -2}, {"intelligence", 1}}},
                          {"ancestries", {"core/ancestry/dwarf"}},
                          {"traits", json::array({{{"key", tough}}})},
                          {"class", "core/class/champion"},
                          {"skills", {{"Athletics", 1}, {"Awareness", 1}, {"Intimidation", 1}}},
                          {"trades", {{"Blacksmithing", 1}}},
                          {"languages", {{"Dwarvish", 2}}},
                          {"maneuvers", json::array()},
                          {"weapons", {"Greatsword"}},
                          {"armor", ""},
                          {"shield", ""}};
    json doc;
    std::vector<std::string> problems = buildSheet(choices, content, doc);
    std::string all;
    for (const std::string& p : problems) all += "\n    " + p;
    check(problems.empty(), "a Dwarf Champion made by the book's steps has nothing wrong" + all);
    Numbers n = numbersOf(doc, content);
    check(n.hpMax == 9 + 3 + 1 && doc["hp"] == 13, "HP: the Champion's 9, + Might 3, + Tough 1");
    check(n.pd == 8 + 1 + 2 + 1 && n.ad == 8 + 1 + 3 - 2, "PD = 8 + CM + Agility + Intelligence, AD = 8 + CM + Might + Charisma");
    check(n.prime == 3 && n.attack == 4 && n.saveDc == 14 && n.deathThreshold == -4 && n.initiative == 3, "Prime 3: Attack +4, Save DC 14, Death's Door -4 (the book's Step 7)");
    check(n.spMax == 2 && n.mpMax == 0 && n.restMax == 13 && n.gritMax == 0 && n.speed == 5 && n.jump == 2, "SP, Rest and Grit Points, Speed and Jump");
    check(doc["languages"]["Common"] == 2 && doc["weapons"][0]["name"] == "Greatsword", "Common comes for free; the weapon is kept by its card");

    // what the creator does not allow
    json bad = choices;
    bad["attributes"] = {{"might", 3}, {"agility", 3}, {"charisma", 3}, {"intelligence", 3}};
    bad["skills"] = {{"Athletics", 2}};
    bad["maneuvers"] = {"Heroic Bash", "Savage Strike", "Sunder Strike"};
    json ignored;
    problems = buildSheet(bad, content, ignored);
    const auto says = [&](const std::string& part) { return std::ranges::any_of(problems, [&](const std::string& p) { return p.find(part) != std::string::npos; }); };
    check(says("Standard Array") && says("Mastery Limit") && says("Maneuvers"), "too many attribute points, a skill above Novice and too many maneuvers are refused");
    bad = choices;
    bad.erase("class");
    bad["ancestries"] = json::array();
    problems = buildSheet(bad, content, ignored);
    check(says("Choose a Class") && says("Choose an Ancestry"), "a class and an ancestry are needed");

    // ---- at random, again and again: always a character the book allows
    Dice dice;
    int fine = 0;
    std::string first;
    for (int i = 0; i < 60; ++i) {
        json r = randomChoices(content, dice);
        r["name"] = "Random";
        json made;
        const std::vector<std::string> p = buildSheet(r, content, made);
        if (p.empty()) ++fine;
        else if (first.empty()) first = p.front() + " (" + r.dump().substr(0, 300) + ")";
    }
    check(fine == 60, "60 random characters are all allowed: " + std::to_string(fine) + (first.empty() ? "" : " - " + first));

    // ---- the ruleset: what a player may change, and the rules it flags
    const Ruleset& rules = dc20Ruleset();
    check(rules.playerMayEdit("hp") && rules.playerMayEdit("skills") && !rules.playerMayEdit("class") && rules.gmMayEdit("class"), "the player changes the sheet, the GM the class and ancestries");
    check(rules.validate("hp", 7).empty() && !rules.validate("level", 11).empty() && !rules.validate("skills", json{{"Athletics", 9}}).empty() &&
              !rules.validate("whatever", 1).empty(),
          "values are checked");
    doc["system"] = "dc20";
    doc["skills"]["Athletics"] = 3;
    doc["skills"]["Stealth"] = 1;                               // 3 + 1 + 1 + 1: 6 points, and the 4 trades take one more
    doc["trades"]["Alchemy"] = 1;
    doc["trades"]["Cooking"] = 1;
    doc["trades"]["Jeweler"] = 1;
    doc["attributes"]["might"] = 5;
    const std::vector<sheet::Issue> issues = rules.issues(doc, nullptr);
    const auto flagged = [&](const std::string& key) { return std::ranges::any_of(issues, [&](const sheet::Issue& i) { return i.key == key; }); };
    std::string keys;
    for (const sheet::Issue& i : issues) keys += " " + i.key;
    check(flagged("attr:might") && flagged("skill:Athletics") && flagged("points:skills"), "above the limits and over the points: flagged, not refused:" + keys);
    check(rules.describe("skills", json{{"Athletics", 1}}, json{{"Athletics", 2}}) == "Athletics Novice → Adept" && rules.describe("hp", 13, 7) == "HP 13 → 7",
          "the change log says it in words");

    // ---- the sheet the page gets
    doc["skills"]["Athletics"] = 1;
    doc["skills"].erase("Stealth");
    for (const char* t : {"Alchemy", "Cooking", "Jeweler"}) doc["trades"].erase(t);
    doc["attributes"]["might"] = 3;
    doc["armor"] = {{"name", "Defensive (Heavy Armor)"}, {"key", "core/armor/defensive-heavy-armor"}};
    doc["conditions"] = {{"Bleeding X", 2}};
    const json view = sheetView(doc, content, false);
    json athletics;
    for (const json& s : view["skills"])
        if (s["id"] == "Athletics") athletics = s;
    check(athletics["bonus"] == 3 + 2 && athletics["masteryName"] == "Novice", "a skill's bonus: its attribute + 2 a mastery level");
    check(field(view, "hp", "max") == 13 && field(view, "hp", "bloodied") == 6 && field(view, "hp", "deathThreshold") == -4, "HP, Bloodied and Death's Door on the sheet");
    check(view["defenses"]["pd"]["value"] == 12 + 1 && view["defenses"]["pd"]["heavy"] == 18 && view["defenses"]["pdr"] == true && view["movement"]["speed"] == 4,
          "heavy armor: +1 PD and AD, Physical Damage Reduction, -1 Speed");
    check(view["movement"]["agilityDisadvantage"] == true, "heavy armor: DisADV on Agility Checks");
    json shielded = doc;
    shielded.erase("armor");
    shielded["shield"] = {{"name", "Tower Shield"}, {"key", "core/shield/tower-shield"}};
    check(sheetView(shielded, content, false)["movement"]["agilityDisadvantage"] == true, "a heavy shield too");
    check(view["features"].size() >= 2 && view["traits"].size() == 1 && view["equipment"]["weapons"][0]["fields"].size() >= 3, "features, traits and weapons with their numbers");
    // the bonuses of the cards the character has: a Barbarian's Berserker (+2 AD without armor, +1 Speed), a trait's "Unarmored AD"
    json bare = doc;
    bare.erase("armor");
    bare.erase("shield");
    bare["traits"] = json::array();
    bare["talents"] = json::array();
    bare["weapons"] = json::array();
    bare["class"] = {{"name", "Cleric"}};
    const json plain = sheetView(bare, content, false);
    json barbarian = bare;
    barbarian["class"] = {{"name", "Barbarian"}};
    const json raging = sheetView(barbarian, content, false);
    check(raging["defenses"]["ad"]["value"] == plain["defenses"]["ad"]["value"].get<int>() + 2 && raging["movement"]["speed"] == plain["movement"]["speed"].get<int>() + 1,
          "a class feature's bonuses are added");
    barbarian["armor"] = doc["armor"];
    check(sheetView(barbarian, content, false)["defenses"]["ad"]["value"] == plain["defenses"]["ad"]["value"].get<int>() + 1, "an Unarmored bonus stops with armor on");
    json skinned = bare;
    skinned["traits"] = json::array({{{"name", "Thick-Skinned"}}});
    check(sheetView(skinned, content, false)["defenses"]["ad"]["value"] == plain["defenses"]["ad"]["value"].get<int>() + 1, "a trait's bonus is added");

    bool bleeding = false;
    for (const json& c : view["conditions"]) bleeding |= c["id"] == "Bleeding X" && c["value"] == 2 && c["stacks"] == true && c["name"] == "Bleeding";
    check(bleeding && view["conditions"].size() == 28, "the conditions, stacking ones with their stacks");
    check(view["doc"].contains("hp") && !view["doc"].contains("class") && sheetView(doc, content, true)["doc"].contains("class"), "the editable part: the class only for the GM");
    check(view["points"]["skills"]["total"] == 6 && view["issues"].empty(), "the points the sheet has (5 + Intelligence 1)");

    // ---- a class's text includes its features' cards, and every card and table it names is there
    Kind classKind{};
    check(kindFromKey("class", classKind), "there are classes");
    size_t included = 0, drawn = 0, tables = 0, tablesDrawn = 0;
    const auto markers = [](const std::string& text, const std::string& what) {
        size_t n = 0;
        for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) ++n;
        return n;
    };
    for (const Entry& c : content.entries(classKind)) {
        const json card = publicCard(content, c);
        included += markers(c.body, "{{include:");
        drawn += card["includes"].size();
        for (const json& f : card["includes"]) {
            tables += markers(f["body"].get<std::string>(), "{{table:");
            tablesDrawn += f["tables"].size();
        }
    }
    check(included >= 100 && drawn == included, "every feature a class includes is a card");
    check(tables >= 3 && tablesDrawn == tables, "the tables inside those features travel with them");
    // ---- an ancestry's text includes each of its traits' cards, in the same way
    Kind ancestryKind{}, traitKind{};
    check(kindFromKey("ancestry", ancestryKind) && kindFromKey("trait", traitKind), "there are ancestries and traits");
    size_t traitLines = 0, traitCards = 0;
    for (const Entry& a : content.entries(ancestryKind)) {
        traitLines += markers(a.body, "{{include:");
        traitCards += publicCard(content, a)["includes"].size();
    }
    check(traitLines == content.entries(traitKind).size() && traitCards == traitLines, "every trait is a card inside its ancestry");

    // ---- monsters: the Starter Pack's in Core, the Bestiary's in its own pack (tools/dc20/monsters.py writes both)
    Kind creature{};
    check(kindFromKey("creature", creature) && content.entries(creature).size() == 5, "Core has the Starter Pack's five monsters");
    const Entry* wolf = content.findByName(creature, "Wolf");
    check(wolf && wolf->prop("hp") == "11" && wolf->prop("pd") == "11" && wolf->prop("ad") == "7" && wolf->prop("attack") == "4" && wolf->prop("save_dc") == "14"
              && wolf->prop("speed") == "6" && wolf->lists.at("actions").size() == 2 && wolf->lists.at("saves") == std::vector<std::string>{"agility"},
          "a monster keeps the pack's numbers and its actions as the card's data");
    if (wolf) {
        const json card = publicCard(content, *wolf);
        check(card["props"]["tier"] == "Mid" && card["lists"]["enhancements"].size() == 1 && card["image"].is_null() && !card["fields"].empty()
                  && card["props"]["art"].get<std::string>().find("watercolor") != std::string::npos,
              "the Reference gets its data, its stat block as fields, its art prompt, and no picture while there is none");
    }
    ContentStore withBestiary;
    withBestiary.load({PackSpec{dc20.coreDir(), true, true}, PackSpec{dc20.coreDir() + "/../bestiary", false, true}});
    int good = 0, total = 0;
    for (const Entry& m : withBestiary.entries(creature)) {
        ++total;
        const int level = std::atoi(m.prop("level").c_str());
        good += level >= 1 && level <= 10 && std::atoi(m.prop("hp").c_str()) > 0 && m.lists.contains("actions") && !m.prop("art").empty() && !m.body.empty();
    }
    check(total >= 5 && good == total, "every monster of the Bestiary has a level of 1 to 10, Health, actions, a text and an art prompt");
    return test::finish();
}
