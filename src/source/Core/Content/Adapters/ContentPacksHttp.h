#pragma once

#include "Core/Content/ContentStore.h"

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

// The browser's content packs (Content::SetPackSource, docs/content-access.md): a map's or a monster's files, as the
// lists in Data/Maps/Files name them, or a music track's (music_<track>, the files in Data/Music of that name), downloaded by the page many at once while the game keeps drawing, into the
// files the game reads from memory (ContentSourceHttp.cpp). A file the game reads that no pack brought is still read
// with a request of its own, so a pack is only ever a head start: one whose files fail to arrive is ready all the same.
// Thread: the main thread.
namespace Content::Http
{
class Packs
{
public:
    // The stored path of a file a list names (lists are lower case), or none when the content has no such file.
    using StoredPath = std::function<std::optional<std::string>(std::string_view listedPath)>;
    // Whether the file at a stored path is in memory already.
    using Held = std::function<bool(std::string_view storedPath)>;
    // The stored paths of the files in a folder.
    using FilesIn = std::function<std::vector<std::string>(std::string_view folder)>;

    // `content` is what the page hands the downloaded files to (mu_content_add_preloaded).
    Packs(StoredPath storedPath, Held held, FilesIn filesIn, void* content);

    PackStatus Request(std::string_view pack);

private:
    // The stored paths of the files of `pack` that are not in memory; empty for a pack with no list.
    std::vector<std::string> MissingFilesOf(std::string_view pack);
    std::set<std::string> ListedFilesOf(std::string_view pack);
    const std::map<std::string, std::set<std::string>>& MonsterLists();
    std::set<std::string> MusicFilesOf(std::string_view track);

    StoredPath m_storedPath;
    Held m_held;
    FilesIn m_filesIn;
    void* m_content;
    std::set<std::string, std::less<>> m_ready;
    std::set<std::string, std::less<>> m_downloading;
    std::optional<std::map<std::string, std::set<std::string>>> m_monsterLists;
};
} // namespace Content::Http
