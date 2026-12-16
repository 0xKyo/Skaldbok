// What the settings screen needs from the app shell: where the files are, the loaded content and settings, and a few services.
// The desktop app has no views of the data any more (the web client shows everything); it manages content packs and the web server.
#pragma once

#include <string>

#include "game/settings.h"
#include "parsing/content.h"
#include "parsing/packs.h"
#include "parsing/systems.h"

struct SDL_Window;

namespace gm {

struct Paths {
    std::string root;        // project root: holds data/ and References/
    std::string dataDir;     // data/: systems/<id>/ for each game system
    std::string prefDir;     // per-user files, ends with '/': settings, imported packs, web files
    GameSystem system;       // the game system that runs (Settings::system), found in data/systems
    std::string coreDir() const { return system.coreDir(); }
    std::string userPacksDir() const { return prefDir + "packs"; }
};

class Host {
public:
    virtual ~Host() = default;

    virtual const Paths& paths() const = 0;
    virtual ContentStore& content() = 0;
    virtual Settings& settings() = 0;
    virtual PackManager& packManager() = 0;
    virtual SDL_Window* window() = 0;

    virtual void contentChanged() = 0;                   // after packs changed: read everything again
    // Runs another game system (an id of data/systems): saved in the settings, so the web server switches too. False when it is not installed.
    virtual bool switchSystem(const std::string& id) = 0;
    virtual void notify(const std::string& text) = 0;    // a short message at the bottom
};

}  // namespace gm
