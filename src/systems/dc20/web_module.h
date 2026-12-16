// DC20's half of the web (web/web_systems.h): its character sheet as the page shows it, the GM's list's words for a character, and its
// creator. The page's half is web/client/src/systems/dc20/.
#pragma once

#include "web/web_systems.h"

namespace gm {

const SheetModule& dc20SheetModule();

namespace dc20 {
// The sheet of a document as the page shows it (rules.h's keys and sheet.h's numbers), without what the program adds.
json sheetView(const json& doc, const ContentStore& content, bool asGm);
}  // namespace dc20

}  // namespace gm
