// The players' web server: authentication, what a player is shown (and what not), live updates, tokens, and real HTTP.
// Ported from the first Express version of the server; the expectations are the same. The fixtures are files written by
// the real GM app (tests/fixtures/web/prefs) and a tiny invented stand-in for the Core pack (the two books and a few cards), so this runs without the books.
#include <algorithm>
#include <string>
#include <vector>

#include <SDL3/SDL.h>
#include <httplib.h>

#include "parsing/fsutil.h"
#include "parsing/jsonutil.h"
#include "game/changelog.h"
#include "game/sheet_edit.h"
#include "systems/dragonbane/character.h"
#include "parsing/packs.h"
#include "testutil.h"
#include "web/web_app.h"
#include "game/web_link.h"
#include "web/web_server.h"

using namespace gm;
using test::check;

namespace {

// ---------------------------------------------------------------------------------------------- setup

void copyTree(const std::string& from, const std::string& to) {
    SDL_CreateDirectory(to.c_str());
    std::vector<std::string> names;
    SDL_EnumerateDirectory(
        from.c_str(),
        [](void* user, const char*, const char* name) {
            static_cast<std::vector<std::string>*>(user)->push_back(name);
            return SDL_ENUM_CONTINUE;
        },
        &names);
    for (const std::string& n : names) {
        SDL_PathInfo info;
        if (!SDL_GetPathInfo((from + "/" + n).c_str(), &info)) continue;
        if (info.type == SDL_PATHTYPE_DIRECTORY) copyTree(from + "/" + n, to + "/" + n);
        else SDL_CopyFile((from + "/" + n).c_str(), (to + "/" + n).c_str());
    }
}

struct Env {
    std::string root, prefs, data;
    WebConfig config;
};

Env makeEnv(const std::string& name, bool realData = false) {
    Env e;
    e.root = test::scratch("web-" + name);
    removeTree(e.root);
    SDL_CreateDirectory(e.root.c_str());
    const std::string fixtures = test::sourceDir() + "/tests/fixtures/web";
    e.prefs = e.root + "/prefs";
    copyTree(fixtures + "/prefs", e.prefs);
    copyTree(test::sourceDir() + "/docs/examples/frostmarch-tales", e.prefs + "/packs/frostmarch");
    test::write(e.prefs + "/packs/hidden-pack/manifest.yaml", "format: 1\nid: hidden-pack\nname: Hidden\n");
    test::write(e.prefs + "/packs/hidden-pack/spells.yaml", "spells:\n  - name: Hidden Spell\n");
    if (realData) {
        e.data = SKALDBOK_DEV_DATA_DIR;
    } else {
        e.data = e.root + "/data";
        copyTree(fixtures + "/data", e.data);                 // a tiny Core: the two books and a few cards
    }
    e.config.port = 0;
    e.config.host = "127.0.0.1";
    e.config.prefsDir = e.prefs;
    e.config.dataDir = e.data;
    e.config.publicUrl = "http://players.test";
    e.config.staticDir = e.root + "/no-client";
    e.config.maxFailures = 100;
    e.config.failureWindowMs = 60000;
    e.config.refreshMs = 0;                       // look at the files on every request, so an edit is seen at once
    return e;
}

std::string base64(const std::string& in) {
    static const char* alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    unsigned buffer = 0;
    int bits = 0;
    for (unsigned char c : in) {
        buffer = (buffer << 8) | c;
        bits += 8;
        while (bits >= 6) {
            bits -= 6;
            out += alphabet[(buffer >> bits) & 63];
        }
    }
    if (bits > 0) out += alphabet[(buffer << (6 - bits)) & 63];
    while (out.size() % 4) out += '=';
    return out;
}

const std::string kPng = std::string("\x89PNG\r\n\x1a\n", 8) + "pretend picture";

// A player's request, straight into the app.
WebResponse get(WebApp& app, std::string path, const std::string& token = "", const std::string& ip = "10.0.0.1", const std::string& method = "GET", const std::string& body = "") {
    WebRequest r;
    r.method = method;
    r.body = body;
    r.ip = ip;
    const size_t q = path.find('?');
    if (q != std::string::npos) {
        std::string query = path.substr(q + 1);
        path = path.substr(0, q);
        size_t pos = 0;
        while (pos < query.size()) {
            size_t amp = query.find('&', pos);
            if (amp == std::string::npos) amp = query.size();
            const std::string pair = query.substr(pos, amp - pos);
            const size_t eq = pair.find('=');
            r.query[pair.substr(0, eq)] = eq == std::string::npos ? "" : pair.substr(eq + 1);
            pos = amp + 1;
        }
    }
    r.path = path;
    if (!token.empty()) r.headers["authorization"] = "Bearer " + token;
    return app.handle(r);
}

json body(const WebResponse& r) {
    json j;
    jsonParse(r.body, j, nullptr);
    return j;
}

const CharacterFile* byName(WebApp& app, const std::string& name) {
    for (const CharacterFile& c : app.characters())
        if (c.name == name) return app.findCharacter(c.id);
    return nullptr;
}

std::string tokenOf(WebApp& app, const std::string& name) {
    const CharacterFile* c = byName(app, name);
    return c ? app.access().tokens().at(c->id) : std::string();
}

std::string charFile(const Env& e, WebApp& app, const std::string& name) { return e.prefs + "/characters/" + byName(app, name)->id + ".yaml"; }

json readJson(const std::string& path) {
    size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);
    json j;
    if (data) jsonParse(std::string(static_cast<const char*>(data), size), j, nullptr);
    SDL_free(data);
    return j;
}

std::string readText(const std::string& path) {
    size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);
    std::string s = data ? std::string(static_cast<const char*>(data), size) : std::string();
    SDL_free(data);
    return s;
}

bool contains(const std::string& hay, const std::string& needle) { return hay.contains(needle); }

const json* find(const json& array, const char* key, const std::string& value) {
    for (const json& e : array)
        if (jsonStr(e, key) == value) return &e;
    return nullptr;
}

// ----------------------------------------------------------------------------------------------- tests

void authentication() {
    Env e = makeEnv("auth");
    WebApp app(e.config);
    check(app.ok(), "the app starts on the fixtures: " + app.error());
    const std::string brenna = tokenOf(app, "Brenna");
    check(get(app, "/api/health").status == 200, "health needs no token");
    check(get(app, "/api/me").status == 401 && get(app, "/api/content").status == 401, "without a token every route is refused");
    check(get(app, "/api/me", "not-a-real-token-at-all-1234").status == 401, "a wrong token is refused");
    WebRequest basic;
    basic.path = "/api/me";
    basic.headers["authorization"] = "Basic " + brenna;
    check(app.handle(basic).status == 401, "only Bearer tokens count");
    WebRequest viaQuery;
    viaQuery.path = "/api/me";
    viaQuery.query["t"] = brenna;
    check(app.handle(viaQuery).status == 401, "a token in the URL is not accepted (it would end up in logs)");
    const WebResponse refused = get(app, "/api/me", "short");
    check(!contains(refused.body, brenna) && contains(refused.body, "personal link"), "the error says nothing about why");
    check(get(app, "/api/me", brenna, "10.0.0.1", "POST").status == 405, "a valid token cannot write: the API is read-only");
}

void sheetView() {
    Env e = makeEnv("sheet");
    WebApp app(e.config);
    const json me = body(get(app, "/api/me", tokenOf(app, "Brenna")));
    check(me["name"] == "Brenna" && me["nickname"] == "Grimjaw" && me["player"] == "Sebastián", "name, nickname and player");
    check(me["kin"]["name"] == "Human" && me["profession"]["name"] == "Fighter" && me["age"]["label"] == "Adult", "kin, profession, age");
    check(me["attributes"].size() == 6 && me["attributes"][0]["key"] == "strength" && me["attributes"][0]["value"] == 15 && me["attributes"][0]["baseChance"] == 6 &&
              me["attributes"][2]["value"] == 12 && me["attributes"][2]["baseChance"] == 5,
          "attributes with their base chance");
    check(me["hp"]["current"] == 10 && me["hp"]["max"] == 13 && me["wp"]["max"] == 10, "HP 10/13 and WP 10/10");
    check(me["derived"]["movement"] == 10, "movement: kin 10, AGL 12 changes nothing");
    check(me["derived"]["damageBonus"][0]["key"] == "strength" && me["derived"]["damageBonus"][0]["value"] == "D4" && me["derived"]["damageBonus"][1]["key"] == "agility" && me["derived"]["damageBonus"][1]["value"] == "", "damage bonus D4 for STR 15, none for AGL 12");
    check(me["derived"]["encumbrance"]["carried"] == 3 && me["derived"]["encumbrance"]["limit"] == 8, "carrying 3 of 8 (rations count one per four)");
    check(me["conditions"].size() == 6 && std::ranges::none_of(me["conditions"], [](const json& c) { return c["active"].get<bool>(); }), "six conditions, none active");
    check(me["about"]["weakness"] == "Child of the Wild. I never sleep indoors." && me["about"]["notes"] == "Owes the innkeeper 3 silver.", "weakness and notes");
    check(me["equipment"]["coins"]["silver"] == 1, "coins");

    // skills
    const json& skills = me["skills"];
    const json* axes = find(skills, "name", "Axes");
    const json* acro = find(skills, "name", "Acrobatics");
    check(axes && (*axes)["level"] == 12 && (*axes)["trained"] == true && (*axes)["attribute"] == "strength" && (*axes)["category"] == "weapon", "Axes: trained at 12");
    check(acro && (*acro)["level"] == 5 && (*acro)["trained"] == false && (*acro)["base"] == 5, "Acrobatics: untrained, base chance 5 (AGL 12)");
    check(find(skills, "name", "Evade") && (*find(skills, "name", "Evade"))["level"] == 10, "Evade trained at 10");
    check(!find(skills, "name", "Weapon Skills") && !find(skills, "name", "Animism"), "the weapon-skill heading and the schools of magic are left out");
    bool orderOk = true;
    int last = 0;
    for (const json& s : skills) {
        const int rank = s["category"] == "core" ? 0 : s["category"] == "weapon" ? 1 : 2;
        orderOk &= rank >= last;
        last = rank;
    }
    check(orderOk, "core skills first, then weapon skills");
}

void resolution() {
    Env e = makeEnv("resolve");
    WebApp app(e.config);
    const std::string token = tokenOf(app, "Brenna");
    json me = body(get(app, "/api/me", token));
    const json* veteran = find(me["abilities"], "name", "Veteran");
    check(veteran && (*veteran)["found"] == true && (*veteran)["subtitle"] == "Heroic ability" && contains((*veteran)["body"], "hardened fighter") &&
              (*veteran)["source"] == "" && (*veteran)["homebrew"] == false,
          "abilities carry their card from the loaded content");
    const json* star = find(me["equipment"]["weapons"], "name", "Morningstar");
    bool damage = false;
    if (star)
        for (const json& f : (*star)["stats"]) damage |= f["label"] == "Damage" && f["value"] == "D10";
    check(damage, "a weapon shows its damage");
    check(me["equipment"]["armor"]["name"] == "Chainmail" && me["equipment"]["armor"]["stats"].size() == 1 && me["equipment"]["armor"]["stats"][0]["value"] == "4" &&
              me["equipment"]["helmet"].is_null(),
          "armor with its rating, no helmet");

    // a reference to something no pack provides still shows its name
    json j = readJson(charFile(e, app, "Brenna"));
    j["abilities"].push_back({{"key", "gone/ability/vanished"}, {"name", "Vanished Power"}});
    test::write(charFile(e, app, "Brenna"), j.dump());
    me = body(get(app, "/api/me", token));
    const json* gone = find(me["abilities"], "name", "Vanished Power");
    check(gone && (*gone)["found"] == false && !gone->contains("body"), "an ability of a removed pack keeps its name");
}

void privacy() {
    Env e = makeEnv("privacy");
    WebApp app(e.config);
    const std::string token = tokenOf(app, "Brenna");
    const std::string texts[] = {get(app, "/api/me", token).body, get(app, "/api/content/spells", token).body,
                                 get(app, "/api/content", token).body};
    bool clean = true;
    std::string leaked;
    for (const std::string& t : texts)
        for (const char* secret : {"GM SECRET", "innkeeper is the cult"})
            if (contains(t, secret)) {
                clean = false;
                leaked = secret;
            }
    for (const std::string& t : texts) clean &= !contains(t, token);
    check(clean, "nothing private reaches a player: GM notes and tokens" + (leaked.empty() ? std::string() : " (leaked: " + leaked + ")"));
    check(body(get(app, "/api/me", tokenOf(app, "Garmander")))["name"] == "Garmander", "a token opens exactly one character");
    check(body(get(app, "/api/me?id=" + byName(app, "Brenna")->id, tokenOf(app, "Garmander")))["name"] == "Garmander", "the character is chosen by the token, never by a parameter");
    check(get(app, "/api/characters", token).status == 404, "no route lists characters");
    check(get(app, "/api/creatures", token).status == 200 && get(app, "/api/gm/creatures", token).status != 200, "players read the creatures on their own route, not the GM's");
    check(get(app, "/api/content/tables", token).status == 404, "no tables either");
}

