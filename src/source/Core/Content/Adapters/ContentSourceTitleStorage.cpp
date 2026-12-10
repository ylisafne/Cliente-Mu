#include "Core/Content/ContentSource.h"

namespace Content
{
// The client folder on disk, or the APK's assets on Android, through SDL's title storage.
SDL_Storage* OpenTargetStorage(const std::string& clientFolder)
{
    return SDL_OpenTitleStorage(clientFolder.empty() ? nullptr : clientFolder.c_str(), 0);
}
} // namespace Content
