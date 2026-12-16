// A Dragonbane sheet as the web pages show it (its module, web_module.cpp, hands these to the server).
#pragma once

#include <string>

#include "parsing/content.h"
#include "parsing/jsonutil.h"
#include "systems/dragonbane/character.h"

namespace gm {

// The player's own sheet, complete, with the numbers derived.
// `content` is the content in English (what the numbers are worked out with), `shown` the same in the language of the page (what its
// names and texts are shown in; the same store for English). `asGm`: the editable document also carries kin, profession and school,
// which only the GM may change.
json characterView(const Character& c, const ContentStore& content, const ContentStore& shown, bool asGm = false);

// Compact summary of one character for the GM's character list.
json characterSummary(const Character& c, const ContentStore& content, const ContentStore& shown, const std::string& link);

}  // namespace gm