void gmPage() {
    Env e = makeEnv("gmpage");
    WebApp app(e.config);
    const std::string brenna = tokenOf(app, "Brenna"), garmander = tokenOf(app, "Garmander");
    {
        // the GM web page creates characters: a new one must be read back from the list
        const std::string gmTok = app.access().gmToken();
        const WebResponse newChar = get(app, "/api/gm/characters", gmTok, "10.0.0.1", "POST", R"({"name": "Newcomer"})");
        bool listed = false;
        for (const json& c : body(get(app, "/api/gm/characters", gmTok))["characters"]) listed |= c["name"] == "Newcomer";
        check(newChar.status == 201 && listed, "a character created from the GM page is listed afterwards");
        // the creator: its catalog, a random character that is valid, and building it from the choices
        const json catalog = body(get(app, "/api/gm/creation", gmTok));
        check(catalog["kins"].size() >= 2 && !catalog["professions"].empty() && catalog["ages"].size() == 3 && catalog["attributes"].size() == 6 && catalog["baseChance"].size() == 19 &&
                  catalog["tables"].contains("kin") && !catalog["professions"][0]["gearSets"].empty(),
              "the creator's catalog lists kin, professions with their gear sets, ages and attributes");
        const WebResponse rnd = get(app, "/api/gm/creation/random", gmTok, "10.0.0.1", "POST", "{}");
        const json random = body(rnd);
        const json preview = body(get(app, "/api/gm/creation/preview", gmTok, "10.0.0.1", "POST", random.dump()));
        check(rnd.status == 200 && preview["problems"].empty() && !preview["summary"].get<std::string>().empty() && preview["attributes"].size() == 6, "a random character passes the same check the wizard uses");
        json unnamed = random;
        unnamed["name"] = "";
        check(!body(get(app, "/api/gm/creation/preview", gmTok, "10.0.0.1", "POST", unnamed.dump()))["problems"].empty() &&
                  get(app, "/api/gm/characters", gmTok, "10.0.0.1", "POST", json({{"creation", unnamed}}).dump()).status == 400,
              "a creation with a problem is reported and refused");
        const WebResponse built = get(app, "/api/gm/characters", gmTok, "10.0.0.1", "POST", json({{"creation", random}}).dump());
        const std::string builtId = body(built).value("id", "");
        const json sheet = body(get(app, "/api/gm/characters/" + builtId, gmTok));
        check(built.status == 201 && !builtId.empty() && sheet["name"] == random["name"] && !sheet["skills"].empty(), "the creator's choices become a sheet with its skills");
        // custom gear: any weapon of the rules, chosen freely, ends up on the sheet
        const json weaponCards = body(get(app, "/api/gm/content/weapons", gmTok))["entries"];
        json custom = random;
        custom["gearSet"] = -1;
        custom["gear"] = json::array();
        custom["customGear"] = weaponCards.empty() ? json::array() : json::array({{{"key", weaponCards[0]["key"]}, {"count", 1}}, {{"key", "no/such/thing"}, {"count", 1}}});
        const WebResponse withCustom = get(app, "/api/gm/characters", gmTok, "10.0.0.1", "POST", json({{"creation", custom}}).dump());
        const std::string customId = body(withCustom).value("id", "");
        const json customSheet = body(get(app, "/api/gm/characters/" + customId, gmTok))["equipment"];
        const std::string wanted = weaponCards.empty() ? "" : weaponCards[0]["name"].get<std::string>();
        bool carried = false;
        for (const char* where : {"weapons", "inventory"})
            for (const json& it : customSheet[where]) carried |= it["name"] == wanted;
        check(withCustom.status == 201 && !weaponCards.empty() && carried, "custom gear chosen freely is on the sheet, and an unknown key is ignored");
        // homebrew: the GM makes a creature in their own pack, and it shows up in the Reference for everybody; edit and delete work too
        const std::string homebrew = "/api/gm/homebrew/creatures";
        const json newCreature = {{"name", "Tundra Shade"}, {"kind", "monster"}, {"category", "Undead"}, {"description", "Risen when a blizzard lasts too long."},
                                  {"statblocks", json::array({{{"fields", {{"Ferocity", "2"}, {"Movement", "10"}, {"HP", "18"}}}}})},
                                  {"attacks", json::array({{{"roll", "1-2"}, {"name", "Rimed Claws"}, {"text", "Rakes one target for D8 damage."}}})},
                                  {"abilities", json::array({{{"name", "Undead"}, {"text", "Immune to poison."}}})}};
        const WebResponse madeCreature = get(app, homebrew, gmTok, "10.0.0.1", "POST", newCreature.dump());
        const std::string creatureId = body(madeCreature).value("id", ""), creatureKey = body(madeCreature).value("key", "");
        check(madeCreature.status == 201 && creatureId == "tundra-shade" && creatureKey == "homebrew/monster/tundra-shade", "a creature made on the GM page is saved in the GM's own pack");
        const auto creatureNamed = [&](const std::string& route, const std::string& token) -> json {
            const json all = body(get(app, route, token));                  // (kept in a variable: a range over a temporary would dangle)
            for (const json& c : all["creatures"])
                if (c["name"] == "Tundra Shade") return c;
            return json(nullptr);
        };
        const json listed2 = creatureNamed("/api/gm/creatures", gmTok);
        check(listed2.is_object() && listed2["key"] == creatureKey && creatureNamed("/api/creatures", brenna).is_object(), "it is in the Reference right away, for the GM and for the players");
        const json detail = body(get(app, "/api/creatures/" + creatureKey, brenna));
        check(detail["attacks"].size() == 1 && detail["blocks"].size() == 1 && detail["kind"] == "monster" && detail["category"] == "Undead", "with its stat block and its attacks");
        // a picture for the creature: uploaded first (kept in the pack), named by the creature when it is saved
        const std::string creaturePng = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNkYPhfDwAChwGA60e6kgAAAABJRU5ErkJggg==";
        const WebResponse shadePicture = get(app, homebrew + "/image", gmTok, "10.0.0.1", "POST", json({{"image", creaturePng}}).dump());
        const std::string shadePath = body(shadePicture).value("path", "");
        check(shadePicture.status == 201 && shadePath.starts_with("images/creatures/") && shadePath.ends_with(".png") && get(app, homebrew + "/image", brenna, "10.0.0.1", "POST", json({{"image", creaturePng}}).dump()).status != 201 &&
                  get(app, homebrew + "/image", gmTok, "10.0.0.1", "POST", R"({"image": "bm90IGEgcGljdHVyZQ=="})").status == 400,
              "a picture for a creature is kept in the pack; something that is not a picture is refused, and a player cannot");
        json withPicture = newCreature;
        withPicture["image"] = shadePath;
        const WebResponse pictured = get(app, homebrew + "/" + creatureId, gmTok, "10.0.0.1", "PUT", withPicture.dump());
        const WebResponse shadeImage = get(app, "/api/gm/creatures/" + creatureKey + "/image", gmTok);
        check(pictured.status == 200 && body(pictured).value("image", "") == shadePath && shadeImage.status == 200 && shadeImage.contentType == "image/png" && !body(get(app, "/api/gm/creatures/" + creatureKey, gmTok))["image"].is_null(),
              "the creature shows its picture in the Reference, served with its type");
        const std::string keptPicture2 = body(get(app, homebrew + "/" + creatureId, gmTok, "10.0.0.1", "PUT", newCreature.dump())).value("image", "");      // a form that says nothing about the picture keeps it
        json noPicture = newCreature;
        noPicture["image"] = "";
        const json removedPicture = body(get(app, homebrew + "/" + creatureId, gmTok, "10.0.0.1", "PUT", noPicture.dump()));
        check(keptPicture2 == shadePath && !removedPicture.contains("image") && get(app, "/api/gm/creatures/" + creatureKey + "/image", gmTok).status == 404, "saving without saying anything about the picture keeps it; an empty one takes it away");
        json outsidePicture = newCreature;
        outsidePicture["image"] = "../secret.png";
        check(get(app, homebrew + "/" + creatureId, gmTok, "10.0.0.1", "PUT", outsidePicture.dump()).status == 400, "a picture outside the pack's images folder is refused");
        check(body(get(app, homebrew, gmTok))["creatures"].size() == 1 && get(app, homebrew, brenna).status != 200, "the GM lists their own creatures; a player cannot");
        json edited2 = newCreature;
        edited2["name"] = "Tundra Shade Elder";
        check(get(app, homebrew + "/" + creatureId, gmTok, "10.0.0.1", "PUT", edited2.dump()).status == 200 && creatureNamed("/api/gm/creatures", gmTok).is_null() &&
                  body(get(app, homebrew, gmTok))["creatures"][0]["id"] == creatureId,
              "editing keeps its id and changes its name everywhere");
        check(get(app, homebrew, gmTok, "10.0.0.1", "POST", R"({"name": "  "})").status == 400 && get(app, homebrew, gmTok, "10.0.0.1", "POST", R"({"name": "X", "kind": "dragon"})").status == 400 &&
                  get(app, homebrew + "/nope", gmTok, "10.0.0.1", "PUT", newCreature.dump()).status == 404 && get(app, homebrew + "/..%2Fx", gmTok, "10.0.0.1", "PUT", newCreature.dump()).status != 200,
              "a creature needs a name and a real kind, an unknown id is a 404");
        check(get(app, homebrew + "/" + creatureId, gmTok, "10.0.0.1", "DELETE").status == 200 && body(get(app, homebrew, gmTok))["creatures"].empty() && get(app, homebrew + "/" + creatureId, gmTok, "10.0.0.1", "DELETE").status == 404,
              "deleting removes it from the pack");
        // homebrew of every other data file: a schema to build the forms from, entries by index, the pack named as the GM likes
        const json schema = body(get(app, "/api/gm/homebrew", gmTok));
        std::set<std::string> kinds;
        for (const json& s : schema["sections"]) kinds.insert(s["id"].get<std::string>());
        check(schema["pack"]["id"] == "homebrew" && schema["pack"]["name"] == "Homebrew" && kinds.count("spells") && kinds.count("weapons") && kinds.count("armor") && kinds.count("gear") && kinds.count("terrain") &&
                  kinds.count("melee-demon-rolls") && get(app, "/api/gm/homebrew", brenna).status != 200,
              "the Homebrew tab asks the server what it can make; the pack is called Homebrew by default; players cannot");
        const std::string spells = "/api/gm/homebrew/spells";
        const WebResponse madeSpell = get(app, spells, gmTok, "10.0.0.1", "POST", R"({"name": "  RimeLance ", "school": "Elementalism", "trick": true, "rank": "2", "description": "A spear of ice.", "bogus": 1})");
        check(madeSpell.status == 201 && body(madeSpell)["name"] == "RimeLance" && body(madeSpell)["trick"] == true && !body(madeSpell).contains("bogus") && body(madeSpell)["index"] == 0, "a spell is made, trimmed, and what is not a spell's field is dropped");
        bool spellInRules = false;
        const json spellList = body(get(app, "/api/gm/content/spells", gmTok));
        for (const json& sp : spellList.is_array() ? spellList : spellList.value("items", json::array())) spellInRules |= sp.value("name", "") == "RimeLance";
        check(spellInRules || spellList.dump().find("RimeLance") != std::string::npos, "the new spell is in the Reference right away");
        check(get(app, spells, gmTok, "10.0.0.1", "POST", R"({"name": "X", "school": "Pyromancy"})").status == 400 && get(app, spells, gmTok, "10.0.0.1", "POST", R"({"description": "no name"})").status == 400 &&
                  get(app, "/api/gm/homebrew/nothing", gmTok, "10.0.0.1", "POST", R"({"name": "X"})").status == 404,
              "a spell needs a name and a real school; an unknown kind is a 404");
        check(get(app, spells + "/0?name=RimeLance", gmTok, "10.0.0.1", "PUT", R"({"name": "RimeSpear", "school": "Elementalism"})").status == 200 && body(get(app, spells, gmTok))["entries"][0]["name"] == "RimeSpear" &&
                  get(app, spells + "/0?name=RimeLance", gmTok, "10.0.0.1", "PUT", R"({"name": "Old"})").status == 404,
              "editing needs the name the entry has now: a stale list cannot overwrite another entry");
        const WebResponse madeWeapon = get(app, "/api/gm/homebrew/weapons", gmTok, "10.0.0.1", "POST", R"({"name": "Ice Axe", "kind": "melee", "grip": "1H", "damage": "D8", "damage_types": ["Slashing"]})");
        const WebResponse madeArmor = get(app, "/api/gm/homebrew/armor", gmTok, "10.0.0.1", "POST", R"({"name": "Fur Coat", "armor_rating": "1", "armor_bonuses": [{"damage_type": "Cold", "bonus": "2"}]})");
        check(madeWeapon.status == 201 && madeArmor.status == 201 && body(get(app, "/api/gm/homebrew/weapons", gmTok))["entries"].size() == 1 &&
                  body(get(app, "/api/gm/homebrew/armor", gmTok))["entries"][0]["armor_bonuses"][0]["bonus"] == 2,
              "weapons, armor and gear share equipment.yaml without touching each other; a number is stored as a number");
        const WebResponse madeTerrain = get(app, "/api/gm/homebrew/terrain", gmTok, "10.0.0.1", "POST", R"({"name": "Whiteout", "description": "Bane on ranged attacks."})");
        check(madeTerrain.status == 201 && body(get(app, "/api/gm/homebrew/terrain", gmTok))["entries"].size() == 1, "a table entry is made like any other");
        check(get(app, spells + "/0?name=RimeSpear", gmTok, "10.0.0.1", "DELETE").status == 200 && body(get(app, spells, gmTok))["entries"].empty() && get(app, spells + "/0?name=RimeSpear", gmTok, "10.0.0.1", "DELETE").status == 404,
              "deleting removes the entry");
        const WebResponse renamed = get(app, "/api/gm/homebrew/pack", gmTok, "10.0.0.1", "PUT", R"({"name": "Frozen North"})");
        check(renamed.status == 200 && body(renamed)["pack"]["id"] == "frozen-north" && body(renamed)["pack"]["name"] == "Frozen North" && body(get(app, "/api/gm/homebrew/weapons", gmTok))["entries"].empty() &&
                  get(app, "/api/gm/homebrew/pack", gmTok, "10.0.0.1", "PUT", R"({"name": "  "})").status == 400,
              "the GM names the pack: what is made from then on goes to a folder of that name");
        get(app, "/api/gm/homebrew/pack", gmTok, "10.0.0.1", "PUT", R"({"name": "Homebrew"})");
        // the master's board: saved as sent (items, arrows, view), only for the GM
        const json emptyBoard = body(get(app, "/api/gm/board", gmTok));
        check(emptyBoard["items"].empty() && emptyBoard["arrows"].empty() && emptyBoard["view"]["zoom"] == 1 && get(app, "/api/gm/board", brenna).status != 200, "the board starts empty, and is the GM's alone");
        const json boardBody = {{"items", json::array({{{"id", "n1"}, {"kind", "note"}, {"x", 10}, {"y", 20}, {"text", "Remember the ambush"}}, {{"id", "p1"}, {"kind", "pin"}, {"pin", {{"type", "rule"}, {"title", "Melee"}}}}})},
                                {"arrows", json::array({{{"id", "a1"}, {"from", "n1"}, {"to", "p1"}}})}, {"view", {{"x", -40}, {"y", 15}, {"zoom", 1.5}}}, {"junk", "dropped"}};
        const WebResponse savedBoard = get(app, "/api/gm/board", gmTok, "10.0.0.1", "PUT", boardBody.dump());
        const json again = body(get(app, "/api/gm/board", gmTok));
        check(savedBoard.status == 200 && again["items"].size() == 2 && again["items"][0]["text"] == "Remember the ambush" && again["arrows"][0]["to"] == "p1" && again["view"]["zoom"] == 1.5 && !again.contains("junk"),
              "what is pinned, written and linked comes back as it was saved");
        check(get(app, "/api/gm/board", gmTok, "10.0.0.1", "PUT", R"({"items": "no", "arrows": []})").status == 400 && get(app, "/api/gm/board", gmTok, "10.0.0.1", "PUT", R"({"items": [{"text": "no id"}], "arrows": []})").status == 400 &&
                  get(app, "/api/gm/board", brenna, "10.0.0.1", "PUT", boardBody.dump()).status != 200,
              "a board needs lists, and an id on every item; a player cannot change it");
        const std::string bigText(100000, 'x');
        const json bigBoard = {{"items", json::array({{{"id", "n"}, {"kind", "note"}, {"text", bigText}}})}, {"arrows", json::array()}};
        check(get(app, "/api/gm/board", gmTok, "10.0.0.1", "PUT", bigBoard.dump()).status == 200, "a board of some size (more than the usual 64 KB of a request) can be saved");
        // a backup: the whole folder in one document, to move the work to another computer; importing replaces
        const WebResponse backupDoc = get(app, "/api/gm/backup", gmTok);
        const json backup = body(backupDoc);
        check(backupDoc.status == 200 && backup["format"] == "skaldbok-backup" && backup["files"].contains("board.json") && !backup["files"].contains("web-access.yaml") && !backup["files"].contains("settings.json") &&
                  get(app, "/api/gm/backup", brenna).status != 200,
              "the backup has the GM's files, not the ones of this computer, and only the GM can ask for it");
        get(app, "/api/gm/board", gmTok, "10.0.0.1", "PUT", R"({"items": [{"id": "z", "kind": "note", "text": "after the backup"}], "arrows": []})");
        const WebResponse restored = get(app, "/api/gm/backup/import", gmTok, "10.0.0.1", "POST", backup.dump());
        const json afterImport = body(get(app, "/api/gm/board", gmTok));
        check(restored.status == 200 && body(restored)["files"].get<int>() == static_cast<int>(backup["files"].size()) && afterImport["items"].size() == 1 && afterImport["items"][0]["text"].get<std::string>().size() == 100000,
              "importing a backup puts the work back as it was, and replaces what changed since");
        check(get(app, "/api/gm/backup/import", gmTok, "10.0.0.1", "POST", R"({"format": "other", "files": {}})").status == 400 &&
                  get(app, "/api/gm/backup/import", gmTok, "10.0.0.1", "POST", R"({"format": "skaldbok-backup", "files": {"../evil.txt": "aGk="}})").status == 400 &&
                  get(app, "/api/gm/backup/import", gmTok, "10.0.0.1", "POST", R"({"format": "skaldbok-backup", "files": {"settings.json": "aGk="}})").status == 400 &&
                  get(app, "/api/gm/backup/import", gmTok, "10.0.0.1", "POST", R"({"format": "skaldbok-backup", "files": {"board.json": "not base64!"}})").status == 400 &&
                  get(app, "/api/gm/backup/import", brenna, "10.0.0.1", "POST", backup.dump()).status != 200 && body(get(app, "/api/gm/board", gmTok))["items"].size() == 1,
              "a document that is not a backup, or has paths that are not allowed, is refused and nothing changes");
        // the sessions: boards of their own, one active at a time; a closed one cannot be changed until it is opened again
        const json noSessions = body(get(app, "/api/gm/sessions", gmTok));
        check(noSessions["sessions"].empty() && noSessions["active"] == "" && get(app, "/api/gm/sessions", brenna).status != 200, "there are no sessions at first, and they are the GM's alone");
        // the campaigns: sessions belong to one, and the characters that play it are assigned to it
        check(get(app, "/api/gm/campaigns", brenna).status != 200 && body(get(app, "/api/gm/campaigns", gmTok))["campaigns"].empty() &&
                  get(app, "/api/gm/sessions", gmTok, "10.0.0.1", "POST", "{}").status == 400 && get(app, "/api/gm/sessions", gmTok, "10.0.0.1", "POST", R"({"campaign": "nope"})").status == 400,
              "there are no campaigns at first; a session needs one that exists");
        const WebResponse campaignMade = get(app, "/api/gm/campaigns", gmTok, "10.0.0.1", "POST", R"({"name": "  The Misty Vale "})");
        const std::string campaignId = body(campaignMade).value("id", "");
        const std::string inCampaign = json({{"campaign", campaignId}}).dump();
        check(campaignMade.status == 201 && body(campaignMade)["name"] == "The Misty Vale" && body(campaignMade)["characters"].empty() && body(get(app, "/api/gm/campaigns", gmTok))["campaigns"].size() == 1,
              "a campaign is made with its name");
        const std::string brennaId = byName(app, "Brenna")->id, garmanderId = byName(app, "Garmander")->id;
        const json assigned = body(get(app, "/api/gm/campaigns/" + campaignId, gmTok, "10.0.0.1", "PUT", json({{"characters", json::array({brennaId, garmanderId, brennaId})}}).dump()));
        check(assigned["campaigns"][0]["characters"].size() == 2 && assigned["campaigns"][0]["characters"][0] == brennaId && assigned["campaigns"][0]["name"] == "The Misty Vale", "characters are assigned to it, once each");
        check(get(app, "/api/gm/campaigns/" + campaignId, gmTok, "10.0.0.1", "PUT", R"({"characters": "no"})").status == 400 && get(app, "/api/gm/campaigns/" + campaignId, gmTok, "10.0.0.1", "PUT", R"({"characters": ["../x"]})").status == 400 &&
                  get(app, "/api/gm/campaigns/" + campaignId, gmTok, "10.0.0.1", "PUT", R"({"name": "  "})").status == 400 && get(app, "/api/gm/campaigns/nope", gmTok, "10.0.0.1", "PUT", "{}").status == 404 &&
                  get(app, "/api/gm/campaigns/" + campaignId, brenna, "10.0.0.1", "PUT", "{}").status != 200,
              "a campaign needs a name, characters are ids, an unknown campaign is a 404, a player cannot change one");
        // the rests are the player's to tick; the Master moving to the next shift gives them back
        check(get(app, "/api/me", brenna, "10.0.0.1", "PATCH", R"({"set": {"round_rest": true, "stretch_rest": true}})").status == 200 && body(get(app, "/api/me", brenna))["rest"]["round"] == true,
              "a player ticks the Round Rest and the Stretch Rest");
        check(get(app, "/api/me", brenna, "10.0.0.1", "PATCH", R"({"set": {"round_rest": "yes"}})").status == 400, "a rest is ticked or not");
        check(get(app, "/api/gm/campaigns/" + campaignId, gmTok, "10.0.0.1", "PUT", R"({"shifts": 5})").status == 400 && body(get(app, "/api/me", brenna))["rest"]["round"] == true, "a day has four shifts, and a refused change gives nothing back");
        const json shifted = body(get(app, "/api/gm/campaigns/" + campaignId, gmTok, "10.0.0.1", "PUT", R"({"shifts": 1})"));
        check(shifted["campaigns"][0]["shifts"] == 1 && body(get(app, "/api/me", brenna))["rest"]["round"] == false && body(get(app, "/api/me", brenna))["rest"]["stretch"] == false, "the next shift clears the rests of the characters of the campaign");
        check(get(app, "/api/me", brenna, "10.0.0.1", "PATCH", R"({"set": {"stretch_rest": true}})").status == 200 &&
                  get(app, "/api/gm/campaigns/" + campaignId, gmTok, "10.0.0.1", "PUT", R"({"shifts": 0, "reset": true})").status == 200 && body(get(app, "/api/me", brenna))["rest"]["stretch"] == false,
              "Reset puts the shifts at 0 and gives the rests back, even to a campaign whose shifts were already at 0 first");
        const WebResponse firstMade = get(app, "/api/gm/sessions", gmTok, "10.0.0.1", "POST", inCampaign);
        const std::string firstId = body(firstMade).value("id", "");
        check(firstMade.status == 201 && body(firstMade)["name"] == "Session 1" && body(firstMade)["ended"] == "" && !body(firstMade)["created"].get<std::string>().empty() && body(get(app, "/api/gm/sessions", gmTok))["active"] == firstId,
              "a session starts active, named after its number and dated");
        const json sessionBoard = {{"board", {{"items", json::array({{{"id", "n1"}, {"kind", "note"}, {"text", "They beat the ogre"}}})}, {"arrows", json::array()}, {"view", {{"x", 0}, {"y", 0}, {"zoom", 1}}}}}};
        check(get(app, "/api/gm/sessions/" + firstId, gmTok, "10.0.0.1", "PUT", sessionBoard.dump()).status == 200 &&
                  body(get(app, "/api/gm/sessions/" + firstId, gmTok))["board"]["items"][0]["text"] == "They beat the ogre" && body(get(app, "/api/gm/sessions", gmTok))["sessions"][0]["items"] == 1,
              "what is written in the active session is kept, and the list counts it");
        const WebResponse secondMade = get(app, "/api/gm/sessions", gmTok, "10.0.0.1", "POST", json({{"campaign", campaignId}, {"name", "  The Misty Vale, part 2  "}}).dump());
        const std::string secondId = body(secondMade).value("id", "");
        const json afterSecond = body(get(app, "/api/gm/sessions", gmTok));
        check(secondMade.status == 201 && body(secondMade)["name"] == "The Misty Vale, part 2" && afterSecond["active"] == secondId && afterSecond["sessions"].size() == 2 && afterSecond["sessions"][0]["id"] == secondId &&
                  afterSecond["sessions"][1]["ended"] != "",
              "a new session ends the one that was active, and the newest is listed first");
        check(get(app, "/api/gm/sessions/" + firstId, gmTok, "10.0.0.1", "PUT", sessionBoard.dump()).status == 409 &&
                  get(app, "/api/gm/sessions/" + firstId, gmTok, "10.0.0.1", "PUT", R"({"name": "The ogre"})").status == 200 && body(get(app, "/api/gm/sessions/" + firstId, gmTok))["name"] == "The ogre",
              "a closed session cannot have its board changed, but it can be renamed");
        const json opened = body(get(app, "/api/gm/sessions/" + firstId + "/open", gmTok, "10.0.0.1", "POST"));
        check(opened["active"] == firstId && body(get(app, "/api/gm/sessions/" + secondId, gmTok))["ended"] != "" && body(get(app, "/api/gm/sessions/" + firstId, gmTok))["reopened"] == 1 &&
                  get(app, "/api/gm/sessions/" + firstId, gmTok, "10.0.0.1", "PUT", sessionBoard.dump()).status == 200,
              "opening a closed session makes it the active one (the other is closed) and it can be changed again");
        check(body(get(app, "/api/gm/sessions/" + firstId + "/end", gmTok, "10.0.0.1", "POST"))["active"] == "", "ending the session leaves none active");
        check(get(app, "/api/gm/sessions/nope", gmTok).status == 404 && get(app, "/api/gm/sessions/..%2Fx", gmTok).status == 404 && get(app, "/api/gm/sessions/nope/open", gmTok, "10.0.0.1", "POST").status == 404 &&
                  get(app, "/api/gm/sessions/" + firstId + "/open", brenna, "10.0.0.1", "POST").status != 200 && get(app, "/api/gm/sessions/" + firstId, gmTok, "10.0.0.1", "PUT", R"({"name": "  "})").status == 400,
              "an unknown session is a 404; a session needs a name; a player cannot open one");
        const std::string doomedId = body(get(app, "/api/gm/sessions", gmTok, "10.0.0.1", "POST", json({{"campaign", campaignId}, {"name", "To delete"}}).dump())).value("id", "");
        const json afterDelete = body(get(app, "/api/gm/sessions/" + doomedId, gmTok, "10.0.0.1", "DELETE"));
        check(afterDelete["active"] == "" && afterDelete["sessions"].size() == 2 && get(app, "/api/gm/sessions/" + doomedId, gmTok).status == 404 && get(app, "/api/gm/sessions/" + doomedId, gmTok, "10.0.0.1", "DELETE").status == 404 &&
                  get(app, "/api/gm/sessions/" + firstId, gmTok, "10.0.0.1", "DELETE").status == 200 && get(app, "/api/gm/sessions/" + firstId, brenna, "10.0.0.1", "DELETE").status != 200 &&
                  body(get(app, "/api/gm/sessions", gmTok))["sessions"].size() == 1,
              "a session can be deleted (the active one too, and then none is active); an unknown one is a 404; a player cannot");
        // a session of the time before campaigns goes into one called Campaign 1; deleting a campaign deletes its sessions
        test::write(e.prefs + "/sessions/sold-1.json", R"({"name": "Old game", "created": "2026-01-01T10:00:00Z", "ended": "2026-01-01T12:00:00Z", "board": {"items": [], "arrows": []}})");
        const json withOrphan = body(get(app, "/api/gm/campaigns", gmTok));
        std::string oldCampaign;
        for (const json& c : withOrphan["campaigns"])
            if (c["name"] == "Campaign 1") oldCampaign = c["id"].get<std::string>();
        check(!oldCampaign.empty() && body(get(app, "/api/gm/sessions/sold-1", gmTok))["campaign"] == oldCampaign, "a session of the time before campaigns is adopted by a campaign of its own");
        const json afterCampaignDelete = body(get(app, "/api/gm/campaigns/" + oldCampaign, gmTok, "10.0.0.1", "DELETE"));
        check(afterCampaignDelete["campaigns"].size() == 1 && get(app, "/api/gm/sessions/sold-1", gmTok).status == 404 && afterCampaignDelete["sessions"].size() == 1 && get(app, "/api/gm/campaigns/" + oldCampaign, gmTok, "10.0.0.1", "DELETE").status == 404,
              "deleting a campaign deletes its sessions, and only its own");
        // the pictures of the boards
        const std::string tinyPng = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNkYPhfDwAChwGA60e6kgAAAABJRU5ErkJggg==";
        const WebResponse keptPicture = get(app, "/api/gm/board/images", gmTok, "10.0.0.1", "POST", json({{"image", tinyPng}}).dump());
        const std::string pictureId = body(keptPicture).value("id", "");
        const WebResponse servedPicture = get(app, "/api/gm/board/images/" + pictureId, gmTok);
        check(keptPicture.status == 201 && pictureId.starts_with("i") && pictureId.ends_with(".png") && servedPicture.status == 200 && servedPicture.contentType == "image/png" && servedPicture.body.size() > 20 &&
                  get(app, "/api/gm/board/images/" + pictureId, brenna).status != 200,
              "a picture pasted on a board is kept and served back to the GM, with its type");
        // the adventures the GM writes: a pack of their own that the Adventures tab reads
        const std::string adv = "/api/gm/homebrew/adventures";
        const WebResponse madeAdv = get(app, adv, gmTok, "10.0.0.1", "POST", R"({"title": "The Stolen Bell"})");
        const std::string advId = body(madeAdv).value("id", "");
        check(madeAdv.status == 201 && advId == "the-stolen-bell" && get(app, adv, brenna, "10.0.0.1", "POST", R"({"title": "x"})").status != 201 && get(app, adv, gmTok, "10.0.0.1", "POST", R"({"title": "  "})").status == 400 &&
                  body(get(app, adv, gmTok))["adventures"].size() == 1 && body(get(app, adv, gmTok, "10.0.0.1", "POST", R"({"title": "The Stolen Bell"})")).value("id", "") == "the-stolen-bell-2",
              "an adventure is made with a name; the id is its slug, and a second one with the same name gets another");
        const WebResponse advPicture = get(app, adv + "/" + advId + "/images", gmTok, "10.0.0.1", "POST", json({{"image", tinyPng}}).dump());
        const std::string advPicturePath = body(advPicture).value("path", "");
        const json tree = {{"title", "The Stolen Bell"},
                           {"chapters", json::array({{{"id", "c1"}, {"title", "The Village"}, {"kind", "chapter"}, {"body", "A quiet place."}, {"junk", "dropped"},
                                                       {"sections", json::array({{{"id", "c1-inn"}, {"title", "The Inn"}, {"kind", "location"}, {"number", "1"}, {"images", json::array({advPicturePath})}},
                                                                                 {{"id", "c1-gob"}, {"title", "Goblin"}, {"kind", "monster"}, {"creatures", json::array({"core/goblin"})}}})}}})}};
        const WebResponse savedAdv = get(app, adv + "/" + advId, gmTok, "10.0.0.1", "PUT", tree.dump());
        const json readBack = body(get(app, adv + "/" + advId, gmTok));
        check(advPicture.status == 201 && advPicturePath.starts_with("images/uploads/") && savedAdv.status == 200 && readBack["chapters"][0]["sections"].size() == 2 && !readBack["chapters"][0].contains("junk") &&
                  readBack["chapters"][0]["sections"][1]["creatures"][0] == "core/goblin" && readBack["chapters"][0]["sections"][0]["images"][0] == advPicturePath,
              "the tree is saved as sent (only the fields of an adventure) and a picture is kept inside the adventure");
        const json shownAdv = body(get(app, "/api/gm/adventures/" + advId, gmTok));
        const WebResponse servedAdvPicture = get(app, "/api/gm/adventures/" + advId + "/image?path=" + advPicturePath, gmTok);
        check(shownAdv["title"] == "The Stolen Bell" && shownAdv["chapters"][0]["title"] == "The Village" && servedAdvPicture.status == 200 && servedAdvPicture.contentType == "image/png",
              "the Adventures tab reads the GM's adventure and serves its pictures like the book's");
        const json badTree = {{"title", "The Stolen Bell"}, {"chapters", json::array({{{"id", "a"}, {"title", "One"}, {"kind", "chapter"}}, {{"id", "a"}, {"title", "Same id"}, {"kind", "chapter"}}})}};
        check(get(app, adv + "/" + advId, gmTok, "10.0.0.1", "PUT", badTree.dump()).status == 400 &&
                  get(app, adv + "/" + advId, gmTok, "10.0.0.1", "PUT", R"({"title": "x", "chapters": [{"id": "a", "title": "T", "kind": "dragon"}]})").status == 400 &&
                  get(app, adv + "/" + advId, gmTok, "10.0.0.1", "PUT", R"({"title": "x", "chapters": [{"id": "a", "title": "T", "kind": "chapter", "images": ["../secret.png"]}]})").status == 400 &&
                  get(app, adv + "/" + advId, gmTok, "10.0.0.1", "PUT", R"({"title": "x", "chapters": "no"})").status == 400 && get(app, adv + "/" + advId, brenna, "10.0.0.1", "PUT", tree.dump()).status != 200 &&
                  get(app, adv + "/nope", gmTok, "10.0.0.1", "PUT", tree.dump()).status == 404 && body(get(app, adv + "/" + advId, gmTok))["chapters"][0]["title"] == "The Village" &&
                  get(app, adv + "/" + advId + "/images", gmTok, "10.0.0.1", "POST", R"({"image": "bm90IGEgcGljdHVyZQ=="})").status == 400,
              "a tree with repeated ids, an unknown kind, a picture outside images/, or something that is not a picture is refused and nothing changes");
        check(get(app, adv + "/" + advId, gmTok, "10.0.0.1", "DELETE").status == 200 && get(app, adv + "/" + advId, gmTok).status == 404 && body(get(app, adv, gmTok))["adventures"].size() == 1 &&
                  get(app, "/api/gm/adventures/" + advId, gmTok).status == 404,
              "deleting an adventure removes its pack");
        get(app, adv + "/the-stolen-bell-2", gmTok, "10.0.0.1", "DELETE");
        check(get(app, "/api/gm/board/images", gmTok, "10.0.0.1", "POST", json({{"image", "bm90IGEgcGljdHVyZQ=="}}).dump()).status == 400 && get(app, "/api/gm/board/images", gmTok, "10.0.0.1", "POST", R"({"image": "***"})").status == 400 &&
                  get(app, "/api/gm/board/images/..%2Fboard.json", gmTok).status == 404 && get(app, "/api/gm/board/images/i1-2.png", gmTok).status == 404,
              "only pictures are kept; only the ones the server made are served");
        // adventures: a pack with an adventure.yaml (here in the book's data folder) is listed and read by the GM
        test::write(e.data + "/systems/dragonbane/packs/tale/manifest.yaml", "id: tale\nname: A Short Tale\n");
        test::write(e.data + "/systems/dragonbane/packs/tale/adventure.yaml",
                    "title: The Tale\nchapters:\n  - id: one\n    title: First\n    kind: chapter\n    page: 5\n    body: |\n      Line one.\n      Line two.\n    sections:\n      - id: one/gate\n        title: Gate\n        kind: location\n        number: \"1\"\n        page: 6\n        creatures:\n          - core/monster/nobody\n      - id: one/events\n        title: Events\n        kind: table\n        page: 7\n        table: Random Events\n");
        test::write(e.data + "/systems/dragonbane/packs/tale/tables.yaml", "tables:\n  - name: Random Events\n    dice: D6\n    columns:\n      - EVENT\n    rows:\n      - roll: 1-3\n        cells:\n          - A storm\n      - roll: 4-6\n        cells:\n          - Quiet\n  - name: Not Used\n    rows: []\n");
        const json adventures = body(get(app, "/api/gm/adventures", gmTok))["adventures"];
        check(adventures.size() == 1 && adventures[0]["id"] == "tale" && adventures[0]["name"] == "A Short Tale" && adventures[0]["title"] == "The Tale" && adventures[0]["chapters"] == 1,
              "the GM lists the adventures that are loaded (a pack with an adventure.yaml), by the name of the pack");
        const json tale = body(get(app, "/api/gm/adventures/tale", gmTok));
        check(tale["chapters"].size() == 1 && tale["chapters"][0]["sections"].size() == 2 && tale["chapters"][0]["body"].get<std::string>().find("Line two.") != std::string::npos &&
                  tale["tables"].contains("Random Events") && tale["tables"]["Random Events"]["rows"].size() == 2 && tale["tables"]["Random Events"]["dice"] == "D6" && !tale["tables"].contains("Not Used"),
              "an adventure comes with its tree and only the tables its nodes name");
        check(get(app, "/api/gm/adventures", brenna).status != 200 && get(app, "/api/gm/adventures/tale", brenna).status != 200 && get(app, "/api/adventures", brenna).status != 200,
              "a player cannot read the adventures");
        const std::string notesRoute = "/api/gm/adventures/tale/notes";
        check(get(app, notesRoute, gmTok, "10.0.0.1", "PUT", R"({"node": "one/gate", "text": "The guard owes a favor."})").status == 200 &&
                  body(get(app, "/api/gm/adventures/tale", gmTok))["notes"]["one/gate"] == "The guard owes a favor.",
              "the GM's note on a part of the adventure is kept and comes back with the adventure");
        check(get(app, notesRoute, gmTok, "10.0.0.1", "PUT", R"({"node": "one/gate", "text": "   "})").status == 200 && body(get(app, "/api/gm/adventures/tale", gmTok))["notes"].empty(),
              "an empty note removes it");
        check(get(app, notesRoute, gmTok, "10.0.0.1", "PUT", R"({"text": "no node"})").status == 400 && get(app, "/api/gm/adventures/nope/notes", gmTok, "10.0.0.1", "PUT", R"({"node": "x", "text": "y"})").status == 404 &&
                  get(app, notesRoute, brenna, "10.0.0.1", "PUT", R"({"node": "x", "text": "y"})").status != 200,
              "a note needs a node and an adventure that exists; a player cannot write one");
        test::write(e.data + "/systems/dragonbane/packs/tale/images/maps/gate.png", "not really a picture");
        test::write(e.data + "/systems/dragonbane/packs/tale/secret.png", "outside images/");
        const WebResponse picture = get(app, "/api/gm/adventures/tale/image?path=images/maps/gate.png", gmTok);
        check(picture.status == 200 && picture.contentType == "image/png" && picture.body == "not really a picture" && get(app, "/api/gm/adventures/tale/image?path=images/maps/gate.png", brenna).status != 200,
              "a picture of the adventure is served to the GM, with its type");
        check(get(app, "/api/gm/adventures/tale/image?path=secret.png", gmTok).status == 404 && get(app, "/api/gm/adventures/tale/image?path=images/../secret.png", gmTok).status == 404 &&
                  get(app, "/api/gm/adventures/tale/image?path=images/maps/missing.png", gmTok).status == 404 && get(app, "/api/gm/adventures/tale/image?path=images/maps/gate.png.exe", gmTok).status == 404 &&
                  get(app, "/api/gm/adventures/tale/image", gmTok).status == 404,
              "only a picture under the adventure's images folder can be asked for: no other file, no way out of it");
        check(get(app, "/api/gm/adventures/nope", gmTok).status == 404 && get(app, "/api/gm/adventures/..%2Fcore", gmTok).status == 404, "an unknown adventure is a 404, and an id cannot leave the packs folder");
        // looking into the other packs (Core included) and house-ruling a card of them: a card of the GM's pack that replaces it
        const json packList = body(get(app, "/api/gm/homebrew/packs", gmTok))["packs"];
        check(packList.size() >= 2 && packList[0]["editable"] == true && packList[1]["id"] == "core" && packList[1]["editable"] == false && get(app, "/api/gm/homebrew/packs", brenna).status != 200,
              "the GM can look into every pack: their own first (the only one that can be changed), then Core");
        const json coreAbilities = body(get(app, "/api/gm/homebrew/abilities?pack=core", gmTok));
        check(coreAbilities["entries"].size() > 0 && coreAbilities["canReplace"] == true && coreAbilities["entries"][0].contains("key") && coreAbilities["entries"][0]["key"].get<std::string>().starts_with("core/ability/") &&
                  get(app, "/api/gm/homebrew/abilities?pack=nope", gmTok).status == 404 && get(app, "/api/gm/homebrew/abilities?pack=..%2Fx", gmTok).status == 404,
              "Core's cards are listed with the key a house rule would replace; an unknown pack is a 404");
        const std::string ruledName = coreAbilities["entries"][0]["name"].get<std::string>(), ruledKey = coreAbilities["entries"][0]["key"].get<std::string>();
        const json ruleBody = {{"name", ruledName}, {"description", "Our table plays it this way."}, {"houseRuleOf", {{"pack", "core"}, {"name", ruledName}}}};
        const WebResponse houseRule = get(app, "/api/gm/homebrew/abilities", gmTok, "10.0.0.1", "POST", ruleBody.dump());
        const json afterRule = body(get(app, "/api/gm/homebrew/abilities?pack=core", gmTok));
        const json mineNow = body(get(app, "/api/gm/homebrew/abilities", gmTok));
        check(houseRule.status == 201 && body(houseRule)["replaces"] == ruledKey && mineNow["entries"].size() == 1 && afterRule["entries"][0]["houseRuled"] == true,
              "a house rule is saved in the GM's pack with the key it replaces, and Core's list says it has one");
        check(get(app, "/api/gm/homebrew/abilities", gmTok, "10.0.0.1", "POST", ruleBody.dump()).status == 400 &&
                  get(app, "/api/gm/homebrew/traps", gmTok, "10.0.0.1", "POST", R"({"name": "X", "houseRuleOf": {"pack": "core", "name": "Spike Trap"}})").status == 400,
              "one house rule per card, and only cards can be replaced (a trap cannot)");
        const json replacedAbility = body(get(app, "/api/gm/content/abilities", gmTok));
        bool changedBy = false;
        for (const json& sp : replacedAbility["entries"]) changedBy |= sp["key"] == ruledKey && sp["editedBy"] == "Homebrew" && sp["homebrew"] == true;
        check(changedBy, "the replaced card says who changed it");
        get(app, "/api/gm/homebrew/abilities/0?name=" + ruledName, gmTok, "10.0.0.1", "DELETE");
        // the GM can change kin, profession and school on a sheet (a player cannot: see the sheet-editing checks)
        const json gmSheet = body(get(app, "/api/gm/characters/" + customId, gmTok));
        check(gmSheet["doc"].contains("kin") && gmSheet["doc"].contains("profession") && gmSheet["doc"].contains("school"), "the GM's editable sheet carries kin, profession and school");
        const WebResponse kinEdit = get(app, "/api/gm/characters/" + customId, gmTok, "10.0.0.1", "PATCH",
                                        R"({"set": {"kin": {"key": "", "name": "Halfling"}, "profession": {"key": "", "name": "Scholar"}, "school": ""}})");
        const json edited = body(kinEdit);
        check(kinEdit.status == 200 && edited["kin"]["name"] == "Halfling" && edited["profession"]["name"] == "Scholar", "the GM changes the kin and the profession of a character");
        check(get(app, "/api/gm/characters/" + customId, gmTok, "10.0.0.1", "PATCH", R"({"set": {"kin": {}}})").status == 400, "a kin needs a name");
        get(app, "/api/gm/characters/" + customId, gmTok, "10.0.0.1", "DELETE");
        check(get(app, "/api/gm/creation", brenna).status != 200 && get(app, "/api/gm/creation/random", brenna, "10.0.0.1", "POST", "{}").status != 200, "players cannot use the creator");
        get(app, "/api/gm/characters/" + builtId, gmTok, "10.0.0.1", "DELETE");
        // and what it deletes is gone: a deleted character leaves the list
        const std::string newCharId = body(newChar).value("id", "");
        check(!newCharId.empty(), "the new character has an id");
        check(get(app, "/api/gm/characters/" + newCharId, gmTok, "10.0.0.1", "DELETE").status == 200, "a character can be deleted from the GM page");
        bool stillListed = false;
        for (const json& c : body(get(app, "/api/gm/characters", gmTok))["characters"]) stillListed |= c["id"] == newCharId;
        check(!stillListed, "a deleted character is no longer listed");
    }
    check(get(app, "/api/me", brenna, "10.0.0.1", "PATCH", std::string(70 * 1024, ' ')).status == 413, "a body over the limit is refused");
    check(get(app, "/api/me", brenna, "10.0.0.1", "POST", "{}").status == 405 && get(app, "/api/me", brenna, "10.0.0.1", "DELETE").status == 405 &&
              get(app, "/api/content", brenna, "10.0.0.1", "POST", "{}").status == 405 && get(app, "/api/chat", brenna).status == 404,
          "a player has one write, PATCH /me; the chat is gone");
    check(contains(get(app, "/api/me", brenna).headers.at("Content-Security-Policy"), "blob:"), "the page may show a picture it fetched");

    int refused = 0;
    for (int i = 0; i < 80; ++i) refused += get(app, "/api/me", garmander, "10.0.0.2", "PATCH", R"({"set": {}})").status == 429;
    check(refused >= 15 && get(app, "/api/me", brenna, "10.0.0.1", "PATCH", R"({"set": {}})").status != 429, "someone hammering the server is slowed down, and only they are");
}

