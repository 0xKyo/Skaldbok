#include "game/settings.h"

#include <algorithm>

#include "parsing/fsutil.h"
#include "parsing/fts.h"
#include "parsing/i18n.h"
#include "parsing/jsonutil.h"

namespace gm {

void Settings::open(const std::string& file) {
    file_ = file;
    if (file_.empty()) return;
    const auto found = jsonLoad(file_);
    if (!found) return;                              // missing or damaged: a bad file must never stop the app, use the defaults
    const json& j = *found;
    for (const std::string& id : jsonStrings(j, "disabled_packs")) disabledPacks_.insert(id);
    language = i18n::normalize(jsonStr(j, "language", language));
    if (const std::string sys = trimmed(jsonStr(j, "system")); !sys.empty() && fs::safeId(sys)) system = sys;
    systemSeen_ = system;
    if (const json* w = jsonFind(j, "web")) {
        web.launchOnOpen = jsonBool(*w, "launch_on_open", web.launchOnOpen);   // (the old "autostart" key is ignored: the server is opt-in now)
        web.port = std::clamp(jsonInt(*w, "port", web.port), 1, 65535);
        web.publicUrl = jsonStr(*w, "public_url");
    }
}

bool Settings::save() const {
    if (file_.empty()) return false;
    json j;
    j["format"] = 1;
    j["disabled_packs"] = disabledPacks_;
    j["language"] = language;
    // the other program may have switched the system since this one read the file: saving something else must not switch it back
    std::string sys = system;
    if (system == systemSeen_)
        if (const auto disk = jsonLoad(file_))
            if (const std::string other = trimmed(jsonStr(*disk, "system")); !other.empty() && fs::safeId(other)) sys = other;
    j["system"] = sys;
    systemSeen_ = sys;
    j["web"] = {{"launch_on_open", web.launchOnOpen}, {"port", web.port}, {"public_url", web.publicUrl}};
    return fs::writeFile(file_, jsonToYaml(j));
}

void Settings::setPackEnabled(const std::string& id, bool on) {
    if (on) disabledPacks_.erase(id);
    else disabledPacks_.insert(id);
    save();
}

}  // namespace gm
