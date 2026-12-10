#pragma once

#include <SDL3/SDL_storage.h>

#include <string>

namespace Content
{
// The storage the game's content is read from, for Content::Open: the client folder through SDL's title storage on
// desktop, the web server the page came from in a browser. Null, with SDL's error set, when it can't be opened. From
// the adapter the target's CMake picks (MU_TARGET_ADAPTERS).
SDL_Storage* OpenTargetStorage(const std::string& clientFolder);
} // namespace Content