void editing() {
    Env e = makeEnv("editing");
    WebApp app(e.config);
    const std::string brenna = tokenOf(app, "Brenna"), garmander = tokenOf(app, "Garmander");
    const std::string brennaId = byName(app, "Brenna")->id;
    const std::string file = e.prefs + "/characters/" + brennaId + ".yaml";
    auto patch = [&](const std::string& token, const std::string& set) { return get(app, "/api/me", token, "10.0.0.1", "PATCH", "{\"set\": " + set + "}"); };

    const json me = body(get(app, "/api/me", brenna));
    check(me["doc"]["hp"] == 10 && me["doc"]["attributes"]["strength"] == 15 && me["doc"]["skills"].is_array() && me["issues"].empty() && me["locked"] == false && me["revision"].is_number(),
          "the sheet comes with the raw fields the editor works on, its open issues, and whether it is locked");
    check(!me["doc"].contains("kin") && !me["doc"].contains("id") && !me["doc"].contains("reviews") && !me["doc"].contains("created_at"), "and not the parts a player cannot change");

    // a plain edit
    WebResponse r = patch(brenna, R"({"hp": 7, "attributes": {"STR": 16}, "nickname": "Grimmer"})");
    json after = body(r);
    check(r.status == 200 && after["hp"]["current"] == 7 && after["attributes"][0]["value"] == 16 && after["nickname"] == "Grimmer" && after["revision"].get<int>() == me["revision"].get<int>() + 1 && after["derived"]["damageBonus"][0]["value"] == "D4",
          "an edit is applied and the answer is the new sheet, derived numbers recomputed");
    check(body(get(app, "/api/me", brenna))["hp"]["current"] == 7 && readJson(file)["hp"] == 7 && readJson(file)["attributes"]["constitution"] == 13 && readJson(file)["player"] == "Sebastián", "it is in the file, and the rest of the file is untouched");
    ChangeLog log;
    log.setPrefDir(e.prefs + "/");
    const auto entries = log.entries(brennaId);
    check(entries.size() == 1 && entries[0].by == "player" && contains(entries[0].summary, "HP 10 → 7") && contains(entries[0].summary, "Strength 15 → 16") && entries[0].before["hp"] == 10, "the GM's log records who changed what, and what it was");
    check(body(get(app, "/api/me", garmander))["nickname"] != "Grimmer", "another player's sheet is untouched: the token picks the character, nothing else does");

    // everything a player may change
    r = patch(brenna, R"({"skills": [{"name": "Axes", "key": "core/skill/axes", "attribute": "STR", "level": 13, "trained": true, "marked": true}],
                          "inventory": [{"name": "Torch"}, {"name": "Rope", "count": 2, "note": "50 ft"}], "tiny_items": ["a bone whistle"], "coins": {"gold": 4},
                          "conditions": ["Scared"], "weapons": [{"name": "Axe"}], "armor": null, "helmet": {"name": "Cap"}, "hp_bonus": 2,
                          "abilities": [{"name": "Veteran"}, {"name": "Robust"}], "spells": [], "age": "old", "weakness": "Fear of heights", "notes": "<script>alert(1)</script>"})");
    after = body(r);
    check(r.status == 200 && after["skills"].size() > 0 && after["equipment"]["inventory"].size() == 2 && after["equipment"]["coins"]["gold"] == 4 && after["conditions"][3]["active"] == true &&
              after["equipment"]["helmet"]["name"] == "Cap" && after["equipment"]["armor"].is_null() && after["hp"]["max"] == 15 && after["age"]["id"] == "old" && after["about"]["notes"] == "<script>alert(1)</script>",
          "attributes, skills, items, coins, conditions, gear, maximum HP, age and text: all of it can be changed");
    const json* axes = find(after["skills"], "name", "Axes");
    check(axes && (*axes)["level"] == 13 && (*axes)["marked"] == true, "including an advancement mark");

    // refusing what is not the player's
    for (const char* bad : {R"({"kin": {"name": "Elf"}})", R"({"profession": {"name": "Mage"}})", R"({"school": "Animism"})", R"({"id": "c-x"})", R"({"revision": 1})", R"({"locked": false})", R"({"reviews": {}})", R"({"player": "x"})"}) {
        check(patch(brenna, bad).status == 400, std::string("a player cannot change: ") + bad);
    }
    check(patch(brenna, R"({"hp": "ten"})").status == 400 && patch(brenna, R"({"attributes": {"STR": "big"}})").status == 400 && patch(brenna, R"({"inventory": "everything"})").status == 400, "wrong types are 400, and say why");
    check(contains(patch(brenna, R"({"hp": "ten"})").body, "whole number"), "with a message the player can read");
    check(get(app, "/api/me", brenna, "10.0.0.1", "PATCH", "not json").status == 400 && get(app, "/api/me", brenna, "10.0.0.1", "PATCH", "{}").status == 400 && get(app, "/api/me", "", "10.0.0.1", "PATCH", "{}").status == 401,
          "a body that is not a set is 400; no token is 401");

    // breaking the rules is allowed, and flagged
    std::string many = "[";
    for (int i = 0; i < 14; ++i) many += std::string(i ? "," : "") + "{\"name\": \"Stone " + std::to_string(i) + "\"}";
    many += "]";
    r = patch(brenna, "{\"inventory\": " + many + ", \"attributes\": {\"INT\": 19}, \"hp\": 40}");
    after = body(r);
    std::set<std::string> flagged;
    for (const json& i : after["issues"]) flagged.insert(i["key"]);
    check(r.status == 200 && flagged.count("encumbrance") && flagged.count("attr:intelligence") && flagged.count("hp") && after["issues"][0]["status"] == "pending" && after["equipment"]["inventory"].size() == 14,
          "carrying too much, an attribute above 18, HP above the maximum: all allowed, all flagged as pending");

    // the GM rules on it (the app does this through the same file)
    json judged;
    jsonParse(readText(file), judged, nullptr);
    sheet::review(judged, "encumbrance", true);
    sheet::review(judged, "attr:intelligence", false);
    json ruling = json::object();
    ruling["reviews"] = judged["reviews"];
    check(sheet::editFile(file, brennaId, ruling, false, &log).ok, "the GM approves the load and rejects the attribute");
    after = body(get(app, "/api/me", brenna));
    std::map<std::string, std::string> status;
    for (const json& i : after["issues"]) status[i["key"]] = i["status"];
    check(!status.count("encumbrance") && status["attr:intelligence"] == "rejected" && status["hp"] == "pending", "approved: it is normal now; rejected: it stays, marked so; the rest still waits");
    r = patch(brenna, R"({"attributes": {"INT": 14}, "hp": 10})");
    after = body(r);
    check(after["issues"].empty(), "the player fixes the rest by hand, and the flags go away (the approved load stays approved while it stays the same)");
    check(readJson(file).contains("reviews") && readJson(file)["reviews"].contains("encumbrance"), "the ruling is kept in the file while what it judged is unchanged");
    r = patch(brenna, R"({"inventory": [{"name": "Torch"}]})");
    check(body(r)["issues"].empty() && !readJson(file).contains("reviews"), "and forgotten once the problem is fixed");
    r = patch(brenna, "{\"inventory\": " + many + "}");
    check(body(r)["issues"].size() == 1 && body(r)["issues"][0]["key"] == "encumbrance" && body(r)["issues"][0]["status"] == "pending", "so the same problem later is judged again, not waved through"); 

    // the lock
    Character lockedSheet;
    Character::fromJson(readText(file), lockedSheet, nullptr);
    lockedSheet.locked = true;
    test::write(file, lockedSheet.toJson());
    r = patch(brenna, R"({"hp": 1})");
    check(r.status == 423 && contains(r.body, "locked") && body(get(app, "/api/me", brenna))["locked"] == true, "a locked sheet refuses the player and says so");
    check(sheet::editFile(file, brennaId, body(get(app, "/api/health")).is_null() ? json() : json{{"locked", false}}, false, nullptr).ok && patch(brenna, R"({"hp": 2})").status == 200, "until the GM unlocks it");

    // speed: a player dragging a number sends many edits
    int failures = 0;
    for (int i = 0; i < 40; ++i) failures += patch(garmander, "{\"hp\": " + std::to_string(i % 9 + 1) + "}").status != 200;
    check(failures == 0, "forty quick edits in a row are fine");
}

