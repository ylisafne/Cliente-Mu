// The in-game shop's script and banner files, read through the content layer: the shipped
// versions under Data/InGameShopScript and Data/InGameShopBanner reach the game wherever its
// content comes from (the client folder, an APK, the browser's downloads).

#pragma once

#include <optional>
#include <string>
#include <vector>

namespace GameShop::ScriptText
{
// The file's bytes; nullopt when it is missing or can't be read.
std::optional<std::string> Read(const std::wstring& path);

// True for a file (not a folder).
bool Exists(const std::wstring& path);

// The lines of a script, decoded in the encoding its byte order mark names (none: the system's
// code page), without their line breaks and the byte order mark.
std::vector<std::wstring> Lines(const std::string& bytes);
} // namespace GameShop::ScriptText
