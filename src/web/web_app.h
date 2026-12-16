// The web application, independent of any socket: a request goes in, a response comes out. This makes it testable
// without a network; web_server.h puts it on HTTP.
//
// The players' page: they see their sheet and the rules, and can edit their own sheet and write in their own chat, nothing else.
// The GM app writes the files (characters/, chat/, packs/, settings.json) and so does this, one field at a time; it reads
// them again whenever they change, so what the GM does shows up within a second, whether or not the GM app is running.
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "game/character_file.h"
#include "game/dice.h"
#include "parsing/content.h"
#include "game/changelog.h"
#include "game/messages.h"
#include "parsing/packs.h"
#include "parsing/systems.h"
#include "web/web_access.h"
#include "web/web_config.h"

namespace gm {

struct WebRequest {
    std::string method = "GET";
    std::string path;                                   // decoded, without the query
    std::map<std::string, std::string> query;
    std::map<std::string, std::string> headers;         // names in lower case
    std::string ip;                                     // who is asking (failed attempts are counted per address)
    std::string body;                                   // what a POST or PATCH sent
};

struct WebResponse {
    int status = 200;
    std::string contentType = "application/json; charset=utf-8";
    std::string body;
    std::map<std::string, std::string> headers;
};

class WebApp {
public:
    using Clock = std::function<long long()>;           // milliseconds; tests pass their own
    explicit WebApp(WebConfig config, Clock clock = {});
    ~WebApp();
    WebApp(const WebApp&) = delete;
    WebApp& operator=(const WebApp&) = delete;

    bool ok() const { return error_.empty(); }
    const std::string& error() const { return error_; }
    const WebConfig& config() const { return config_; }
    const GameSystem& system() const { return system_; }   // the game system that runs (the GM's settings say which)

    WebResponse handle(const WebRequest& request);       // thread-safe

    // For the command line and the tests.
    WebAccess& access() { return access_; }
    std::vector<CharacterFile> characters();             // what is readable now, sorted by name
    const CharacterFile* findCharacter(const std::string& id);
    std::pair<std::string, std::string> nameAndLink(const CharacterFile& c) const;

private:
    template <class T>
    struct DirCache {
        struct Item {
            size_t hash = 0, size = 0;                   // of the file's text
            T doc;
        };
        std::map<std::string, Item> items;
        std::set<std::string> present;                   // every .json file, readable or not
        void scan(const std::string& dir, const std::function<bool(const std::string&, T&, const std::string&)>& parse);
        const T* find(const std::string& id) const {
            auto it = items.find(id);
            return it == items.end() ? nullptr : &it->second.doc;
        }
    };

    WebResponse route(const WebRequest& request, long long now);
    WebResponse api(const WebRequest& request, long long now);
    WebResponse gmApi(const WebRequest& request, long long now);
    std::optional<WebResponse> referenceApi(const std::string& sub, const WebRequest& request, const std::string& prefix);
    WebResponse serveStatic(const WebRequest& request);
    WebResponse chatImage(const std::string& characterId, const std::string& messageId);
    WebResponse postChat(const WebRequest& request, const std::string& characterId);
    WebResponse postGmChat(const WebRequest& request, const std::string& characterId);
    WebResponse editSheet(const WebRequest& request, const std::string& characterId, long long now, bool asPlayer);
    bool tooManyWrites(const std::string& characterId, long long now);
    void refresh(long long now);
    void reloadContentIfChanged();
    // The game system the settings name: (re)opens its packs and its words when it is not the one running. False when there is none.
    bool useSystem(const std::string& id);
    // The game systems installed (data/systems), for the GM's selector, and the name of one by its id (the id when it is not installed).
    json systemList() const;
    std::string systemName(const std::string& id) const;
    // A character plays in the system that runs, or sleeps: one of another system stays in its campaigns and its player still opens the link,
    // but its sheet is not worked out nor changed until that system runs again.
    bool awake(const CharacterFile& c) const { return c.system == system_.id; }
    // The content in the language of the request being answered (i18n::current()): the English one, or its translation, read the first
    // time it is asked for. The English one (content_) is what the rules work with; this one is what is shown.
    const ContentStore& shown();
    // A sheet as the page shows it, and as the GM's list does: by the module of its game system (web/web_systems.h).
    json sheetView(const CharacterFile& c, bool asGm);
    json sheetSummary(const CharacterFile& c);
    // The upkeep its module asks of a sheet that was just read (it writes the file): true if it changed anything.
    bool upkeep(const std::string& id);
    bool blocked(const std::string& ip, long long now);
    void failed(const std::string& ip, long long now);

    WebConfig config_;
    Clock clock_;
    std::string error_;
    std::mutex mutex_;
    ContentStore content_;                               // in English: what the sheets and the creator are worked out with
    std::map<std::string, std::unique_ptr<ContentStore>> localized_;    // the same packs read in another language, by language
    std::vector<PackSpec> specs_;                        // the packs content_ was read from
    std::string language_ = "en";                        // the GM's language (settings): what a page that says none is answered in
    Dice dice_;                                          // for the creator: gear dice the browser did not roll
    GameSystem system_;                                  // the game system that runs: its Core, its packs, its words
    std::unique_ptr<PackManager> packs_;
    std::string contentSignature_;
    DirCache<CharacterFile> characters_;
    MessageStore chat_;                                  // the conversation with the GM, written by both programs
    ChangeLog changes_;                                  // what players changed on their sheets
    WebAccess access_;
    long long refreshedAt_ = -1;
    std::map<std::string, std::vector<long long>> failures_;
    std::map<std::string, std::vector<long long>> writes_;      // per character: when they last wrote (chat, sheet edits)
};

}  // namespace gm