void rules() {
    Env e = makeEnv("rules");
    WebApp app(e.config);
    const std::string token = tokenOf(app, "Brenna");
    const json summary = body(get(app, "/api/content", token));
    std::vector<std::string> types, packs;
    for (const json& t : summary["types"]) types.push_back(t["id"]);
    for (const json& p : summary["packs"]) packs.push_back(p["id"]);
    check(types == std::vector<std::string>{"spells", "abilities", "skills", "kin", "professions", "weapons", "armor", "gear", "tiny", "creatures"}, "the types on offer: the same as the GM's, the tiny items and creatures included, no tables");
    check(packs == std::vector<std::string>{"core", "frostmarch"}, "packs: Core and homebrew; the fixture's settings.yaml switches hidden-pack off");
    std::vector<std::string> names;
    const json allSpells = body(get(app, "/api/content/spells", token));      // (kept in a variable: a range over a temporary would dangle)
    for (const json& s : allSpells["entries"]) names.push_back(s["name"]);
    std::sort(names.begin(), names.end());
    std::string listed;
    for (const std::string& n : names) listed += n + "; ";
    check(names == std::vector<std::string>{"Blizzard Call", "Frost Nip", "Rime Ward"}, "spells of Core and of the enabled homebrew only (got: " + listed + ")");
    const json found = body(get(app, "/api/content/spells?q=blizzard", token))["entries"];
    check(found.size() == 1 && found[0]["name"] == "Blizzard Call" && found[0]["source"] == "Homebrew · Frostmarch" && found[0]["homebrew"] == true &&
              contains(found[0]["body"], "swirling storm"),
          "search finds homebrew, marked with its source");
    check(body(get(app, "/api/content/spells?q=zzzzz", token))["entries"].empty(), "nothing found is an empty list");
    check(body(get(app, "/api/content/abilities?q=blizzard", token))["entries"].empty(), "a search stays inside its type");
    check(get(app, "/api/content/nonsense", token).status == 404, "an unknown type is a 404");
    test::write(e.prefs + "/settings.yaml", "format: 1\ndisabled_packs:\n  - hidden-pack\n  - frostmarch\n");
    check(body(get(app, "/api/content/spells", token))["entries"].empty(), "when the GM switches a pack off, players stop seeing it");
    test::write(e.prefs + "/settings.yaml", "format: 1\n");
    check(body(get(app, "/api/content/spells", token))["entries"].size() == 4, "and when it is switched on again, the hidden pack shows up");
}

void liveUpdates() {
    Env e = makeEnv("live");
    WebApp app(e.config);
    const std::string token = tokenOf(app, "Brenna");
    json j = readJson(charFile(e, app, "Brenna"));
    j["hp"] = 3;
    j["conditions"] = json::array({"Scared", "Dazed"});
    test::write(charFile(e, app, "Brenna"), j.dump());
    const json me = body(get(app, "/api/me", token));
    std::vector<std::string> active;
    for (const json& c : me["conditions"])
        if (c["active"] == true) active.push_back(c["name"]);
    check(me["hp"]["current"] == 3 && active == std::vector<std::string>{"Scared", "Dazed"}, "a change made in the GM app shows up on the next request");

    // the GM app does not write atomically: a request can land in the middle of a save
    const std::string file = charFile(e, app, "Brenna");
    const std::string good = readText(file);
    test::write(file, good.substr(0, 200));
    const WebResponse during = get(app, "/api/me", token);
    check(during.status == 200 && body(during)["name"] == "Brenna", "a half-written file: the last good version is still served");
    json finished;
    jsonParse(good, finished, nullptr);
    finished["hp"] = 7;
    test::write(file, finished.dump(2));
    check(body(get(app, "/api/me", token))["hp"]["current"] == 7, "and the finished save is picked up");
    check(app.access().tokens().at(byName(app, "Brenna")->id) == token, "the player kept their token through it all");
}

void tokens() {
    Env e = makeEnv("tokens");
    WebApp app(e.config);
    const json saved = readJson(e.prefs + "/web-access.yaml");
    check(jsonStr(saved, "base_url") == "http://players.test" && saved["tokens"].size() == 4, "web-access.yaml records the address and a token per character");
    bool shape = true;
    std::set<std::string> distinct;
    for (auto it = saved["tokens"].begin(); it != saved["tokens"].end(); ++it) {
        const std::string t = it.value();
        shape &= t.size() == 8 && t.find_first_not_of("0123456789abcdef") == std::string::npos;
        distinct.insert(t);
    }
    check(shape && distinct.size() == 4, "8 hex digits each, all different");
    bool neverANumber = true;                                    // yaml would turn 12345678 or 1e234567 into a number and the token would be lost
    for (int i = 0; i < 20000; ++i) {
        const std::string t = WebAccess::newToken();
        const size_t e = t.find('e');
        const auto digits = [](const std::string& s) { return !s.empty() && s.find_first_not_of("0123456789") == std::string::npos; };
        neverANumber &= !digits(t) && !(e != std::string::npos && digits(t.substr(0, e)) && digits(t.substr(e + 1)));
    }
    check(neverANumber, "a token never reads back from the yaml file as a number");
    const std::string brennaId = byName(app, "Brenna")->id;
    check(app.access().linkFor(brennaId) == "http://players.test/?t=" + std::string(saved["tokens"][brennaId]), "the personal link");

    check(webLinkFor(e.prefs, brennaId) == app.access().linkFor(brennaId) && webLinkFor(e.prefs, "c-nobody").empty() && webLinkFor(e.root + "/nowhere", brennaId).empty(),
          "the GM app reads the same link from web-access.yaml");

    WebApp restarted(e.config);
    check(restarted.access().tokens() == app.access().tokens(), "a restart keeps every link working");

    const std::string old = tokenOf(app, "Brenna");
    const std::string fresh = app.access().regenerate(brennaId);
    check(fresh != old && get(app, "/api/me", old).status == 401 && get(app, "/api/me", fresh).status == 200, "regenerating: the old link stops working at once");

    const std::string groddy = tokenOf(app, "Groddy");
    const std::string groddyFile = charFile(e, app, "Groddy");
    SDL_RemovePath(groddyFile.c_str());
    check(get(app, "/api/me", groddy).status == 401 && byName(app, "Groddy") == nullptr, "a deleted character has no access any more");

    // a character created while the server runs can sign in right away
    json c = readJson(charFile(e, app, "Brenna"));
    c["id"] = "c-newcomer";
    c["name"] = "Newcomer";
    test::write(e.prefs + "/characters/c-newcomer.yaml", c.dump()); // JSON is valid YAML
    get(app, "/api/me", fresh);                          // any request notices the new file
    const std::string token = app.access().tokens().count("c-newcomer") ? app.access().tokens().at("c-newcomer") : std::string();
    check(token.size() == 8 && body(get(app, "/api/me", token))["name"] == "Newcomer", "a new character gets a link and can use it immediately");
}

// Characters of more than one game system: the server's routes are the same for all; each sheet is shown by the module of its system,
// and one of a system this program has none for still lists, signs in and shows who it is.
void gameSystems() {
    Env e = makeEnv("systems");
    test::write(e.prefs + "/characters/c-visitor.yaml", "format: 1\nsystem: othergame\nname: Visitor\nplayer: Ana\nlevel: 3\nnotes: From elsewhere\n");
    WebApp app(e.config);
    const std::string gmTok = app.access().gmToken();
    check(app.system().id == "dragonbane", "the server runs the system the settings name (the default one when they name none)");

    const json list = body(get(app, "/api/gm/characters", gmTok));
    check(list["system"]["id"] == "dragonbane" && list["system"]["ruleset"] == "dragonbane" && list["system"]["creator"] == true, "the GM's list says which system runs and that it has a creator");
    json visitor, brenna;
    for (const json& c : list["characters"]) {
        if (c["name"] == "Visitor") visitor = c;
        if (c["name"] == "Brenna") brenna = c;
    }
    check(brenna["system"] == "dragonbane" && brenna["ruleset"] == "dragonbane" && !brenna.value("kin", "").empty() && !brenna.contains("unsupported"),
          "a Dragonbane character: its system, and what its module says of it (kin, profession...)");
    check(visitor["system"] == "othergame" && visitor["unsupported"] == true && visitor["player"] == "Ana" && !visitor["link"].get<std::string>().empty(),
          "a character of a system this program has no module for is listed, with its player and its link");

    const json sheet = body(get(app, "/api/gm/characters/c-visitor", gmTok));
    check(sheet["unsupported"] == true && sheet["system"] == "othergame" && sheet["name"] == "Visitor" && sheet["doc"]["notes"] == "From elsewhere" && !sheet.contains("hp"),
          "its sheet says who it is, and nothing of the rules it does not know");
    const std::string token = app.access().tokens().at("c-visitor");
    check(get(app, "/api/me", token).status == 200 && body(get(app, "/api/me", token))["unsupported"] == true, "its player can still sign in");
    check(get(app, "/api/me", token, "10.0.0.1", "PATCH", R"({"set": {"notes": "x"}})").status == 400, "but nothing can be edited without the rules of its system");
    check(readText(e.prefs + "/characters/c-visitor.yaml").find("level: 3") != std::string::npos, "and its file is never touched");

    const json mine = body(get(app, "/api/me", tokenOf(app, "Brenna")));
    check(mine["system"] == "dragonbane" && mine["ruleset"] == "dragonbane" && mine.contains("hp"), "a Dragonbane sheet says which system and ruleset it is for");
    const json content = body(get(app, "/api/content", tokenOf(app, "Brenna")));
    check(content["system"]["id"] == "dragonbane" && content["types"][0]["id"] == "spells" && content["types"][0]["kind"] == "spell",
          "the Reference says which system it is, and which kind each page lists");

    const WebResponse made = get(app, "/api/gm/characters", gmTok, "10.0.0.1", "POST", R"({"name": "Fresh"})");
    check(made.status == 201 && readText(e.prefs + "/characters/" + body(made)["id"].get<std::string>() + ".yaml").find("dragonbane") != std::string::npos,
          "a new character is made for the system that runs, and its file says so");
}

// The GM switches the game system from the page: everything is read again for it, and the characters of the other one wait in their campaigns.
void switchingSystems() {
    Env e = makeEnv("switch");
    test::write(e.data + "/systems/othergame/system.yaml",
                "id: othergame\nname: Other Game\nruleset: othergame\ncategories:\n  - {key: ancestry, file: ancestries, title: Ancestries, loader: card}\n"
                "  - {key: monster, file: creatures, title: Creatures, loader: creature}\n");
    test::write(e.data + "/systems/othergame/packs/core/creatures.yaml", "creatures:\n  - name: Wolf\n    kind: animal\n    statblocks:\n      - fields:\n          HP: 12\n");
    // an adventure of no system: its cast says who each creature is, and the stat block Dragonbane gives the boss
    test::write(e.data + "/adventures/vale/manifest.yaml", "id: vale\nname: The Vale\nsystem: any\n");
    test::write(e.data + "/adventures/vale/adventure.yaml",
                "title: The Vale\nchapters:\n  - id: one\n    title: First\n    kind: chapter\n    creatures:\n      - boss\n      - wolf\n      - core/monster/bestiary-secret-boss\n");
    test::write(e.data + "/adventures/vale/cast.yaml",
                "cast:\n  - id: boss\n    name: The Boss\n    kind: monster\n    description: Big.\n    image: images/boss.png\n    stats:\n      dragonbane: core/monster/bestiary-secret-boss\n"
                "  - id: wolf\n    name: Wolf\n    kind: animal\n");
    test::write(e.data + "/systems/othergame/packs/core/manifest.yaml", "format: 1\nid: core\nname: Other Core\nsystem: othergame\n");
    test::write(e.data + "/systems/othergame/packs/core/ancestries.yaml", "ancestries:\n  - name: Gnomish\n    description: Small and clever.\n");
    WebApp app(e.config);
    const std::string gmTok = app.access().gmToken();
    const std::string brenna = tokenOf(app, "Brenna");

    const json systems = body(get(app, "/api/gm/systems", gmTok));
    check(systems["active"] == "dragonbane" && systems["systems"].size() == 2 && systems["systems"][0]["sheet"] == true && systems["systems"][1]["sheet"] == false,
          "the GM sees the systems installed, which runs, and which have a sheet");
    check(get(app, "/api/gm/systems", brenna).status != 200 && get(app, "/api/gm/system", brenna, "10.0.0.1", "PUT", R"({"id": "othergame"})").status != 200,
          "only the GM picks the system");
    check(get(app, "/api/gm/system", gmTok, "10.0.0.1", "PUT", R"({"id": "nowhere"})").status == 404 && app.system().id == "dragonbane", "a system that is not installed is refused");

    const json valeHere = body(get(app, "/api/gm/adventures/vale", gmTok))["creatures"];
    check(valeHere["boss"]["key"] == "core/monster/bestiary-secret-boss" && valeHere["boss"]["match"] == "cast" && valeHere["boss"]["name"] == "Secret Boss" &&
              valeHere["boss"]["profile"]["image"] == "images/boss.png",
          "in Dragonbane the boss of an adventure of no system has the stat block its cast gives it");
    check(valeHere["wolf"]["key"].is_null() && valeHere["wolf"]["profile"]["name"] == "Wolf" && valeHere["wolf"]["name"] == "Wolf",
          "a creature the system has no stat block for is shown by its profile");
    check(valeHere["core/monster/bestiary-secret-boss"]["key"] == "core/monster/bestiary-secret-boss" && valeHere["core/monster/bestiary-secret-boss"]["profile"]["name"] == "The Boss",
          "a node that names a stat block (an adventure from before the cast) finds who it is in the cast");

    const WebResponse made = get(app, "/api/gm/campaigns", gmTok, "10.0.0.1", "POST", R"({"name": "Both"})");
    const std::string campaign = body(made)["id"].get<std::string>();

    const WebResponse switched = get(app, "/api/gm/system", gmTok, "10.0.0.1", "PUT", R"({"id": "othergame"})");
    check(switched.status == 200 && body(switched)["active"] == "othergame" && app.system().id == "othergame" &&
              readText(e.prefs + "/settings.yaml").find("othergame") != std::string::npos,
          "switching: the settings say the new one, and the server runs it at once");
    const json content = body(get(app, "/api/content", brenna));
    check(content["system"]["id"] == "othergame" && content["types"].size() == 2 && content["types"][0]["id"] == "ancestries" && content["types"][0]["count"] == 1,
          "the Reference is the other system's now");

    const json me = body(get(app, "/api/me", brenna));
    check(me["asleep"] == true && me["systemName"] == "Dragonbane" && me["running"]["name"] == "Other Game" && !me.contains("hp"),
          "a Dragonbane player still signs in: the page says the table is playing another system");
    check(get(app, "/api/me", brenna, "10.0.0.1", "PATCH", R"({"set": {"notes": "x"}})").status == 409, "and the sheet waits: nothing is changed meanwhile");
    json listed;
    for (const json& c : body(get(app, "/api/gm/characters", gmTok))["characters"])
        if (c["name"] == "Brenna") listed = c;
    check(listed["asleep"] == true && listed["systemName"] == "Dragonbane" && !listed.contains("kin"), "the GM's list marks it as of the other system");
    check(body(get(app, "/api/gm/characters", gmTok))["system"]["id"] == "othergame", "and a new character would be of the one that runs");
    bool valeThere = false;
    for (const json& a : body(get(app, "/api/gm/adventures", gmTok))["adventures"]) valeThere = valeThere || a["id"] == "vale";
    const json valeThere2 = body(get(app, "/api/gm/adventures/vale", gmTok))["creatures"];
    check(valeThere && valeThere2["boss"]["key"].is_null() && valeThere2["boss"]["profile"]["description"] == "Big." && valeThere2["boss"]["name"] == "The Boss",
          "the adventure is there with the other system: the boss, who has no stat block in it, by its profile");
    check(valeThere2["wolf"]["key"] == "core/monster/wolf" && valeThere2["wolf"]["match"] == "name", "and the wolf by the other system's own Wolf");
    bool campaignThere = false;
    for (const json& c : body(get(app, "/api/gm/campaigns", gmTok))["campaigns"]) campaignThere = campaignThere || c["id"] == campaign;
    check(campaignThere, "campaigns are of no system: they are there whichever runs");

    check(get(app, "/api/gm/system", gmTok, "10.0.0.1", "PUT", R"({"id": "dragonbane"})").status == 200 && app.system().id == "dragonbane", "and back");
    const json again = body(get(app, "/api/me", brenna));
    check(!again.contains("asleep") && again.contains("hp") && body(get(app, "/api/content", brenna))["types"][0]["id"] == "spells",
          "its sheet and its Reference are back as they were");
}

void guessing() {
    Env e = makeEnv("guess");
    e.config.maxFailures = 5;
    WebApp app(e.config);
    for (int i = 0; i < 5; ++i) get(app, "/api/me", "wrong-token-number-" + std::to_string(i) + "-xxxxxxxx", "6.6.6.6");
    check(get(app, "/api/me", tokenOf(app, "Brenna"), "6.6.6.6").status == 429, "after repeated failures an address is blocked, even with a valid token");
    check(get(app, "/api/me", tokenOf(app, "Brenna"), "7.7.7.7").status == 200, "other addresses are not affected");
    long long clock = 0;
    Env e2 = makeEnv("guess2");
    e2.config.maxFailures = 2;
    e2.config.failureWindowMs = 1000;
    WebApp timed(e2.config, [&clock] { return clock; });
    get(timed, "/api/me", "bad-token-1-xxxxxxxxxxxx", "8.8.8.8");
    get(timed, "/api/me", "bad-token-2-xxxxxxxxxxxx", "8.8.8.8");
    check(get(timed, "/api/me", tokenOf(timed, "Brenna"), "8.8.8.8").status == 429, "blocked inside the window");
    clock = 1500;
    check(get(timed, "/api/me", tokenOf(timed, "Brenna"), "8.8.8.8").status == 200, "and allowed again once the window has passed");
}

void staticClient() {
    Env e = makeEnv("static");
    const std::string dist = e.root + "/client-dist";
    test::write(dist + "/index.html", "<!doctype html><title>players</title>");
    test::write(dist + "/assets/app.js", "console.log(1)");
    test::write(e.root + "/secret.txt", "not for browsers");
    e.config.staticDir = dist;
    WebApp app(e.config);
    const WebResponse root = get(app, "/");
    check(root.status == 200 && contains(root.body, "<title>players</title>") && root.contentType.find("text/html") == 0, "the client's index is served");
    check(root.headers.at("X-Content-Type-Options") == "nosniff" && root.headers.at("Referrer-Policy") == "no-referrer" && root.headers.at("X-Frame-Options") == "DENY" &&
              contains(root.headers.at("Content-Security-Policy"), "default-src 'self'"),
          "security headers");
    check(contains(get(app, "/sheet").body, "players"), "a deep link falls back to the app");
    const WebResponse js = get(app, "/assets/app.js");
    check(js.status == 200 && js.contentType.contains("javascript") && js.body == "console.log(1)" && contains(js.headers.at("Cache-Control"), "max-age"),
          "assets are served with their type and cached");
    check(!contains(get(app, "/../secret.txt").body, "not for browsers") && !contains(get(app, "/assets/../../secret.txt").body, "not for browsers"), "a path cannot climb out of the client's folder");
    check(get(app, "/", "", "1.1.1.1", "POST").status == 405, "the client is read-only too");
    check(get(app, "/api/nope").status == 401, "unknown API paths are not the app either");
    check(get(app, "/api/me").headers.at("Cache-Control") == "no-store", "API answers are never cached");
    e.config.staticDir = e.root + "/missing";
    WebApp none(e.config);
    check(get(none, "/").status == 200 && contains(get(none, "/").body, "API is running") && get(none, "/sheet").status == 404, "without a built client the API still runs");
}

void overHttp() {
    Env e = makeEnv("http");
    const std::string dist = e.root + "/client-dist";
    test::write(dist + "/index.html", "<!doctype html><title>players</title>");
    e.config.staticDir = dist;
    WebApp app(e.config);
    WebServer server(app);
    const int port = server.start("127.0.0.1", 0);
    check(port > 0, "the server binds a port");
    if (port <= 0) return;
    httplib::Client cli("127.0.0.1", port);
    cli.set_connection_timeout(5);
    const std::string token = tokenOf(app, "Brenna");
    auto health = cli.Get("/api/health");
    check(health && health->status == 200 && contains(health->body, "true"), "GET /api/health over HTTP");
    auto denied = cli.Get("/api/me");
    check(denied && denied->status == 401, "no token: 401 over HTTP");
    auto me = cli.Get("/api/me", {{"Authorization", "Bearer " + token}});
    check(me && me->status == 200 && me->get_header_value("Content-Type").find("application/json") == 0 && jsonStr(body(WebResponse{200, "", me->body, {}}), "name") == "Brenna" &&
              me->get_header_value("Cache-Control") == "no-store" && me->get_header_value("X-Frame-Options") == "DENY",
          "GET /api/me with a Bearer token over HTTP: JSON, no-store, security headers");
    auto q = cli.Get("/api/content/spells?q=nip", {{"Authorization", "Bearer " + token}});
    check(q && q->status == 200 && contains(q->body, "Frost Nip") && !contains(q->body, "Rime Ward"), "the query string reaches the app");
    auto post = cli.Post("/api/me", "{}", "application/json");
    check(post && (post->status == 401 || post->status == 405), "a POST is not a way in");
    auto page = cli.Get("/sheet");
    check(page && page->status == 200 && contains(page->body, "players"), "a deep link over HTTP falls back to the client");
    auto climb = cli.Get("/assets/%2e%2e/%2e%2e/secret.txt");
    check(climb && !contains(climb->body, "not for browsers"), "an encoded path cannot climb out either");
    server.stop();
}

// Behind a tunnel every request comes from the tunnel: failed attempts must be counted per real client, or one guesser
// would lock out all the players.
void behindProxy() {
    Env e = makeEnv("proxy");
    e.config.maxFailures = 3;
    e.config.trustProxy = true;
    WebApp app(e.config);
    WebServer server(app);
    const int port = server.start("127.0.0.1", 0);
    check(port > 0, "the server binds a port (proxy mode)");
    if (port <= 0) return;
    httplib::Client cli("127.0.0.1", port);
    const std::string token = tokenOf(app, "Brenna");
    auto as = [&](const std::string& client, const std::string& bearer) { return cli.Get("/api/me", {{"Authorization", "Bearer " + bearer}, {"X-Forwarded-For", client}}); };
    for (int i = 0; i < 3; ++i) as("203.0.113.9", "wrong-token-number-" + std::to_string(i) + "-xxxxxxxx");
    auto guesser = as("203.0.113.9", token);
    auto player = as("198.51.100.7", token);
    check(guesser && guesser->status == 429, "the client that keeps guessing is blocked (by X-Forwarded-For)");
    check(player && player->status == 200, "a different player behind the same tunnel is not");
    auto chain = as("198.51.100.7, 10.0.0.2", token);
    check(chain && chain->status == 200, "a chain of proxies: the first address is the client");
    server.stop();
}

void realData() {
    if (!looksLikePack(std::string(SKALDBOK_DEV_DATA_DIR) + "/systems/dragonbane/packs/core")) {
        std::printf("  (no real data/ here: skipping the check against the books' Core pack)\n");
        return;
    }
    Env e = makeEnv("real", true);
    WebApp app(e.config);
    check(app.ok(), "the app starts on the real data: " + app.error());
    const std::string token = tokenOf(app, "Brenna");
    const json me = body(get(app, "/api/me", token));
    const json* veteran = find(me["abilities"], "name", "Veteran");
    check(veteran && (*veteran)["found"] == true && (*veteran)["body"].get<std::string>().size() > 20 && (*veteran)["source"] == "",
          "the real Core pack resolves the keys the app really writes (Veteran, core source hidden)");
    check(me["derived"]["movement"] == 10 && find(me["skills"], "name", "Axes") && !me["equipment"]["weapons"].empty() && !me["equipment"]["weapons"][0]["stats"].empty(),
          "real kin movement and equipment stats");
    json mage;
    for (const json& p : body(get(app, "/api/gm/creation", app.access().gmToken()))["professions"])
        if (p["canon"] == "Mage") mage = p;
    check(mage["schools"].size() == 3 && mage["skillsBySchool"].size() == 3 && mage["skillsBySchool"]["Mentalism"][0] == "Mentalism",
          "a mage chooses among the schools of magic (the skills of that category), each with its own skill list");
    const auto leadsTo = [&](const std::string& ref) { return body(get(app, "/api/link?ref=" + ref, token)); };
    check(leadsTo("wp")["type"] == "rule" && leadsTo("wp")["chapter"] == "character-creation" && leadsTo("boon")["type"] == "section" && leadsTo("boon")["page"] == "skills" &&
              leadsTo("fireball")["type"] == "entry" && leadsTo("fireball")["key"] == "core/spell/fireball" && leadsTo("spells")["type"] == "category" && leadsTo("no-such-thing")["type"] == "none",
          "a link leads somewhere the page can open: a keyword to its rule or section, an entry, a category, or nowhere");
    const json spells = body(get(app, "/api/content/spells", token))["entries"];
    check(spells.size() >= 66, "the real spells are there");
    check(spells[0]["pack"] == "Dragonbane Core", "every card says the pack it comes from (the page shows it as a Source tag)");
    const std::string everything = get(app, "/api/content/kin", token).body + get(app, "/api/content/gear", token).body + get(app, "/api/content/abilities", token).body;
    const json bestiary = body(get(app, "/api/creatures?q=centaur", token));
    check(!contains(everything, "Centaur") && bestiary["creatures"].size() >= 1 && get(app, "/api/creatures/no-such-creature", token).status == 404,
          "the real Bestiary is there for players too, on its own route");
    const std::string gmToken = app.access().gmToken();
    check(get(app, "/api/content", token).body == get(app, "/api/gm/content", gmToken).body && get(app, "/api/npcs", token).body == get(app, "/api/gm/npcs", gmToken).body, "the Reference index and the NPC lists are the same for the GM and a player");
    bool sameChapters = true;
    for (const json& ch : body(get(app, "/api/content", token))["rules"])
        if (!ch.value("introOnly", false)) sameChapters &= get(app, "/api/rules/" + ch["key"].get<std::string>(), token).body == get(app, "/api/gm/rules/" + ch["key"].get<std::string>(), gmToken).body;
    check(sameChapters, "every rules chapter reads the same for both");
    std::map<std::string, std::string> slotOf;
    for (const json& a : body(get(app, "/api/content/armor", token))["entries"]) slotOf[a["name"].get<std::string>()] = a["slot"].get<std::string>();
    check(slotOf["Leather"] == "armor" && slotOf["Chainmail"] == "armor" && slotOf["Plate Armor"] == "armor" && slotOf["Open Helmet"] == "helmet" && slotOf["Great Helm"] == "helmet",
          "the armor cards say where they are worn: the four armors are armor, the two helmets are helmet");
    int withTables = 0;
    for (const json& ch : body(get(app, "/api/content", token))["rules"]) {
        if (ch.value("introOnly", false)) continue;
        const json res = body(get(app, "/api/rules/" + ch["key"].get<std::string>(), token));
        for (const json& r : res["rules"])
            if (!r["tables"].empty() && !r["tables"][0]["rows"].empty()) ++withTables;
    }
    check(withTables > 0, "the tables of the real rules travel with their text");

    // Homebrew looks into Core in words, not in the keys its files write, and can house-rule one of its cards
    const json coreAbilities = body(get(app, "/api/gm/homebrew/abilities?pack=core", gmToken));
    bool words = !coreAbilities["entries"].empty(), keyed = true;
    for (const json& a : coreAbilities["entries"]) {
        words &= !a.value("name", "").starts_with("LOC_") && !a.value("description", "").starts_with("LOC_");
        keyed &= a.contains("key");
    }
    check(words && keyed, "Core's abilities show their names and texts, not LOC_ keys, each with the card a house rule would replace");
}

}  // namespace

// The GM's changes to the Rules: add, edit, remove and take back, without touching Core; the players see them and cannot make them.
void rulesChanges() {
    Env e = makeEnv("changes");
    WebApp app(e.config);
    const std::string brenna = tokenOf(app, "Brenna"), gm = app.access().gmToken();
    const auto send = [&](const std::string& method, const std::string& path, const std::string& key, const json& data = json::object()) {
        WebRequest r;
        r.method = method;
        r.path = path;
        r.query["key"] = key;
        r.headers["authorization"] = "Bearer " + gm;
        r.body = data.dump();
        return app.handle(r);
    };
    const auto cards = [&](const std::string& type) { return body(get(app, "/api/content/" + type, brenna))["entries"]; };
    const auto named = [](const json& list, const std::string& name) {
        for (const json& c : list)
            if (c.value("name", "") == name || c.value("title", "") == name) return c;
        return json(nullptr);
    };

    json first;
    for (const json& c : cards("abilities"))
        if (first.is_null() && c["key"].get<std::string>().starts_with("core/")) first = c;
    const std::string key = first["key"].get<std::string>(), name = first["name"].get<std::string>();
    check(first["homebrew"] == false && first["edited"] == false, "a card of Core says so");

    const WebResponse edit = send("PUT", "/api/gm/changes/item", key, {{"title", "Changed spell"}, {"body", "New words."}});
    const json edited = named(cards("abilities"), "Changed spell");
    check(edit.status == 200 && !edited.is_null() && edited["key"] == key && edited["body"] == "New words." && edited["edited"] == true && edited["homebrew"] == false && edited["fields"] == first["fields"],
          "an edit changes what was sent and keeps the rest, under the same key");
    check(send("POST", "/api/gm/changes/restore", key).status == 200 && !named(cards("abilities"), name).is_null() && named(cards("abilities"), "Changed spell").is_null(), "an edit is taken back");

    const size_t before = cards("abilities").size();
    check(send("DELETE", "/api/gm/changes/item", key).status == 200 && cards("abilities").size() == before - 1 && named(cards("abilities"), name).is_null(), "a removed card is gone from the Reference");
    const json removed = body(send("GET", "/api/gm/changes", ""))["removed"];
    check(removed.size() == 1 && removed[0]["key"] == key && removed[0]["title"] == name, "and is listed to bring back");
    check(send("POST", "/api/gm/changes/restore", key).status == 200 && cards("abilities").size() == before, "it comes back");

    const WebResponse made = send("POST", "/api/gm/changes/item", "", {{"kind", "ability"}, {"title", "Frost Bite"}, {"body", "Cold."}, {"fields", json::array({{{"label", "Range"}, {"value", "Touch"}}})}});
    const std::string mine = made.status == 201 ? body(made).value("key", "") : std::string();
    const json added = named(cards("abilities"), "Frost Bite");
    check(mine == "homebrew/ability/frost-bite" && !added.is_null() && added["homebrew"] == true && added["fields"][0]["value"] == "Touch", "what is added is Homebrew");
    check(send("DELETE", "/api/gm/changes/item", mine).status == 200 && named(cards("abilities"), "Frost Bite").is_null() && body(send("GET", "/api/gm/changes", ""))["removed"].empty(),
          "removing one's own takes it away for good");

    // a category of one's own, with a rule and its table
    const std::string category = body(send("POST", "/api/gm/changes/item", "", {{"kind", "rule"}, {"title", "House Rules"}})).value("key", "");
    const json table = {{"title", "Luck"}, {"columns", {"Result"}}, {"rows", json::array({{{"cells", {"Good"}}}})}};
    const WebResponse rule = send("POST", "/api/gm/changes/item", "", {{"kind", "rule"}, {"parent", category}, {"title", "Fumbles"}, {"body", "{{table: Luck}}"}, {"tables", json::array({table})}});
    const json page = body(get(app, "/api/rules/house-rules", brenna));
    check(rule.status == 201 && page["title"] == "House Rules" && page["rules"].size() == 1 && page["rules"][0]["homebrew"] == true && page["rules"][0]["tables"][0]["rows"][0]["cells"][0] == "Good",
          "a new category holds new rules and their tables");
    check(send("DELETE", "/api/gm/changes/item", category).status == 200 && get(app, "/api/rules/house-rules", brenna).status == 404, "removing a category removes what is in it");

    check(get(app, "/api/gm/changes", brenna).status != 200 && get(app, "/api/gm/changes/item", brenna, "10.0.0.1", "POST", R"({"kind": "ability", "title": "No"})").status != 201 &&
              named(cards("abilities"), "No").is_null(),
          "players cannot change the Rules");
    check(send("POST", "/api/gm/changes/item", "", {{"kind", "ability"}, {"title", "  "}}).status == 400 && send("PUT", "/api/gm/changes/item", "core/ability/none", {{"body", "x"}}).status == 404,
          "what has no name, or is not there, is refused");

    // a pack with only changes is still of its own game system: another one's do not apply here
    test::write(e.prefs + "/packs/homebrew-other/manifest.yaml", "format: 1\nid: homebrew-other\nname: Other\nsystem: dc20\n");
    test::write(e.prefs + "/packs/homebrew-other/changes.yaml", "removed:\n  " + key + ": Gone\n");
    WebApp again(e.config);
    check(!named(body(get(again, "/api/content/abilities", tokenOf(again, "Brenna")))["entries"], name).is_null(), "the changes made for another game system are left alone");
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);            // if a check crashes, everything before it is already on screen
    authentication();
    sheetView();
    resolution();
    privacy();
    gmPage();
    rulesChanges();
    editing();
    rules();
    liveUpdates();
    tokens();
    gameSystems();
    switchingSystems();
    guessing();
    staticClient();
    overHttp();
    behindProxy();
    realData();
    return test::finish();
}
